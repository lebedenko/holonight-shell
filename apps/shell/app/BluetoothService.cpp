#include "BluetoothService.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QIcon>

#include <algorithm>
#include <utility>
using namespace HoloNight::System;
namespace {
QString label(const BluetoothDevice& device);
constexpr int kLowBatteryPercent = 20;
constexpr int kBatteryRearmPercent = 25;

void sendDesktopNotification(const QString& summary, const QString& body, const QString& icon) {
  auto message = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
  const QVariantMap hints{{QStringLiteral("urgency"), QVariant::fromValue(uchar{1})},
                          {QStringLiteral("x-holonight-bluetooth"), true}};
  message.setArguments(
      {QStringLiteral("Bluetooth"), uint{0}, icon, summary, body.toHtmlEscaped(), QStringList{}, hints, -1});
  QDBusConnection::sessionBus().asyncCall(message);
}

int deviceSection(const BluetoothDevice& device) {
  if (device.connected) {
    return 0;
  }
  return device.paired ? 1 : 2;
}
bool deviceBefore(const BluetoothDevice& first, const BluetoothDevice& second, bool active,
                  const QStringList& displayOrder) {
  const int firstSection = deviceSection(first);
  const int secondSection = deviceSection(second);
  if (firstSection != secondSection) {
    return firstSection < secondSection;
  }
  if (active) {
    const auto firstKey = QString::number(firstSection) + first.id;
    const auto secondKey = QString::number(secondSection) + second.id;
    const auto firstIndex = displayOrder.indexOf(firstKey);
    const auto secondIndex = displayOrder.indexOf(secondKey);
    if (firstIndex >= 0 || secondIndex >= 0) {
      if (firstIndex < 0) {
        return false;
      }
      if (secondIndex < 0) {
        return true;
      }
      return firstIndex < secondIndex;
    }
  }
  if (firstSection == 2 && first.rssi != second.rssi) {
    return first.rssi.value_or(-32768) > second.rssi.value_or(-32768);
  }
  const int comparison = QString::localeAwareCompare(label(first), label(second));
  return comparison != 0 ? comparison < 0 : first.id < second.id;
}
QString deviceSectionLabel(const BluetoothDevice& device) {
  if (device.connected) {
    return BluetoothService::tr("Connected");
  }
  return device.paired ? BluetoothService::tr("Paired") : BluetoothService::tr("Available");
}
QString label(const BluetoothDevice& device) {
  if (!device.alias.isEmpty()) {
    return device.alias;
  }
  return device.name.isEmpty() ? device.address : device.name;
}
QVariantMap adapterMap(const BluetoothAdapter& adapter) {
  return {
      {"id", adapter.id},
      {"alias", adapter.alias},
      {"address", adapter.address},
      {"powered", adapter.powered},
      {"discoverable", adapter.discoverable},
      {"discovering", adapter.discovering},
  };
}
QString interactionName(BluetoothInteraction kind) {
  switch (kind) {
    case BluetoothInteraction::PinEntry:
      return QStringLiteral("pin-entry");
    case BluetoothInteraction::PinDisplay:
      return QStringLiteral("pin-display");
    case BluetoothInteraction::PasskeyEntry:
      return QStringLiteral("passkey-entry");
    case BluetoothInteraction::PasskeyDisplay:
      return QStringLiteral("passkey-display");
    case BluetoothInteraction::Confirmation:
      return QStringLiteral("confirmation");
    case BluetoothInteraction::PairingAuthorization:
      return QStringLiteral("pairing-authorization");
    case BluetoothInteraction::ServiceAuthorization:
      return QStringLiteral("service-authorization");
  }
  return {};
}
QString serviceName(const QString& uuid) {
  const auto shortId = uuid.toLower().left(8);
  if (shortId == "0000110b") {
    return QObject::tr("Audio sink");
  }
  if (shortId == "0000110a") {
    return QObject::tr("Audio source");
  }
  if (shortId == "0000110e") {
    return QObject::tr("Media remote control");
  }
  if (shortId == "0000111e") {
    return QObject::tr("Hands-free audio");
  }
  if (shortId == "00001124" || shortId == "00001812") {
    return QObject::tr("Keyboard / pointing device");
  }
  if (shortId == "0000180f") {
    return QObject::tr("Battery service");
  }
  if (shortId == "0000180a") {
    return QObject::tr("Device information");
  }
  return QObject::tr("Other service");
}
}  // namespace
BluetoothService::BluetoothService(QObject* parent) : BluetoothService(nullptr, parent, sendDesktopNotification) {}
BluetoothService::BluetoothService(BluetoothBackend* backend, QObject* parent, NotificationSender notify)
    : QObject(parent),
      controller_(backend != nullptr ? std::make_unique<BluetoothController>(backend)
                                     : std::make_unique<BluetoothController>()),
      notify_(std::move(notify)) {
  device_snapshot_.setSingleShot(true);
  connect(&device_snapshot_, &QTimer::timeout, this, &BluetoothService::reconcileDeviceNotifications);
  release_.setSingleShot(true);
  release_.setInterval(0);
  connect(&release_, &QTimer::timeout, this, [this] {
    scan_requested_ = false;
    reconcileDiscovery();
    emit changed();
  });
  connect(controller_->adapters(), &QAbstractItemModel::modelReset, this, &BluetoothService::update);
  connect(controller_->adapters(), &QAbstractItemModel::dataChanged, this, &BluetoothService::update);
  connect(controller_->devices(), &QAbstractItemModel::modelReset, this, &BluetoothService::update);
  connect(controller_->devices(), &QAbstractItemModel::dataChanged, this, &BluetoothService::update);
  connect(controller_->devices(), &QAbstractItemModel::rowsInserted, this, &BluetoothService::update);
  connect(controller_->devices(), &QAbstractItemModel::rowsRemoved, this, &BluetoothService::update);
  connect(controller_.get(), &BluetoothController::availableChanged, this, [this] {
    if (!available()) {
      has_connection_baseline_ = false;
      connected_devices_.clear();
    }
    update();
  });
  connect(controller_.get(), &BluetoothController::operationStateChanged, this, &BluetoothService::changed);
  connect(controller_.get(), &BluetoothController::operationFinished, this, &BluetoothService::completed);
  connect(controller_.get(), &BluetoothController::diagnostic, this,
          [this](const QString& name, const QString& message) {
            error_ = tr("Bluetooth agent: %1 (%2)").arg(message, name);
            emit changed();
          });
  connect(controller_.get(), &BluetoothController::agentRequested, this, [this](const BluetoothAgentRequest& request) {
    const auto device = controller_->devices()->find(request.deviceId);
    interaction_ = {
        {"id", request.requestId},
        {"deviceId", request.deviceId},
        {"deviceName", device ? label(*device) : QString{}},
        {"deviceAddress", device ? device->address : QString{}},
        {"kind", interactionName(request.interaction)},
        {"code", request.code},
        {"service", serviceName(request.serviceUuid)},
        {"entered", request.entered},
    };
    emit changed();
    emit pairingRequested();
  });
  connect(controller_.get(), &BluetoothController::agentCanceled, this, [this](const QString& identifier) {
    if (interaction_.value("id").toString() == identifier) {
      interaction_.clear();
      emit changed();
    }
  });
  update();
}
BluetoothService::~BluetoothService() {
  disconnect(controller_.get(), nullptr, this, nullptr);
  disconnect(controller_->adapters(), nullptr, this, nullptr);
  disconnect(controller_->devices(), nullptr, this, nullptr);
}
QVariantList BluetoothService::adapters() const {
  QVariantList out;
  for (const auto& adapter : controller_->adapters()->items()) {
    out.append(adapterMap(adapter));
  }
  return out;
}
QVariantMap BluetoothService::selectedAdapter() const {
  const auto adapter = controller_->adapters()->find(selected_);
  auto result = adapter ? adapterMap(*adapter) : QVariantMap{};
  result.insert("busy", controller_->busy(selected_));
  return result;
}
QVariantList BluetoothService::devices() const {
  auto items = controller_->devices()->items();
  std::ranges::stable_sort(items, [this](const auto& first, const auto& second) {
    return deviceBefore(first, second, active_, display_order_);
  });
  QVariantList out;
  display_order_.clear();
  for (const auto& device : items) {
    if (device.adapterId != selected_) {
      continue;
    }
    display_order_.append(QString::number(deviceSection(device)) + device.id);
    QStringList services;
    for (const auto& identifier : device.uuids) {
      const auto name = serviceName(identifier);
      if (!services.contains(name)) {
        services.append(name);
      }
    }
    out.append(QVariantMap{
        {"id", device.id},
        {"name", label(device)},
        {"originalName", device.name},
        {"alias", device.alias},
        {"address", device.address},
        {"addressType", device.addressType},
        {"paired", device.paired},
        {"bonded", device.bonded},
        {"connected", device.connected},
        {"trusted", device.trusted},
        {"blocked", device.blocked},
        {"icon", device.icon.isEmpty() ? QStringLiteral("bluetooth") : device.icon},
        {"battery", device.battery ? QVariant(*device.battery) : QVariant{}},
        {"rssi", device.rssi ? QVariant(*device.rssi) : QVariant{}},
        {"uuids", device.uuids},
        {"services", services},
        {"deviceClass", device.deviceClass},
        {"appearance", device.appearance},
        {"busy", controller_->busy(device.id)},
        {
            "section",
            deviceSectionLabel(device),
        },
    });
  }
  return out;
}
int BluetoothService::connectedCount() const {
  int count = 0;
  for (const auto& device : controller_->devices()->items()) {
    if (device.connected) {
      ++count;
    }
  }
  return count;
}
QString BluetoothService::tooltip() const {
  QStringList lines;
  for (const auto& device : controller_->devices()->items()) {
    if (device.connected) {
      lines.append(device.battery ? tr("%1 — %2%").arg(label(device)).arg(*device.battery) : label(device));
    }
  }
  if (!lines.isEmpty()) {
    return lines.join(QLatin1Char('\n'));
  }
  return selectedAdapter().value("powered").toBool() ? tr("Bluetooth enabled") : tr("Bluetooth off");
}
void BluetoothService::update() {
  // The controller can update both models and availability in one publication.
  if (notify_) {
    device_snapshot_.start();
  }
  if (!explicit_selection_ || !controller_->adapters()->find(selected_)) {
    explicit_selection_ = false;
    const auto items = controller_->adapters()->items();
    selected_.clear();
    for (const auto& adapter : items) {
      if (adapter.powered) {
        selected_ = adapter.id;
        break;
      }
    }
    if (selected_.isEmpty() && !items.isEmpty()) {
      selected_ = items.first().id;
    }
  }
  for (auto it = owned_.begin(); it != owned_.end();) {
    const auto adapter = controller_->adapters()->find(*it);
    if (!adapter || !adapter->powered) {
      it = owned_.erase(it);
    } else {
      ++it;
    }
  }
  if (!pairing_.isEmpty() && !controller_->devices()->find(pairing_)) {
    cancelPairing(false);
  }
  reconcileDiscovery();
  emit changed();
}
BluetoothService::NotificationContext BluetoothService::notificationContext(const QString& id,
                                                                            const BluetoothDevice* device) const {
  auto context = connected_devices_.value(id, {id, QStringLiteral("bluetooth-symbolic")});
  if (!device) {
    return context;
  }
  const auto name = label(*device);
  if (!name.isEmpty()) {
    context.name = name;
  }
  if (!device->icon.isEmpty()) {
    auto icon = device->icon;
    if (!icon.endsWith("-symbolic")) {
      icon += QStringLiteral("-symbolic");
    }
    context.icon = !icon.contains('/') && QIcon::hasThemeIcon(icon) ? icon : QStringLiteral("bluetooth-symbolic");
  }
  return context;
}

void BluetoothService::reconcileDeviceNotifications() {
  if (!available()) {
    return;
  }
  QHash<QString, NotificationContext> connected;
  for (const auto& device : controller_->devices()->items()) {
    if (device.connected) {
      const auto context = notificationContext(device.id, &device);
      connected.insert(device.id, context);
      if (has_connection_baseline_ && !connected_devices_.contains(device.id)) {
        notify_(tr("Bluetooth device connected"), context.name, context.icon);
      }
    }
    if (!device.battery || *device.battery < 0 || *device.battery > 100) {
      continue;
    }
    if (*device.battery > kBatteryRearmPercent) {
      low_battery_alerted_.remove(device.id);
    } else if (device.connected && *device.battery <= kLowBatteryPercent && !low_battery_alerted_.contains(device.id)) {
      low_battery_alerted_.insert(device.id);
      const auto context = connected.value(device.id);
      notify_(tr("Bluetooth battery low"),
              tr("%1 reports %2% battery.").arg(context.name, QString::number(*device.battery)), context.icon);
    }
  }
  if (has_connection_baseline_) {
    for (auto it = connected_devices_.cbegin(); it != connected_devices_.cend(); ++it) {
      if (!connected.contains(it.key())) {
        notify_(tr("Bluetooth device disconnected"), it->name, it->icon);
      }
    }
  }
  connected_devices_ = std::move(connected);
  has_connection_baseline_ = true;
}
void BluetoothService::selectAdapter(const QString& identifier) {
  if (!controller_->adapters()->find(identifier)) {
    return;
  }
  explicit_selection_ = true;
  if (selected_ == identifier) {
    return;
  }
  cancelPairing();
  selected_ = identifier;
  explicit_selection_ = true;
  reconcileDiscovery();
  emit changed();
}
void BluetoothService::setActive(bool active) {
  if (active_ == active) {
    return;
  }
  active_ = active;
  if (active) {
    release_.stop();
    scan_requested_ = true;
    reconcileDiscovery();
  } else {
    cancelPairing();
    release_.start();
  }
}
void BluetoothService::scan(bool enabled) {
  error_.clear();
  release_.stop();
  scan_requested_ = enabled && active_;
  reconcileDiscovery();
  emit changed();
}
void BluetoothService::reconcileDiscovery() {
  if (!discovery_request_.isEmpty()) {
    return;
  }
  QString desired;
  const auto adapter = controller_->adapters()->find(selected_);
  if (scan_requested_ && adapter && adapter->powered) {
    desired = selected_;
  }
  for (const auto& identifier : owned_) {
    if (identifier != desired && !controller_->busy(identifier)) {
      discovery_target_ = identifier;
      discovery_request_ = controller_->execute(BluetoothOperation::StopDiscovery, identifier);
      return;
    }
  }
  if (!desired.isEmpty() && !owned_.contains(desired) && !controller_->busy(desired)) {
    discovery_target_ = desired;
    discovery_request_ = controller_->execute(BluetoothOperation::StartDiscovery, desired);
  }
}
void BluetoothService::power(bool enabled) {
  error_.clear();
  controller_->execute(BluetoothOperation::Power, selected_, enabled);
}
void BluetoothService::discoverable(bool enabled) {
  error_.clear();
  controller_->execute(BluetoothOperation::Discoverable, selected_, enabled);
}
void BluetoothService::renameAdapter(const QString& alias) {
  error_.clear();
  controller_->execute(BluetoothOperation::AdapterAlias, selected_, alias);
}
void BluetoothService::action(const QString& identifier, const QString& action, const QVariant& value) {
  error_.clear();
  BluetoothOperation operation{};
  if (action == "pair") {
    cancelPairing();
    pairing_ = identifier;
    operation = BluetoothOperation::Pair;
  } else if (action == "connect") {
    operation = BluetoothOperation::Connect;
  } else if (action == "disconnect") {
    operation = BluetoothOperation::Disconnect;
  } else if (action == "rename") {
    operation = BluetoothOperation::DeviceAlias;
  } else if (action == "trust") {
    operation = BluetoothOperation::Trust;
  } else if (action == "block") {
    operation = BluetoothOperation::Block;
  } else if (action == "forget") {
    operation = BluetoothOperation::Forget;
  } else {
    return;
  }
  const auto request = controller_->execute(operation, identifier, value);
  if (notify_ && (operation == BluetoothOperation::Pair || operation == BluetoothOperation::Connect ||
                  operation == BluetoothOperation::Disconnect)) {
    const auto device = controller_->devices()->find(identifier);
    action_notifications_.insert(request, notificationContext(identifier, device ? &*device : nullptr));
  }
  if (operation == BluetoothOperation::Pair) {
    chain_request_ = request;
    chain_operation_ = operation;
  }
}
void BluetoothService::recordOperationError(const BluetoothResult& result) {
  if (!result.succeeded()) {
    QString advice = tr("Try the operation again.");
    if (result.errorName.endsWith("NotReady")) {
      advice = tr("Turn Bluetooth on and try again.");
    } else if (result.errorName.contains("Authentication")) {
      advice = tr("Put the device in pairing mode and check the pairing code.");
    } else if (result.errorName.endsWith("Busy") || result.errorName.endsWith("InProgress")) {
      advice = tr("Wait for the current operation to finish.");
    } else if (result.errorName.endsWith("NotAuthorized")) {
      advice = tr("Bluetooth permission was denied.");
    }
    error_ = tr("Bluetooth operation failed. %1\n%2 (%3)").arg(advice, result.errorMessage, result.errorName);
    if (result.requestId == chain_request_ && chain_operation_ != BluetoothOperation::Pair) {
      error_ =
          (chain_operation_ == BluetoothOperation::Trust ? tr("Device paired, but trusting failed. ")
                                                         : tr("Device paired and trusted, but connecting failed. ")) +
          error_;
    }
  }
}
void BluetoothService::completePairing(const BluetoothResult& result) {
  if (result.requestId == chain_request_) {
    chain_request_.clear();
    if (result.succeeded() && chain_operation_ != BluetoothOperation::Connect) {
      chain_operation_ =
          chain_operation_ == BluetoothOperation::Pair ? BluetoothOperation::Trust : BluetoothOperation::Connect;
      chain_request_ = controller_->execute(
          chain_operation_, pairing_, chain_operation_ == BluetoothOperation::Trust ? QVariant(true) : QVariant{});
      const auto notification = action_notifications_.constFind(result.requestId);
      if (notification != action_notifications_.cend()) {
        const auto context = notification.value();
        action_notifications_.insert(chain_request_, context);
      }
    } else {
      pairing_.clear();
    }
  }
}
void BluetoothService::completeDiscovery(const BluetoothResult& result) {
  if (result.requestId == discovery_request_) {
    discovery_request_.clear();
    if (result.succeeded()) {
      if (result.operation == BluetoothOperation::StartDiscovery) {
        owned_.insert(discovery_target_);
      } else {
        owned_.remove(discovery_target_);
      }
    } else {
      scan_requested_ = false;
      owned_.remove(discovery_target_);
    }
  }
}
void BluetoothService::completed(const BluetoothResult& result) {
  recordOperationError(result);
  const auto notification = action_notifications_.constFind(result.requestId);
  if (notification != action_notifications_.cend() && !result.succeeded() && !result.errorName.endsWith("Canceled") &&
      !result.errorName.endsWith("Cancelled")) {
    notify_(tr("Bluetooth action failed"), tr("%1\n%2").arg(notification->name, error_), notification->icon);
  }
  completePairing(result);
  action_notifications_.remove(result.requestId);
  completeDiscovery(result);
  reconcileDiscovery();
  emit changed();
}
void BluetoothService::respond(bool accept, const QString& input) {
  if (!accept && !pairing_.isEmpty() && interaction_.value("deviceId").toString() == pairing_) {
    action_notifications_.remove(chain_request_);
  }
  controller_->respond(interaction_.value("id").toString(), accept, input);
}
void BluetoothService::cancelPairing() { cancelPairing(true); }
void BluetoothService::cancelPairing(bool explicitCancellation) {
  if (explicitCancellation) {
    action_notifications_.remove(chain_request_);
  }
  QString target = pairing_;
  const auto kind = interaction_.value("kind").toString();
  if (target.isEmpty() && (kind == "pin-display" || kind == "passkey-display")) {
    target = interaction_.value("deviceId").toString();
  }
  if (!interaction_.isEmpty()) {
    controller_->respond(interaction_.value("id").toString(), false);
  }
  if (!target.isEmpty()) {
    controller_->execute(BluetoothOperation::CancelPairing, target);
    pairing_.clear();
  }
  chain_request_.clear();
  interaction_.clear();
  emit changed();
}

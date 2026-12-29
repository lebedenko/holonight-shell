#include "StorageService.h"

#include "ApplicationLaunchService.h"
#include "NotificationTypes.h"
#include "StorageFilter.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QIcon>
#include <QProcess>
#include <QStorageInfo>
#include <QTimer>

#include <algorithm>
using namespace HoloNight::System;
namespace {
constexpr int kErrorExpiryMs = 30000;
QString operationError(const StorageResult& result) {
  if (result.succeeded()) {
    return {};
  }
  if (result.errorName.endsWith("NotAuthorizedDismissed")) {
    return StorageService::tr("Authorization was canceled.");
  }
  if (result.errorName.endsWith("NotAuthorized")) {
    return StorageService::tr("Permission to access this storage was denied.");
  }
  if (result.errorName.endsWith("Busy")) {
    return StorageService::tr("The device is busy. Close files using it and try again.");
  }
  if (result.errorName.endsWith("ScopeChanged")) {
    return StorageService::tr("The affected devices changed. Review them before trying again.");
  }
  if (result.errorName.endsWith("Unavailable") || result.errorName.endsWith("Disappeared")) {
    return StorageService::tr("The storage device or service is no longer available.");
  }
  return StorageService::tr("Storage operation failed: %1")
      .arg(result.errorMessage.isEmpty() ? result.errorName : result.errorMessage);
}
QString firstIcon(const QStringList& names) {
  for (const auto& name : names) {
    // fromTheme alone can silently shorten a missing name to e.g. "drive".
    if (QIcon::hasThemeIcon(name)) {
      return name;
    }
  }
  return {};
}

QString driveName(const StorageDrive& drive) {
  const auto name = (drive.vendor + ' ' + drive.model).trimmed();
  return name.isEmpty() ? StorageService::tr("Storage device") : name;
}
QString volumeName(const StorageVolume& volume) {
  if (!volume.label.isEmpty()) {
    return volume.label;
  }
  return !volume.device.isEmpty() ? volume.device : StorageService::tr("Volume");
}

QString volumeState(const StorageVolume& volume, bool busy) {
  if (volume.locked) {
    return StorageService::tr("Locked — unlocking is not available");
  }
  if (busy) {
    return StorageService::tr("Working…");
  }
  return volume.mountPoints.isEmpty() ? StorageService::tr("Not mounted") : volume.mountPoints.join(", ");
}
QString formatBytes(qint64 bytes) {
  static const QStringList units = {"B", "KB", "MB", "GB", "TB", "PB"};
  auto value = static_cast<double>(bytes);
  int unit_index = 0;
  while (value >= 1000.0 && unit_index < units.size() - 1) {
    value /= 1000.0;
    ++unit_index;
  }
  QString number_text = QString::number(value, 'f', value < 10.0 ? 1 : 0);
  if (number_text.endsWith(".0")) {
    number_text.chop(2);
  }
  return QStringLiteral("%1 %2").arg(number_text, units[unit_index]);
}
}  // namespace
StorageService::DeviceKind StorageService::classifyDevice(const StorageDrive& drive) {
  auto media = drive.mediaCompatibility;
  media.append(drive.media);
  const auto has = [&media](auto predicate) { return std::ranges::any_of(media, predicate); };
  static const QStringList opticalMedia = {
      "optical",
      "optical_cd",
      "optical_cd_r",
      "optical_cd_rw",
      "optical_dvd",
      "optical_dvd_r",
      "optical_dvd_rw",
      "optical_dvd_ram",
      "optical_dvd_plus_r",
      "optical_dvd_plus_rw",
      "optical_dvd_plus_r_dl",
      "optical_dvd_plus_rw_dl",
      "optical_bd",
      "optical_bd_r",
      "optical_bd_re",
      "optical_hddvd",
      "optical_hddvd_r",
      "optical_hddvd_rw",
      "optical_mo",
      "optical_mrw",
      "optical_mrw_w",
  };
  if (drive.optical || has([](const QString& token) { return opticalMedia.contains(token); })) {
    return DeviceKind::Optical;
  }
  if (media.contains(QStringLiteral("thumb"))) {
    return DeviceKind::Thumb;
  }
  static const QHash<QString, DeviceKind> cards = {
      {"flash_sd", DeviceKind::Sd},           {"flash_sdhc", DeviceKind::Sd},
      {"flash_sdxc", DeviceKind::Sd},         {"flash_sdio", DeviceKind::Sd},
      {"flash_sd_combo", DeviceKind::Sd},     {"flash_mmc", DeviceKind::Mmc},
      {"flash_cf", DeviceKind::CompactFlash}, {"flash_ms", DeviceKind::MemoryStick},
      {"flash_sm", DeviceKind::SmartMedia},
  };
  const auto formats = drive.media.isEmpty() ? drive.mediaCompatibility : QStringList{drive.media};
  DeviceKind card = DeviceKind::Unknown;
  bool otherFlash = false;
  for (const auto& token : formats) {
    const auto kind = cards.value(token, DeviceKind::Unknown);
    if (kind != DeviceKind::Unknown) {
      if (card != DeviceKind::Unknown && card != kind) {
        return DeviceKind::Flash;
      }
      card = kind;
    } else if (token.startsWith("flash_")) {
      otherFlash = true;
    }
  }
  // A generic "flash" capability adds no second card family.
  if (card != DeviceKind::Unknown && !otherFlash) {
    return card;
  }
  if (otherFlash || formats.contains("flash")) {
    return DeviceKind::Flash;
  }
  if (formats.contains("floppy_zip")) {
    return DeviceKind::Zip;
  }
  if (formats.contains("floppy_jaz")) {
    return DeviceKind::Jaz;
  }
  if (formats.contains("floppy")) {
    return DeviceKind::Floppy;
  }
  if (drive.rotationRate && (*drive.rotationRate > 0 || *drive.rotationRate == -1)) {
    return DeviceKind::HardDisk;
  }
  if (drive.rotationRate && *drive.rotationRate == 0) {
    return DeviceKind::SolidState;
  }
  return DeviceKind::Unknown;
}
StorageService::StorageService(QObject* parent) : StorageService(new StorageController, parent) {
  controller_->setParent(this);
}
StorageService::StorageService(StorageController* controller, QObject* parent)
    : QAbstractListModel(parent), controller_(controller) {
  for (auto* model : {
           static_cast<QAbstractItemModel*>(controller_->drives()),
           static_cast<QAbstractItemModel*>(controller_->volumes()),
       }) {
    connect(model, &QAbstractItemModel::rowsInserted, this, &StorageService::refresh);
    connect(model, &QAbstractItemModel::rowsRemoved, this, &StorageService::refresh);
    connect(model, &QAbstractItemModel::dataChanged, this, &StorageService::refresh);
  }
  connect(controller_, &StorageController::operationStateChanged, this, &StorageService::refresh);
  connect(controller_, &StorageController::availableChanged, this, &StorageService::refresh);
  connect(controller_, &StorageController::operationFinished, this, [this](const StorageResult& result) {
    in_flight_ops_.remove(result.targetId);
    finishRemoval(result);
    error_message_ = operationError(result);
    if (result.succeeded()) {
      last_errors_.remove(result.targetId);
      if (result.operation == StorageOperation::Mount && pending_open_after_mount_.remove(result.targetId)) {
        launchFiles(result.mountPath, result.targetId);
      }
    } else {
      const bool open_after_mount = pending_open_after_mount_.remove(result.targetId);
      const auto generation = ++next_error_generation_;
      last_errors_.insert(result.targetId, {.operation = result.operation,
                                            .message = operationError(result),
                                            .generation = generation,
                                            .retry_open = open_after_mount});
      const auto targetId = result.targetId;
      QTimer::singleShot(kErrorExpiryMs, this, [this, targetId, generation] {
        const auto iterator = last_errors_.constFind(targetId);
        if (iterator != last_errors_.constEnd() && iterator->generation == generation) {
          last_errors_.remove(targetId);
          refresh();
        }
      });
    }
    refresh();
  });
  refresh();
}
int StorageService::rowCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : count(); }
QVariant StorageService::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= count()) {
    return {};
  }
  return rows_[index.row()].value(QString::fromLatin1(roleNames().value(role)));
}
QHash<int, QByteArray> StorageService::roleNames() const {
  return {
      {static_cast<int>(Role::TargetId), "targetId"},
      {static_cast<int>(Role::DriveId), "driveId"},
      {static_cast<int>(Role::Name), "name"},
      {static_cast<int>(Role::DriveName), "driveName"},
      {static_cast<int>(Role::State), "stateText"},
      {static_cast<int>(Role::Mounted), "mounted"},
      {static_cast<int>(Role::Busy), "busy"},
      {static_cast<int>(Role::CanMount), "canMount"},
      {static_cast<int>(Role::CanUnmount), "canUnmount"},
      {static_cast<int>(Role::CanEject), "canEject"},
      {static_cast<int>(Role::CanPowerOff), "canPowerOff"},
      {static_cast<int>(Role::UsedBytes), "usedBytes"},
      {static_cast<int>(Role::TotalBytes), "totalBytes"},
      {static_cast<int>(Role::FreeBytes), "freeBytes"},
      {static_cast<int>(Role::OperationText), "operationText"},
      {static_cast<int>(Role::ErrorText), "errorText"},
  };
}
QStringList StorageService::driveIds() const {
  QStringList ids;
  for (const auto& row : rows_) {
    const auto id = row.value("driveId").toString();
    if (!ids.contains(id)) {
      ids.append(id);
    }
  }
  return ids;
}
QVariantList StorageService::driveVolumes(const QString& driveId) const {
  QVariantList volumes;
  for (const auto& row : rows_) {
    if (row.value("driveId").toString() == driveId) {
      volumes.append(row);
    }
  }
  return volumes;
}
bool StorageService::hasMounted() const {
  return std::ranges::any_of(rows_, [](const auto& row) { return row.value("mounted").toBool(); });
}
void StorageService::refresh() {
  QList<QVariantMap> rows;
  QSet<QString> busy_drives;
  for (const auto& volume : controller_->volumes()->items()) {
    if (controller_->busy(volume.id) || in_flight_ops_.contains(volume.id) || launching_files_.contains(volume.id)) {
      busy_drives.insert(volume.driveId);
    }
  }
  for (const auto& volume : controller_->volumes()->items()) {
    const auto drive = controller_->drives()->find(volume.driveId);
    if (!drive || !drive->removable || !drive->mediaPresent || !StorageFilter::eligible(volume)) {
      continue;
    }
    const bool busy =
        busy_drives.contains(drive->id) || controller_->busy(drive->id) || in_flight_ops_.contains(drive->id);
    qint64 used_bytes = 0;
    qint64 total_bytes = 0;
    qint64 free_bytes = 0;
    if (!volume.mountPoints.isEmpty()) {
      const QStorageInfo info(volume.mountPoints.first());
      total_bytes = info.bytesTotal();
      free_bytes = info.bytesAvailable();
      used_bytes = total_bytes - free_bytes;
    }
    rows.append({
        {"targetId", volume.id},
        {"driveId", drive->id},
        {"name", volumeName(volume)},
        {"driveName", driveName(*drive)},
        {"mounted", !volume.mountPoints.isEmpty()},
        {"locked", volume.locked},
        {"mountPath", volume.mountPoints.join(", ")},
        {"busy", busy},
        {"stateText", volumeState(volume, busy)},
        {"canMount", volume.canMount && !volume.locked && !busy},
        {"canUnmount", volume.canUnmount && !busy},
        {"supportsRemoval", drive->canEject || drive->canPowerOff},
        {"canEject", drive->canEject && !busy},
        {"canPowerOff", drive->canPowerOff && !busy},
        {"usedBytes", used_bytes},
        {"totalBytes", total_bytes},
        {"freeBytes", free_bytes},
        {"operationText", operationTextFor(volume.id)},
        {"errorText", errorTextFor(volume.id)},
    });
  }
  appendOpticalDrives(rows);
  std::ranges::sort(rows, [](const auto& first, const auto& second) {
    return first.value("driveId").toString() + first.value("targetId").toString() <
           second.value("driveId").toString() + second.value("targetId").toString();
  });
  if (rows != rows_) {
    beginResetModel();
    rows_ = std::move(rows);
    endResetModel();
  }
  updateDriveNotifications();
  emit changed();
}
bool StorageService::visibleTarget(const QString& targetId, const char* capability) const {
  return std::ranges::any_of(rows_, [&](const auto& row) {
    return (row.value("targetId").toString() == targetId || row.value("driveId").toString() == targetId) &&
           row.value(QLatin1String(capability)).toBool();
  });
}
QString StorageService::operationTextFor(const QString& targetId) const {
  if (launching_files_.contains(targetId)) {
    return tr("Opening Files…");
  }
  const auto iterator = in_flight_ops_.constFind(targetId);
  if (iterator == in_flight_ops_.constEnd()) {
    return {};
  }
  switch (iterator.value()) {
    case StorageOperation::Mount:
      return tr("Mounting…");
    case StorageOperation::Unmount:
      return tr("Unmounting…");
    case StorageOperation::Eject:
      return tr("Ejecting…");
    case StorageOperation::PowerOff:
      return tr("Powering off…");
  }
  return {};
}
QString StorageService::errorTextFor(const QString& targetId) const {
  const auto iterator = last_errors_.constFind(targetId);
  return iterator == last_errors_.constEnd() ? QString() : iterator->message;
}
void StorageService::beginOperation(const QString& targetId, StorageOperation operation) {
  last_errors_.remove(targetId);
  in_flight_ops_.insert(targetId, operation);
  if (operation == StorageOperation::Eject || operation == StorageOperation::PowerOff) {
    pending_removals_.insert(targetId,
                             {.drive = known_drives_.value(targetId),
                              .scope = controller_->removalScope(targetId, operation == StorageOperation::PowerOff),
                              .disconnected = {}});
  }
  refresh();
}
void StorageService::updateDriveNotifications() {
  if (!available()) {
    known_drives_.clear();
    pending_removals_.clear();
    discovery_complete_ = false;
    return;
  }
  const auto visible = driveIds();
  for (const auto& id : visible) {
    const bool connected = !known_drives_.contains(id);
    auto& drive = known_drives_[id];
    drive.label = driveLabel(id);
    drive.icon = driveIconName(id);
    if (connected && discovery_complete_) {
      sendStorageNotification(tr("Drive connected"), drive);
    }
  }
  discovery_complete_ = true;
  // UDisks service loss clears both models before availableChanged. Wait for the full snapshot.
  if (known_drives_.size() > visible.size() && !disconnect_check_queued_) {
    disconnect_check_queued_ = true;
    QTimer::singleShot(0, this, &StorageService::checkDisconnectedDrives);
  }
}
void StorageService::checkDisconnectedDrives() {
  disconnect_check_queued_ = false;
  for (auto it = known_drives_.begin(); it != known_drives_.end();) {
    const auto drive = controller_->drives()->find(it.key());
    if (drive && drive->mediaPresent) {
      // Volumes can disappear independently of the physical drive.
      ++it;
      continue;
    }
    if (!it->safe_to_remove) {
      auto removal = std::ranges::find_if(pending_removals_,
                                          [&](const auto& pending) { return pending.scope.contains(it.key()); });
      if (removal != pending_removals_.end()) {
        removal->disconnected.append(*it);
        removal->scope.removeAll(it.key());
      } else {
        sendStorageNotification(tr("Drive disconnected"), *it);
      }
    }
    it = known_drives_.erase(it);
  }
}
void StorageService::finishRemoval(const StorageResult& result) {
  if (!pending_removals_.contains(result.targetId)) {
    return;
  }
  const auto removal = pending_removals_.take(result.targetId);
  if (result.succeeded()) {
    for (const auto& id : removal.scope) {
      auto drive = known_drives_.find(id);
      if (drive != known_drives_.end()) {
        drive->safe_to_remove = true;
      }
    }
    sendStorageNotification(tr("Safe to remove"), removal.drive);
  } else {
    for (const auto& drive : removal.disconnected) {
      sendStorageNotification(tr("Drive disconnected"), drive);
    }
  }
}
void StorageService::sendStorageNotification(const QString& summary, const DriveNotification& drive) {
  auto message = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
  message << QStringLiteral("holonight-shell") << 0U << drive.icon << summary << drive.label.toHtmlEscaped() << QStringList{}
          << QVariantMap{{QStringLiteral("transient"), true},
                         {QStringLiteral("category"), QString::fromLatin1(kStorageNotificationCategory)},}
          << 5000;
  QDBusConnection::sessionBus().asyncCall(message);
}

void StorageService::mount(const QString& targetId) {
  if (!visibleTarget(targetId, "canMount") || in_flight_ops_.contains(targetId)) {
    return;
  }
  beginOperation(targetId, StorageOperation::Mount);
  controller_->mount(targetId);
}
void StorageService::unmount(const QString& targetId) {
  if (!visibleTarget(targetId, "canUnmount") || in_flight_ops_.contains(targetId)) {
    return;
  }
  beginOperation(targetId, StorageOperation::Unmount);
  controller_->unmount(targetId);
}
void StorageService::eject(const QString& targetId) {
  if (!visibleTarget(targetId, "canEject") || in_flight_ops_.contains(targetId)) {
    return;
  }
  beginOperation(targetId, StorageOperation::Eject);
  controller_->eject(targetId);
}
void StorageService::powerOff(const QString& targetId) {
  if (!visibleTarget(targetId, "canPowerOff") || in_flight_ops_.contains(targetId)) {
    return;
  }
  beginOperation(targetId, StorageOperation::PowerOff);
  controller_->powerOff(targetId, controller_->removalScope(targetId, true));
}
void StorageService::retry(const QString& targetId) {
  const auto iterator = last_errors_.constFind(targetId);
  if (iterator == last_errors_.constEnd()) {
    return;
  }
  if (iterator->retry_open) {
    openVolume(targetId);
    return;
  }
  switch (iterator->operation) {
    case StorageOperation::Mount:
      mount(targetId);
      return;
    case StorageOperation::Unmount:
      unmount(targetId);
      return;
    case StorageOperation::Eject:
      eject(targetId);
      return;
    case StorageOperation::PowerOff:
      powerOff(targetId);
      return;
  }
}
void StorageService::openVolume(const QString& targetId) {
  for (const auto& row : rows_) {
    if (row.value("targetId").toString() != targetId || row.value("busy").toBool() || row.value("locked").toBool()) {
      continue;
    }
    if (row.value("mounted").toBool()) {
      const auto volume = controller_->volumes()->find(targetId);
      if (volume && !volume->mountPoints.isEmpty()) {
        launchFiles(volume->mountPoints.first(), targetId);
      }
    } else if (row.value("canMount").toBool()) {
      pending_open_after_mount_.insert(targetId);
      mount(targetId);
    }
    return;
  }
}

QString StorageService::driveLabel(const QString& targetId) const {
  const auto drive = controller_->drives()->find(targetId);
  return drive ? driveName(*drive) : tr("Storage device");
}

QStringList StorageService::statusIconCandidates() const {
  return {"removable-devices", "removable-devices-symbolic",     "device-notifier-symbolic",
          "device-notifier",   "drive-removable-media-symbolic", "drive-removable-media"};
}

QString StorageService::statusIconName() const {
  const auto icon = firstIcon(statusIconCandidates());
  return icon.isEmpty() ? QStringLiteral("drive-removable-media") : icon;
}

QString StorageService::driveIconName(const QString& driveId) const { return firstIcon(driveIconCandidates(driveId)); }

QStringList StorageService::driveIconCandidates(const QString& driveId) const {
  const auto drive = controller_->drives()->find(driveId);
  QStringList names;
  switch (drive ? classifyDevice(*drive) : DeviceKind::Unknown) {
    case DeviceKind::Optical:
      names = {"drive-optical-symbolic", "drive-optical", "media-optical-symbolic", "media-optical"};
      break;
    case DeviceKind::Thumb:
      names = {
          "drive-removable-symbolic",
          "drive-removable",
          "drive-removable-media-usb-pendrive-symbolic",
          "drive-removable-media-usb-pendrive",
      };
      break;
    case DeviceKind::Sd:
    case DeviceKind::Mmc:
      names = {"media-flash-sd-mmc-symbolic", "media-flash-sd-mmc", "media-flash-symbolic", "media-flash"};
      break;
    case DeviceKind::MemoryStick:
      names = {"media-flash-memory-stick-symbolic", "media-flash-memory-stick", "media-flash-symbolic", "media-flash"};
      break;
    case DeviceKind::SmartMedia:
      names = {"media-flash-smart-media", "media-flash-smart-media-symbolic", "media-flash-symbolic", "media-flash"};
      break;
    case DeviceKind::CompactFlash:
    case DeviceKind::Flash:
      names = {"media-flash-symbolic", "media-flash"};
      break;
    case DeviceKind::Floppy:
    case DeviceKind::Zip:
    case DeviceKind::Jaz:
      names = {"media-floppy-symbolic", "media-floppy"};
      break;
    case DeviceKind::HardDisk:
      names = {"drive-harddisk-symbolic", "drive-harddisk"};
      break;
    case DeviceKind::SolidState:
      names = {
          "drive-ssd-symbolic",      "drive-ssd",     "drive-harddisk-solidstate-symbolic", "drive-harddisk-solidstate",
          "drive-harddisk-symbolic", "drive-harddisk"};
      break;
    case DeviceKind::Unknown:
      break;
  }
  names << QStringLiteral("drive-removable-media-symbolic") << QStringLiteral("drive-removable-media");
  return names;
}

QString StorageService::driveSubtitle(const QString& driveId) const {
  const auto drive = controller_->drives()->find(driveId);
  if (!drive) {
    return {};
  }
  QStringList parts;
  if (!drive->connectionBus.isEmpty()) {
    parts.append(drive->connectionBus.toUpper());
  }
  switch (classifyDevice(*drive)) {
    case DeviceKind::Optical:
      parts.append(tr("Optical"));
      break;
    case DeviceKind::Thumb:
      parts.append(drive->connectionBus.compare("usb", Qt::CaseInsensitive) == 0 ? tr("Flash drive")
                                                                                 : tr("USB flash drive"));
      break;
    case DeviceKind::Sd:
      parts.append(tr("SD card"));
      break;
    case DeviceKind::Mmc:
      parts.append(tr("MMC card"));
      break;
    case DeviceKind::CompactFlash:
      parts.append(tr("CompactFlash"));
      break;
    case DeviceKind::MemoryStick:
      parts.append(tr("Memory Stick"));
      break;
    case DeviceKind::SmartMedia:
      parts.append(tr("SmartMedia"));
      break;
    case DeviceKind::Floppy:
      parts.append(tr("Floppy disk"));
      break;
    case DeviceKind::Zip:
      parts.append(tr("Zip disk"));
      break;
    case DeviceKind::Jaz:
      parts.append(tr("Jaz disk"));
      break;
    case DeviceKind::Flash:
      parts.append(tr("Flash media"));
      break;
    case DeviceKind::HardDisk:
      parts.append(tr("Hard disk"));
      break;
    case DeviceKind::SolidState:
      parts.append(tr("Solid state"));
      break;
    case DeviceKind::Unknown:
      if (drive->removable || drive->mediaRemovable) {
        parts.append(tr("Removable"));
      }
      break;
  }
  return parts.join(QStringLiteral(" · "));
}
QString StorageService::driveCapacityText(const QString& driveId) const {
  // A disk and its partitions describe overlapping bytes. Prefer the whole-disk record.
  for (const auto& volumeRecord : controller_->volumes()->items()) {
    if (volumeRecord.driveId == driveId && volumeRecord.partitionContainer && volumeRecord.partitionNumber == 0 &&
        volumeRecord.cryptoBackingId.isEmpty() && volumeRecord.capacity > 0) {
      return tr("%1 total").arg(formatBytes(static_cast<qint64>(volumeRecord.capacity)));
    }
  }
  qint64 total = 0;
  bool any = false;
  for (const auto& volumeRecord : controller_->volumes()->items()) {
    if (volumeRecord.driveId == driveId && !volumeRecord.partitionContainer && volumeRecord.cryptoBackingId.isEmpty() &&
        volumeRecord.capacity > 0) {
      total += static_cast<qint64>(volumeRecord.capacity);
      any = true;
    }
  }
  return any ? tr("%1 total").arg(formatBytes(total)) : QString();
}
QString StorageService::driveOperationText(const QString& driveId) const { return operationTextFor(driveId); }
QString StorageService::driveErrorText(const QString& driveId) const { return errorTextFor(driveId); }
bool StorageService::driveCanEject(const QString& driveId) const {
  const auto drive = controller_->drives()->find(driveId);
  return drive && drive->canEject && !controller_->busy(driveId) && !in_flight_ops_.contains(driveId);
}
bool StorageService::driveCanPowerOff(const QString& driveId) const {
  const auto drive = controller_->drives()->find(driveId);
  return drive && drive->canPowerOff && !controller_->busy(driveId) && !in_flight_ops_.contains(driveId);
}

void StorageService::appendOpticalDrives(QList<QVariantMap>& rows) const {
  // Optical media may have no usable filesystem (for example an audio CD).
  for (const auto& drive : controller_->drives()->items()) {
    if (!drive.removable || !drive.mediaPresent || classifyDevice(drive) != DeviceKind::Optical) {
      continue;
    }
    const bool hasRow =
        std::ranges::any_of(rows, [&](const auto& row) { return row.value("driveId").toString() == drive.id; });
    const bool suppressed =
        std::any_of(controller_->volumes()->items().cbegin(), controller_->volumes()->items().cend(),
                    [&](const auto& volumeRecord) {
                      return volumeRecord.driveId == drive.id &&
                             (volumeRecord.hintIgnore || StorageFilter::infrastructure(volumeRecord));
                    });
    if (hasRow || suppressed) {
      continue;
    }
    const bool busy = controller_->busy(drive.id) || in_flight_ops_.contains(drive.id);
    rows.append({
        {"targetId", drive.id},
        {"driveId", drive.id},
        {"name", driveName(drive)},
        {"driveName", driveName(drive)},
        {"stateText", tr("No usable filesystem")},
        {"mounted", false},
        {"busy", busy},
        {"canMount", false},
        {"canUnmount", false},
        {"supportsRemoval", drive.canEject || drive.canPowerOff},
        {"canEject", drive.canEject && !busy},
        {"canPowerOff", drive.canPowerOff && !busy},
        {"usedBytes", static_cast<qint64>(0)},
        {"totalBytes", static_cast<qint64>(0)},
        {"freeBytes", static_cast<qint64>(0)},
        {"operationText", operationTextFor(drive.id)},
        {"errorText", errorTextFor(drive.id)},
    });
  }
}

void StorageService::launchFiles(const QString& path, const QString& target) {
  launching_files_.insert(target);
  last_errors_.remove(target);
  error_message_.clear();
  refresh();
  ApplicationLaunchService service;
  auto* launcher = application_launch_service_ != nullptr ? application_launch_service_ : &service;
  launcher->launch({.program = QStringLiteral("hn-files"), .arguments = {path}}, this,
                   [this, target](const QString&, const QString& error) {
                     launching_files_.remove(target);
                     error_message_ = error;
                     if (!error.isEmpty()) {
                       last_errors_.insert(
                           target, {.message = error, .generation = ++next_error_generation_, .retry_open = true});
                     }
                     refresh();
                   });
}

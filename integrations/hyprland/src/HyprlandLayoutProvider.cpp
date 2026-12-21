#include "HyprlandLayoutProvider.h"

#include "ShellHyprlandIpc.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <memory>
#include <xkbcommon/xkbcommon.h>

HyprlandLayoutProvider::HyprlandLayoutProvider(QObject* parent)
    : HyprlandLayoutProvider(std::make_unique<ShellHyprlandIpcClient>(QStringLiteral("HyprlandLayoutProvider:")),
                             parent) {}

HyprlandLayoutProvider::HyprlandLayoutProvider(ShellHyprlandIpcTransportPtr ipc_client, QObject* parent)
    : SwitchableKeyboardLayoutProvider(parent), ipc_client_(std::move(ipc_client)) {}

void HyprlandLayoutProvider::start() {
  if (started_) {
    return;
  }
  started_ = true;
  connectSocket();
}

void HyprlandLayoutProvider::connectSocket() {
  connect(ipc_client_.get(), &ShellHyprlandIpcTransport::eventStreamDisconnected, this, [this] {
    disconnected_ = true;
    refresh_again_ = false;
    targets_.clear();
    ids_.clear();
    layouts_.clear();
    active_index_ = -1;
    setLayoutName({});
    emit layoutsChanged();
    if (requested_index_ >= 0) finishSelection(false);
  });
  connect(ipc_client_.get(), &ShellHyprlandIpcTransport::eventStreamConnected, this,
          &HyprlandLayoutProvider::onEventSocketConnected, Qt::UniqueConnection);
  connect(ipc_client_.get(), &ShellHyprlandIpcTransport::eventLineReceived, this,
          &HyprlandLayoutProvider::processEventLine, Qt::UniqueConnection);
  connect(ipc_client_.get(), &ShellHyprlandIpcTransport::commandFinished, this,
          &HyprlandLayoutProvider::onCommandFinished, Qt::UniqueConnection);
  ipc_client_->connectEventStream();
}

namespace {
QStringList fields(const QJsonObject& keyboard, const QString& key) {
  auto values = keyboard.value(key).toString().split(',');
  for (auto& value : values) value = value.trimmed();
  return values;
}

QString resolveName(const QString& layout, const QString& variant) {
  const auto id = layout.toUtf8();
  const auto option = variant.toUtf8();
  const xkb_rule_names rules{nullptr, nullptr, id.constData(), option.constData(), nullptr};
  auto* context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
  auto* map = context ? xkb_keymap_new_from_names(context, &rules, XKB_KEYMAP_COMPILE_NO_FLAGS) : nullptr;
  const QString name = map ? QString::fromUtf8(xkb_keymap_layout_get_name(map, 0)) : QString{};
  xkb_keymap_unref(map);
  xkb_context_unref(context);
  if (!name.isEmpty()) return name;
  return variant.isEmpty() ? layout : layout + QStringLiteral(" (") + variant + ')';
}
}  // namespace

bool HyprlandLayoutProvider::updateDevices(const QByteArray& response) {
  const auto keyboards = QJsonDocument::fromJson(response).object().value("keyboards").toArray();
  QJsonObject main;
  for (const auto& value : keyboards) {
    const auto keyboard = value.toObject();
    if (keyboard.value("active_keymap").toString().isEmpty()) continue;
    if (main.isEmpty() || keyboard.value("main").toBool()) main = keyboard;
  }
  if (main.isEmpty()) {
    targets_.clear();
    ids_.clear();
    layouts_.clear();
    active_index_ = -1;
    setLayoutName({});
    return false;
  }
  const auto ids = fields(main, "layout");
  const auto variants = fields(main, "variant");
  const auto name = main.value("active_keymap").toString();
  // Compiling XKB maps is only necessary when the ordered configuration changes.
  const bool changed = ids != ids_ || variants != variants_;
  if (changed) {
    ids_ = ids;
    variants_ = variants;
    layouts_.clear();
    if (!ids.contains(QString{})) {
      for (int i = 0; i < ids.size(); ++i) layouts_.append(resolveName(ids[i], variants.value(i)));
    }
  }
  active_index_ = main.value("active_layout_index").toInt(-1);
  if (active_index_ < 0 || active_index_ >= layouts_.size()) active_index_ = layouts_.indexOf(name);
  targets_.clear();
  bool matching = true;
  const bool confirmed = !changed && active_index_ == requested_index_;
  QStringList confirmed_targets;
  for (const auto& value : keyboards) {
    const auto keyboard = value.toObject();
    const auto device = keyboard.value("name").toString();
    const bool same_config = fields(keyboard, "layout") == ids && fields(keyboard, "variant") == variants;
    matching &= same_config;
    targets_.append(device);
    if (same_config && keyboard.value("active_layout_index").toInt(-1) == requested_index_)
      confirmed_targets.append(device);
  }
  if (!matching) targets_ = {main.value("name").toString()};
  if (targets_.contains(QString{}) || active_index_ < 0) targets_.clear();
  setLayoutName(name);
  return confirmed && std::ranges::all_of(requested_targets_,
                                          [&](const auto& target) { return confirmed_targets.contains(target); });
}

void HyprlandLayoutProvider::refresh() {
  if (disconnected_) return;
  if (querying_ || ipc_client_->hasRunningCommand()) {
    refresh_again_ = true;
    return;
  }
  querying_ = true;
  emit layoutsChanged();
  if (!ipc_client_->runCommand("j/devices",
                               [](const QByteArray& data) { return QJsonDocument::fromJson(data).isObject(); }))
    onCommandFinished({}, false);
}

void HyprlandLayoutProvider::selectLayout(int index) {
  requested_index_ = index;
  requested_targets_ = targets_;
  next_target_ = 0;
  failed_ = false;
  sendNext();
}

void HyprlandLayoutProvider::sendNext() {
  while (next_target_ < requested_targets_.size()) {
    const auto device = requested_targets_[next_target_++].toUtf8();
    if (ipc_client_->runCommand("/switchxkblayout " + device + " " + QByteArray::number(requested_index_))) return;
    failed_ = true;
  }
  refresh_again_ = false;
  refresh();
}

void HyprlandLayoutProvider::finishSelection(bool confirmed) {
  requested_index_ = -1;
  emit selectionFinished(confirmed && !failed_ ? QString{}
                                               : tr("Could not confirm the layout on all keyboards. Try again."));
}

void HyprlandLayoutProvider::processEventLine(const QByteArray& line) {
  const auto layout = parseShellHyprlandKeyboardLayoutEvent(line);
  if (layout && requested_index_ < 0) {
    setLayoutName(layout->layout_name);
    active_index_ = layouts_.indexOf(layout->layout_name);
    emit layoutsChanged();
  }
  if (layout || line.startsWith("configreloaded>>") || line.startsWith("deviceadded>>") ||
      line.startsWith("deviceremoved>>")) {
    if (requested_index_ < 0 || querying_) refresh();
  }
}

void HyprlandLayoutProvider::onEventSocketConnected() {
  disconnected_ = false;
  refresh();
}

void HyprlandLayoutProvider::onCommandFinished(const QByteArray& response, bool success) {
  if (requested_index_ >= 0 && !querying_) {
    failed_ |= !success || response.trimmed() != "ok";
    sendNext();
    return;
  }
  querying_ = false;
  if (disconnected_) return;
  if (refresh_again_) {
    refresh_again_ = false;
    refresh();
    return;
  }
  // Keep the previous targets available for a retry if confirmation timed out.
  const bool confirmed = success && updateDevices(response);
  emit layoutsChanged();
  if (requested_index_ >= 0) finishSelection(confirmed);
}

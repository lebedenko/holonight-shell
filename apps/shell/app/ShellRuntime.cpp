#include "ShellRuntime.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

namespace {
QString preferencesPath() {
  return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
         QStringLiteral("/holonight/shell-preferences.ini");
}
}  // namespace

QVariantMap ShellRuntime::resourcesTab() const {
  QSettings preferences(preferencesPath(), QSettings::IniFormat);
  auto tab = sidebar_tabs_.value("resources").toMap();
  tab.insert("pinned", preferences.value("sidebar/resourcesPinned", false).toBool());
  return tab;
}

void ShellRuntime::setResourcesPinned(bool pinned) {
  QSettings preferences(preferencesPath(), QSettings::IniFormat);
  preferences.setValue("sidebar/resourcesPinned", pinned);
  preferences.sync();
  Q_EMIT resourcesPinnedChanged();
}

QVariantList ShellRuntime::sidebarExtensions() const {
  QSettings preferences(preferencesPath(), QSettings::IniFormat);
  const auto unpinned = preferences.value(QStringLiteral("sidebar/unpinned")).toStringList();
  auto order = preferences.value(QStringLiteral("sidebar/order")).toStringList();
  for (const auto& value : sidebarTabs()) {
    const auto tab = value.toMap();
    const auto id = tab.value("id").toString();
    if (tab.value("extension").toBool() && !order.contains(id)) {
      order.append(id);
    }
  }
  order.removeDuplicates();
  QVariantList extensions;
  for (const auto& id : order) {
    auto tab = sidebar_tabs_.value(id).toMap();
    if (tab.value("extension").toBool()) {
      tab.insert("pinned", !unpinned.contains(id));
      extensions.append(tab);
    }
  }
  return extensions;
}

void ShellRuntime::setSidebarExtensionPinned(const QString& id, bool pinned) {
  if (!sidebar_tabs_.value(id).toMap().value("extension").toBool()) {
    return;
  }
  QSettings preferences(preferencesPath(), QSettings::IniFormat);
  auto unpinned = preferences.value(QStringLiteral("sidebar/unpinned")).toStringList();
  unpinned.removeAll(id);
  if (!pinned) {
    unpinned.append(id);
  }
  preferences.setValue(QStringLiteral("sidebar/unpinned"), unpinned);
  preferences.sync();
  Q_EMIT sidebarExtensionsChanged();
}

void ShellRuntime::moveSidebarExtension(const QString& id, int direction) {
  QStringList order;
  for (const auto& value : sidebarExtensions()) {
    order.append(value.toMap().value("id").toString());
  }
  const auto index = order.indexOf(id);
  if (index < 0 || (direction != -1 && direction != 1) || index + direction < 0 || index + direction >= order.size()) {
    return;
  }
  order.move(index, index + direction);
  QSettings preferences(preferencesPath(), QSettings::IniFormat);
  auto saved = preferences.value(QStringLiteral("sidebar/order")).toStringList();
  for (const auto& enabled : order) {
    saved.removeAll(enabled);
  }
  preferences.setValue(QStringLiteral("sidebar/order"), order + saved);
  preferences.sync();
  Q_EMIT sidebarExtensionsChanged();
}

QVariantList ShellRuntime::sidebarTabs() const {
  QVariantList ordered(sidebar_tabs_.size());
  for (const auto& registration : sidebar_tabs_) {
    ordered[registration.toMap().value("index").toInt()] = registration;
  }
  return ordered;
}

int ShellRuntime::sidebarTabIndex(const QString& id) const {
  return sidebar_tabs_.value(id).toMap().value("index", -1).toInt();
}

int ShellRuntime::sidebarTabIndexOrOverview(const QString& id) const {
  const int index = sidebarTabIndex(id);
  return index >= 0 ? index : sidebarTabIndex(QStringLiteral("overview"));
}

QVariantMap ShellRuntime::loadSidebarTabs() {
  QVariantMap tabs;
  const auto add = [&tabs](const QString& id, const QString& label, const QString& icon, const QUrl& component,
                           bool extension = false, const QUrl& icon_source = {}) {
    tabs.insert(id, QVariantMap{{"id", id},
                                {"label", label},
                                {"iconName", icon},
                                {"iconSource", icon_source},
                                {"source", component},
                                {"extension", extension},
                                {"index", tabs.size()}});
  };
  const QString base = QStringLiteral("qrc:/HolonightShell/RightSidebar/Tabs/");
  add("overview", tr("Overview"), "overview", QUrl(base + "Overview/SidebarOverview.qml"));
  add("calendar", tr("Calendar"), "calendar", QUrl(base + "Calendar/SidebarCalendar.qml"));
  add("notifications", tr("Notifications"), "notifications", QUrl(base + "Notifications/SidebarNotifications.qml"));
  add("system", tr("System"), "system", QUrl(base + "System/SidebarSystem.qml"));
  add("quick-settings", tr("Quick Settings"), "settings", QUrl(base + "QuickSettings/SidebarQuickSettings.qml"));

  add("resources", tr("Resources"), "pulse", QUrl(base + "Resources/SidebarResources.qml"));

  const QDir directory(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/holonight");
  QFile manifest(directory.filePath("sidebar-extensions.json"));
  if (!manifest.exists()) return tabs;
  if (!manifest.open(QIODevice::ReadOnly)) {
    qWarning() << "Cannot open sidebar extension manifest:" << manifest.errorString();
    return tabs;
  }
  const auto document = QJsonDocument::fromJson(manifest.readAll());
  if (!document.isArray()) {
    qWarning() << "Sidebar extension manifest must be a JSON array";
    return tabs;
  }
  for (const auto& value : document.array()) {
    const auto entry = value.toObject();
    if (entry.value("enabled") != true) continue;
    const auto id = entry.value("id").toString().trimmed();
    const auto label = entry.value("label").toString().trimmed();
    const auto icon = entry.value("icon").toString().trimmed();
    const auto source = entry.value("component").toString();
    const QFileInfo file(directory.absoluteFilePath(source));
    if (id.isEmpty() || id == QStringLiteral("media") || tabs.contains(id) || label.isEmpty() || icon.isEmpty() ||
        source.isEmpty() || file.suffix() != "qml" || !file.isFile() || !file.isReadable()) {
      qWarning() << "Invalid sidebar extension registration:" << id;
      continue;
    }
    QUrl icon_source;
    const auto icon_path = entry.value("iconSource").toString();
    const QFileInfo icon_file(directory.absoluteFilePath(icon_path));
    if (icon_file.suffix().compare("svg", Qt::CaseInsensitive) == 0 && icon_file.isFile() && icon_file.isReadable()) {
      icon_source = QUrl::fromLocalFile(icon_file.absoluteFilePath());
    }
    add(id, label, icon, QUrl::fromLocalFile(file.absoluteFilePath()), true, icon_source);
  }
  return tabs;
}

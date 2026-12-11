#include "ShellRuntime.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>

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
                           int width, const QUrl& icon_source = {}) {
    tabs.insert(id, QVariantMap{{"id", id},
                                {"label", label},
                                {"iconName", icon},
                                {"iconSource", icon_source},
                                {"source", component},
                                {"width", width},
                                {"index", tabs.size()}});
  };
  const QString base = QStringLiteral("qrc:/HolonightShell/RightSidebar/Tabs/");
  add("overview", "Overview", "overview", QUrl(base + "Overview/SidebarOverview.qml"), 360);
  add("calendar", "Calendar", "calendar", QUrl(base + "Calendar/SidebarCalendar.qml"), 400);
  add("notifications", "Notifications", "notifications", QUrl(base + "Notifications/SidebarNotifications.qml"), 380);
  add("system", "System", "system", QUrl(base + "System/SidebarSystem.qml"), 340);
  add("quick-settings", "Applications", "applications", QUrl(base + "QuickSettings/SidebarQuickSettings.qml"), 320);
  add("media", "Settings", "settings", QUrl(base + "Media/SidebarMedia.qml"), 300);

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
    const auto width = entry.contains("preferredWidth") ? entry.value("preferredWidth").toInt(-1) : 360;
    if (id.isEmpty() || tabs.contains(id) || label.isEmpty() || icon.isEmpty() || source.isEmpty() ||
        file.suffix() != "qml" || !file.isFile() || !file.isReadable() || width <= 0) {
      qWarning() << "Invalid sidebar extension registration:" << id;
      continue;
    }
    QUrl icon_source;
    const auto icon_path = entry.value("iconSource").toString();
    const QFileInfo icon_file(directory.absoluteFilePath(icon_path));
    if (icon_file.suffix().compare("svg", Qt::CaseInsensitive) == 0 && icon_file.isFile() && icon_file.isReadable()) {
      icon_source = QUrl::fromLocalFile(icon_file.absoluteFilePath());
    }
    add(id, label, icon, QUrl::fromLocalFile(file.absoluteFilePath()), width, icon_source);
  }
  return tabs;
}

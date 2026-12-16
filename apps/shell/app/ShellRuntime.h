#pragma once
#include <QObject>
#include <QVariant>
#include <QtQml/qqmlregistration.h>
class ShellRuntime : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool troubleshootEnabled READ troubleshootEnabled CONSTANT)
  Q_PROPERTY(QVariantList sidebarTabs READ sidebarTabs CONSTANT)
  Q_PROPERTY(QVariantList sidebarExtensions READ sidebarExtensions NOTIFY sidebarExtensionsChanged)
  Q_PROPERTY(QVariantMap resourcesTab READ resourcesTab NOTIFY resourcesPinnedChanged)
 public:
  explicit ShellRuntime(QObject* parent = nullptr)
      : QObject(parent), troubleshoot_enabled_(qgetenv("HOLONIGHT_TROUBLESHOOT") == "true") {}
  [[nodiscard]] bool troubleshootEnabled() const { return troubleshoot_enabled_; }

  [[nodiscard]] QVariantList sidebarTabs() const;
  QVariantMap resourcesTab() const;
  Q_INVOKABLE void setResourcesPinned(bool pinned);
  [[nodiscard]] QVariantList sidebarExtensions() const;
  Q_INVOKABLE void setSidebarExtensionPinned(const QString& id, bool pinned);
  Q_INVOKABLE void moveSidebarExtension(const QString& id, int direction);
  [[nodiscard]] int sidebarTabIndexOrOverview(const QString& id) const;
  Q_INVOKABLE int sidebarTabIndex(const QString& id) const;

 Q_SIGNALS:
  void sidebarExtensionsChanged();
  void resourcesPinnedChanged();

 private:
  const QVariantMap sidebar_tabs_ = loadSidebarTabs();
  static QVariantMap loadSidebarTabs();
  const bool troubleshoot_enabled_;
};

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
 public:
  explicit ShellRuntime(QObject* parent = nullptr)
      : QObject(parent), troubleshoot_enabled_(qgetenv("HOLONIGHT_TROUBLESHOOT") == "true") {}
  [[nodiscard]] bool troubleshootEnabled() const { return troubleshoot_enabled_; }

  [[nodiscard]] QVariantList sidebarTabs() const;
  [[nodiscard]] int sidebarTabIndexOrOverview(const QString& id) const;
  Q_INVOKABLE int sidebarTabIndex(const QString& id) const;

 private:
  const QVariantMap sidebar_tabs_ = loadSidebarTabs();
  static QVariantMap loadSidebarTabs();
  const bool troubleshoot_enabled_;
};

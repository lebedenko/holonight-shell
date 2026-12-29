#pragma once

#include <QObject>

class NotificationRuleModel;
class NotificationService;

class NotificationSettings final : public QObject {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.holonight.Shell.NotificationSettings1")

 public:
  NotificationSettings(NotificationRuleModel* rules, NotificationService* service);

 public Q_SLOTS:
  QString Snapshot() const;
  bool SetEnabled(const QString& appName, bool enabled);
  bool SetUrgencyFilter(const QString& appName, int filter);

 Q_SIGNALS:
  void Changed();

 private:
  int rowFor(const QString& name) const;
  NotificationRuleModel* rules_;
  NotificationService* service_;
};

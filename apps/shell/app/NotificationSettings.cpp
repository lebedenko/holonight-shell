#include "NotificationSettings.h"

#include "NotificationRuleModel.h"
#include "NotificationService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

NotificationSettings::NotificationSettings(NotificationRuleModel* rules, NotificationService* service)
    : QObject(service), rules_(rules), service_(service) {
  connect(service, &NotificationService::daemonConflictChanged, this, &NotificationSettings::Changed);
  connect(rules, &NotificationRuleModel::rowsInserted, this, &NotificationSettings::Changed);
  connect(rules, &NotificationRuleModel::rowsRemoved, this, &NotificationSettings::Changed);
  connect(rules, &NotificationRuleModel::modelReset, this, &NotificationSettings::Changed);
  connect(rules, &NotificationRuleModel::dataChanged, this,
          [this](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
            if (roles != QList<int>{NotificationRuleModel::LastSeenMsRole}) {
              emit Changed();
            }
          });
}

QString NotificationSettings::Snapshot() const {
  QJsonArray apps;
  for (int row = 0; row < rules_->rowCount(); ++row) {
    const auto index = rules_->index(row);
    QString icon = index.data(NotificationRuleModel::DisplayIconRole).toString();
    // The Shell logo resource is private to this executable.
    if (icon == "qrc:/HolonightShell/logo.png") icon = "holonight-shell";
    apps.append(QJsonObject{{"appName", index.data(NotificationRuleModel::AppNameRole).toString()},
                            {"displayName", index.data(NotificationRuleModel::DisplayNameRole).toString()},
                            {"displayIcon", icon},
                            {"enabled", index.data(NotificationRuleModel::EnabledRole).toBool()},
                            {"urgencyFilter", index.data(NotificationRuleModel::UrgencyFilterRole).toInt()}});
  }
  const QJsonObject snapshot{{"rules", apps},
                             {"daemonConflict", service_->daemonConflict()},
                             {"daemonConflictOwner", service_->daemonConflictOwner()}};
  return QString::fromUtf8(QJsonDocument(snapshot).toJson(QJsonDocument::Compact));
}

int NotificationSettings::rowFor(const QString& name) const {
  for (int row = 0; row < rules_->rowCount(); ++row) {
    if (rules_->rules().at(row).app_name == name) {
      return row;
    }
  }
  return -1;
}

bool NotificationSettings::SetEnabled(const QString& appName, bool enabled) {
  const int row = rowFor(appName);
  if (row < 0) return false;
  rules_->setEnabled(row, enabled);
  return true;
}

bool NotificationSettings::SetUrgencyFilter(const QString& appName, int filter) {
  const int row = rowFor(appName);
  if (row < 0 || filter < 0 || filter > 3) return false;
  rules_->setUrgencyFilter(row, filter);
  return true;
}

#include "NotificationRuleModel.h"
#include "NotificationService.h"
#include "NotificationSettings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>

#include <gtest/gtest.h>

TEST(NotificationSettings, OnlyPublishesDisplayChangesAndValidatesEditsByName) {
  NotificationRuleModel rules;
  NotificationService service(nullptr, nullptr, &rules);
  NotificationSettings settings(&rules, &service);
  QSignalSpy changed(&settings, &NotificationSettings::Changed);
  const auto snapshot = [&] { return QJsonDocument::fromJson(settings.Snapshot().toUtf8()).object(); };
  EXPECT_TRUE(snapshot()["rules"].toArray().isEmpty());
  rules.ensureApp("Chat");
  rules.ensureApp("Mail");
  rules.ensureApp("Mail");
  EXPECT_FALSE(settings.SetEnabled("Unknown", false));
  EXPECT_FALSE(settings.SetUrgencyFilter("Unknown", 1));
  EXPECT_FALSE(settings.SetUrgencyFilter("Mail", -1));
  EXPECT_FALSE(settings.SetUrgencyFilter("Mail", 4));
  EXPECT_EQ(changed.count(), 2);
  EXPECT_TRUE(settings.SetEnabled("Mail", false));
  EXPECT_TRUE(settings.SetUrgencyFilter("Mail", 3));
  service.setDaemonConflict("other-daemon");
  EXPECT_EQ(changed.count(), 5);
  const auto data = snapshot();
  EXPECT_TRUE(data["daemonConflict"].toBool());
  EXPECT_EQ(data["daemonConflictOwner"].toString(), "other-daemon");
  const auto apps = data["rules"].toArray();
  ASSERT_EQ(apps.size(), 2);
  EXPECT_TRUE(apps[0].toObject()["enabled"].toBool());
  EXPECT_EQ(apps[1].toObject()["appName"].toString(), "Mail");
  EXPECT_FALSE(apps[1].toObject()["enabled"].toBool());
  EXPECT_EQ(apps[1].toObject()["urgencyFilter"].toInt(), 3);
}

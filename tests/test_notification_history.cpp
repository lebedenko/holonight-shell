#include "ConfigService.h"
#include "NotificationService.h"
#include "NotificationStore.h"
#include "NotificationTypes.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <gtest/gtest.h>

using namespace HoloNight::ShellConfig;

namespace {

void writeFile(const QString& path, const QByteArray& content) {
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile file(path);
  ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
  ASSERT_EQ(file.write(content), content.size());
}

NotificationData makeHistoryNotif(const QString& summary) {
  NotificationData data;
  data.monitor_name = QStringLiteral("DP-1");
  data.app_name = QStringLiteral("app");
  data.summary = summary;
  data.app_icon = QStringLiteral("dialog-information");
  data.expire_timeout_ms = 0;
  return data;
}

NotificationHistoryItem makeHistoryItem(const QString& summary, const QString& body) {
  NotificationHistoryItem item;
  item.id = 1;
  item.app_name = QStringLiteral("app");
  item.summary = summary;
  item.body = body;
  item.app_icon = QStringLiteral("dialog-information");
  item.urgency = 1;
  item.timestamp_ms = 1718000000000;
  item.closed_reason = 1;
  item.read = true;
  return item;
}

}  // namespace

TEST(NotificationStore, loadRejectsWrongVersion) {
  QTemporaryDir state_dir;
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());

  const QString path = state_dir.path() + QStringLiteral("/holonight/notifications/history.json");
  writeFile(path, R"({"version":2,"entries":[]})");

  NotificationStore store(NotificationHistoryConfig{});
  EXPECT_TRUE(store.load().isEmpty());

  qunsetenv("XDG_STATE_HOME");
}

TEST(NotificationStore, loadSkipsMalformedRequiredFields) {
  QTemporaryDir state_dir;
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());

  const QString path = state_dir.path() + QStringLiteral("/holonight/notifications/history.json");
  writeFile(path,
            R"({
              "version": 1,
              "entries": [
                {
                  "id": 1,
                  "appName": "app",
                  "appClass": "",
                  "summary": "valid",
                  "appIcon": "dialog-information",
                  "urgency": 1,
                  "timestampMs": 1718000000000,
                  "closedReason": 1,
                  "read": true,
                  "actions": []
                },
                {
                  "id": 2,
                  "appName": "app",
                  "appClass": "",
                  "summary": 42,
                  "appIcon": "dialog-information",
                  "urgency": 1,
                  "timestampMs": 1718000000000,
                  "closedReason": 1,
                  "read": true,
                  "actions": []
                }
              ]
            })");

  NotificationStore store(NotificationHistoryConfig{});
  const QList<NotificationHistoryItem> items = store.load();
  ASSERT_EQ(items.size(), 1);
  EXPECT_EQ(items.front().summary, QStringLiteral("valid"));

  qunsetenv("XDG_STATE_HOME");
}

TEST(NotificationStore, updateConfigAppliesToNextPersist) {
  QTemporaryDir state_dir;
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());

  NotificationHistoryConfig config;
  config.persist_body = true;
  NotificationStore store(config);
  QSignalSpy write_spy(&store, &NotificationStore::writeCompleted);

  config.persist_body = false;
  store.updateConfig(config);
  store.persist({makeHistoryItem(QStringLiteral("summary"), QStringLiteral("private body"))});

  ASSERT_TRUE(write_spy.wait(2000));

  QFile file(store.historyFilePath());
  ASSERT_TRUE(file.open(QIODevice::ReadOnly));
  const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
  ASSERT_TRUE(doc.isObject());
  const QJsonArray entries = doc.object().value(QStringLiteral("entries")).toArray();
  ASSERT_EQ(entries.size(), 1);
  EXPECT_FALSE(entries.at(0).toObject().contains(QStringLiteral("body")));

  qunsetenv("XDG_STATE_HOME");
}

TEST(NotificationServiceHistory, closePersistsBoundedHistoryInMemory) {
  QTemporaryDir config_dir;
  QTemporaryDir state_dir;
  ASSERT_TRUE(config_dir.isValid());
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_CONFIG_HOME", config_dir.path().toUtf8());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());

  const QString config_path = config_dir.path() + QStringLiteral("/holonight/config.toml");
  writeFile(config_path,
            "[notifications.history]\n"
            "enabled = true\n"
            "max_items = 1\n"
            "max_age_days = 14\n"
            "persist_body = true\n");

  ConfigService config;
  NotificationService service(&config, nullptr);

  const uint32_t first = service.addOrReplace(makeHistoryNotif(QStringLiteral("first")));
  service.requestClose(first);
  const uint32_t second = service.addOrReplace(makeHistoryNotif(QStringLiteral("second")));
  service.requestClose(second);

  const QVariantList groups = service.recentHistoryGrouped(10);
  ASSERT_EQ(groups.size(), 1);
  const QVariantMap group = groups.front().toMap();
  EXPECT_EQ(group.value(QStringLiteral("totalCount")).toInt(), 1);
  EXPECT_EQ(group.value(QStringLiteral("latestSummary")).toString(), QStringLiteral("second"));
  EXPECT_EQ(service.unreadCount(), 1);

  qunsetenv("XDG_CONFIG_HOME");
  qunsetenv("XDG_STATE_HOME");
}

TEST(NotificationServiceHistory, SavedShellWarningsUseBundledIconWithoutReplacingBatteryArtwork) {
  QTemporaryDir config_dir;
  QTemporaryDir state_dir;
  ASSERT_TRUE(config_dir.isValid());
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_CONFIG_HOME", config_dir.path().toUtf8());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());
  const auto restore = qScopeGuard([] {
    qunsetenv("XDG_CONFIG_HOME");
    qunsetenv("XDG_STATE_HOME");
  });
  writeFile(config_dir.filePath("holonight/config.toml"), "[notifications.history]\nenabled = true\n");
  ConfigService config;
  auto warning = makeHistoryItem("No idle daemon detected", {});
  warning.app_name = "HoloNight Shell";
  warning.app_icon.clear();
  warning.timestamp_ms = QDateTime::currentMSecsSinceEpoch();
  auto battery = warning;
  battery.id = 2;
  battery.summary = "Low battery";
  battery.app_icon = "battery-low";
  {
    NotificationStore store(config.notificationHistory());
    store.persist({battery, warning});
  }

  const QString icon = QStringLiteral("qrc:/HolonightShell/holonight-shell.svg");
  {
    NotificationService service(&config, nullptr);
    EXPECT_EQ(service.recentHistory(1).value(0).toMap().value("appIcon").toString(), icon);
    EXPECT_EQ(service.recentHistoryGrouped(1).value(0).toMap().value("appIcon").toString(), icon);
    const auto group = service.historyByDay().value(0).toMap();
    EXPECT_EQ(group.value("appIcon").toString(), icon);
    const auto members = group.value("members").toList();
    ASSERT_EQ(members.size(), 2);
    EXPECT_EQ(members.first().toMap().value("appIcon").toString(), icon);
    EXPECT_EQ(members.last().toMap().value("appIcon").toString(), battery.app_icon);
  }
  NotificationStore store(config.notificationHistory());
  const auto saved = store.load();
  ASSERT_EQ(saved.size(), 2);
  EXPECT_TRUE(saved.last().app_icon.isEmpty());
}

TEST(NotificationServiceHistory, BluetoothMembersRetainIconsAfterReload) {
  QTemporaryDir config_dir;
  QTemporaryDir state_dir;
  ASSERT_TRUE(config_dir.isValid());
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_CONFIG_HOME", config_dir.path().toUtf8());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());
  const auto restore = qScopeGuard([] {
    qunsetenv("XDG_CONFIG_HOME");
    qunsetenv("XDG_STATE_HOME");
  });
  writeFile(config_dir.filePath("holonight/config.toml"),
            "[notifications.history]\nenabled = true\nmax_age_days = 14\n");

  ConfigService config;
  {
    NotificationService service(&config, nullptr);
    auto data = makeHistoryNotif("Keyboard");
    data.app_name = "Bluetooth";
    data.app_icon = "input-keyboard-symbolic";
    service.requestClose(service.addOrReplace(data));
    data.summary = "Headphones";
    data.app_icon = "audio-headphones-symbolic";
    service.requestClose(service.addOrReplace(data));
  }
  NotificationService reopened(&config, nullptr);
  const auto history = reopened.historyByDay();
  ASSERT_EQ(history.size(), 1);
  const auto group = history.first().toMap();
  EXPECT_EQ(group.value("appIcon").toString(), "audio-headphones-symbolic");
  const auto members = group.value("members").toList();
  ASSERT_EQ(members.size(), 2);
  EXPECT_EQ(members.first().toMap().value("appIcon").toString(), "audio-headphones-symbolic");
  EXPECT_EQ(members.last().toMap().value("appIcon").toString(), "input-keyboard-symbolic");
}

TEST(NotificationServiceHistory, ClearUpdatesReadHistoryAndPersistsWithoutDismissingToast) {
  QTemporaryDir config_dir;
  QTemporaryDir state_dir;
  ASSERT_TRUE(config_dir.isValid());
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_CONFIG_HOME", config_dir.path().toUtf8());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());
  const auto restore = qScopeGuard([] {
    qunsetenv("XDG_CONFIG_HOME");
    qunsetenv("XDG_STATE_HOME");
  });
  writeFile(config_dir.filePath("holonight/config.toml"),
            "[notifications.history]\nenabled = true\nmax_age_days = 14\n");

  ConfigService config;
  {
    auto yesterday = makeHistoryItem(QStringLiteral("Yesterday"), {});
    yesterday.timestamp_ms = QDateTime::currentDateTime().addDays(-1).toMSecsSinceEpoch();
    NotificationStore store(config.notificationHistory());
    store.persist({yesterday});
  }
  {
    NotificationService service(&config, nullptr);
    const uint32_t closed = service.addOrReplace(makeHistoryNotif(QStringLiteral("Today")));
    const uint32_t live = service.addOrReplace(makeHistoryNotif(QStringLiteral("Active toast")));
    service.requestClose(closed);
    service.onSidebarOpened(QStringLiteral("DP-1"));
    ASSERT_EQ(service.unreadCount(), 0);
    const auto history = service.historyByDay();
    ASSERT_EQ(history.size(), 2);
    EXPECT_TRUE(history.front().toMap().value("today").toBool());
    EXPECT_FALSE(history.back().toMap().value("today").toBool());
    EXPECT_EQ(service.recentHistoryGrouped(3).size(), 1);

    QSignalSpy changed(&service, &NotificationService::historyChanged);
    QSignalSpy unread(&service, &NotificationService::unreadCountChanged);
    QSignalSpy dismissed(&service, &NotificationService::notificationClosed);
    service.clearHistory();

    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(unread.count(), 0);
    EXPECT_EQ(dismissed.count(), 0);
    EXPECT_EQ(service.rowCount(), 1);
    EXPECT_EQ(service.index(0).data(NotificationService::NotifIdRole).toUInt(), live);
    EXPECT_TRUE(service.historyByDay().isEmpty());
    EXPECT_TRUE(service.recentHistoryGrouped(3).isEmpty());
  }
  NotificationService reopened(&config, nullptr);
  EXPECT_TRUE(reopened.historyByDay().isEmpty());
}

TEST(NotificationServiceHistory, RecentHistoryPreservesIndividualEntriesAndNewestFirstTies) {
  QTemporaryDir config_dir;
  QTemporaryDir state_dir;
  ASSERT_TRUE(config_dir.isValid());
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_CONFIG_HOME", config_dir.path().toUtf8());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());
  const auto restore = qScopeGuard([] {
    qunsetenv("XDG_CONFIG_HOME");
    qunsetenv("XDG_STATE_HOME");
  });
  writeFile(config_dir.filePath("holonight/config.toml"),
            "[notifications.history]\nenabled = true\npersist_body = true\n");
  ConfigService config;
  auto first = makeHistoryItem("First", "First body");
  first.app_name = "Ghostty";
  first.timestamp_ms = QDateTime::currentMSecsSinceEpoch();
  auto older = makeHistoryItem("Older", {});
  older.timestamp_ms = first.timestamp_ms - 1000;
  auto last = first;
  last.summary = "Last";
  last.body = "Line one\nLine two";
  last.app_icon.clear();
  {
    NotificationStore store(config.notificationHistory());
    store.persist({first, older, last});
  }
  NotificationService service(&config, nullptr);
  EXPECT_TRUE(service.recentHistory(-1).isEmpty());
  EXPECT_TRUE(service.recentHistory(0).isEmpty());
  const auto entries = service.recentHistory(10);
  ASSERT_EQ(entries.size(), 3);
  EXPECT_EQ(service.recentHistory(2), entries.first(2));
  const QVariantMap expected{{"appName", last.app_name},
                             {"appIcon", last.app_icon},
                             {"latestSummary", last.summary},
                             {"latestBody", last.body},
                             {"latestTimestampMs", last.timestamp_ms}};
  EXPECT_EQ(entries.front().toMap(), expected);
  EXPECT_EQ(entries.at(1).toMap().value("appIcon").toString(), first.app_icon);
  EXPECT_EQ(entries.at(1).toMap().value("latestSummary").toString(), first.summary);
  EXPECT_EQ(entries.back().toMap().value("latestSummary").toString(), older.summary);
  service.clearHistory();
  EXPECT_TRUE(service.recentHistory(3).isEmpty());
}

TEST(NotificationServiceHistory, SelectiveRemovalUsesStableSnapshotIdsAndLeavesToastsAlone) {
  QTemporaryDir config_dir;
  QTemporaryDir state_dir;
  ASSERT_TRUE(config_dir.isValid());
  ASSERT_TRUE(state_dir.isValid());
  qputenv("XDG_CONFIG_HOME", config_dir.path().toUtf8());
  qputenv("XDG_STATE_HOME", state_dir.path().toUtf8());
  const auto restore = qScopeGuard([] {
    qunsetenv("XDG_CONFIG_HOME");
    qunsetenv("XDG_STATE_HOME");
  });
  writeFile(config_dir.filePath("holonight/config.toml"), "[notifications.history]\nenabled = true\n");
  ConfigService config;
  {
    auto first = makeHistoryItem("First", {});
    first.timestamp_ms = QDateTime::currentMSecsSinceEpoch();
    auto second = first;
    second.summary = "Second";
    auto yesterday = first;
    yesterday.timestamp_ms = QDateTime::currentDateTime().addDays(-1).toMSecsSinceEpoch();
    NotificationStore store(config.notificationHistory());
    store.persist({yesterday, first, second});
  }
  {
    NotificationService service(&config, nullptr);
    const auto members = [&] { return service.historyByDay().value(0).toMap().value("members").toList(); };
    const auto id = [](const QVariant& member) { return member.toMap().value("historyId").toString(); };
    const auto snapshot = members();
    ASSERT_EQ(snapshot.size(), 2);
    const auto newest = id(snapshot.front());
    const auto oldest = id(snapshot.back());
    ASSERT_FALSE(newest.isEmpty());
    ASSERT_NE(oldest, newest);
    service.removeHistoryEntries({newest});
    ASSERT_EQ(members().size(), 1);
    EXPECT_EQ(id(members().front()), oldest);
    EXPECT_EQ(service.historyByDay().front().toMap().value("latestSummary").toString(), "First");

    service.requestClose(service.addOrReplace(makeHistoryNotif("Third")));
    const auto third = id(members().front());
    service.requestClose(service.addOrReplace(makeHistoryNotif("New arrival")));
    const auto live = service.addOrReplace(makeHistoryNotif("Active"));
    ASSERT_EQ(service.unreadCount(), 2);
    QSignalSpy changed(&service, &NotificationService::historyChanged);
    QSignalSpy unread(&service, &NotificationService::unreadCountChanged);
    QSignalSpy closed(&service, &NotificationService::notificationClosed);
    service.removeHistoryEntries({oldest, third, third, newest, "unknown"});
    service.removeHistoryEntries({oldest, third});
    service.removeHistoryEntries({});
    EXPECT_EQ(changed.count(), 1);
    EXPECT_EQ(unread.count(), 1);
    EXPECT_EQ(service.unreadCount(), 1);
    EXPECT_EQ(closed.count(), 0);
    EXPECT_EQ(service.rowCount(), 1);
    EXPECT_EQ(service.index(0).data(NotificationService::NotifIdRole).toUInt(), live);
  }
  NotificationService reopened(&config, nullptr);
  const auto groups = reopened.historyByDay();
  ASSERT_EQ(groups.size(), 2);
  EXPECT_EQ(groups.front().toMap().value("latestSummary").toString(), "New arrival");
  EXPECT_EQ(groups.back().toMap().value("latestSummary").toString(), "First");
  EXPECT_EQ(reopened.recentHistory(10).size(), 2);
}

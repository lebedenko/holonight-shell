#include "ShellRuntime.h"

#include <QDir>
#include <QFile>
#include <QScopeGuard>
#include <QTemporaryDir>

#include <gtest/gtest.h>

TEST(ShellRuntime, CapturesExactStartupValue) {
  const auto saved = qgetenv("HOLONIGHT_TROUBLESHOOT");
  const bool was_set = qEnvironmentVariableIsSet("HOLONIGHT_TROUBLESHOOT");
  for (const auto& value : {
           QByteArray(""),
           QByteArray("false"),
           QByteArray("1"),
           QByteArray("TRUE"),
           QByteArray("True"),
           QByteArray(" true"),
           QByteArray("true "),
           QByteArray("true"),
       }) {
    qputenv("HOLONIGHT_TROUBLESHOOT", value);
    ShellRuntime runtime;
    EXPECT_EQ(runtime.troubleshootEnabled(), value == "true");
    qunsetenv("HOLONIGHT_TROUBLESHOOT");
    EXPECT_EQ(runtime.troubleshootEnabled(), value == "true");
  }
  ShellRuntime unset;
  EXPECT_FALSE(unset.troubleshootEnabled());
  if (was_set) {
    qputenv("HOLONIGHT_TROUBLESHOOT", saved);
  } else {
    qunsetenv("HOLONIGHT_TROUBLESHOOT");
  }
}

TEST(ShellRuntime, ResolvesOpenSidebarTabFromLoadedRegistry) {
  QTemporaryDir config;
  ASSERT_TRUE(config.isValid());
  const auto saved = qgetenv("XDG_CONFIG_HOME");
  const auto restore = qScopeGuard([&saved] {
    if (saved.isNull()) {
      qunsetenv("XDG_CONFIG_HOME");
    } else {
      qputenv("XDG_CONFIG_HOME", saved);
    }
  });
  ASSERT_TRUE(qputenv("XDG_CONFIG_HOME", QFile::encodeName(config.path())));
  const QDir directory(config.filePath("holonight"));
  ASSERT_TRUE(QDir().mkpath(directory.path()));
  QFile component(directory.filePath("Schedule.qml"));
  ASSERT_TRUE(component.open(QIODevice::WriteOnly));
  component.close();
  QFile manifest(directory.filePath("sidebar-extensions.json"));
  ASSERT_TRUE(manifest.open(QIODevice::WriteOnly));
  const QByteArray registrations = R"([
    {"id":"outage-watch.schedule","label":"Schedule","icon":"system","component":"Schedule.qml","enabled":true},
    {"id":"second.page","label":"Second","icon":"system","component":"Schedule.qml","preferredWidth":-1,"enabled":true},
    {"id":"resources","label":"Override","icon":"system","component":"Schedule.qml","enabled":true},
    {"id":"disabled.schedule","label":"Disabled","icon":"system","component":"Schedule.qml","enabled":false}
  ])";
  ASSERT_EQ(manifest.write(registrations), registrations.size());
  manifest.close();

  ShellRuntime runtime;
  const int overview = runtime.sidebarTabIndex(QStringLiteral("overview"));
  const int schedule = runtime.sidebarTabIndex(QStringLiteral("outage-watch.schedule"));
  ASSERT_GT(schedule, overview);
  EXPECT_EQ(runtime.sidebarTabIndexOrOverview(QStringLiteral("outage-watch.schedule")), schedule);
  EXPECT_EQ(runtime.sidebarTabIndexOrOverview(QString()), overview);
  EXPECT_EQ(runtime.sidebarTabIndexOrOverview(QStringLiteral("unknown.schedule")), overview);
  EXPECT_EQ(runtime.sidebarTabIndexOrOverview(QStringLiteral("disabled.schedule")), overview);
  EXPECT_EQ(runtime.sidebarTabIndexOrOverview(QStringLiteral("media")), overview);

  EXPECT_EQ(runtime.sidebarTabIndexOrOverview("resources"), 5);
  EXPECT_EQ(runtime.resourcesTab().value("iconName").toString(), QStringLiteral("pulse"));
  EXPECT_FALSE(runtime.resourcesTab().value("extension").toBool());
  EXPECT_FALSE(runtime.resourcesTab().value("pinned").toBool());
  runtime.setResourcesPinned(true);

  const auto initial = runtime.sidebarExtensions();
  ASSERT_EQ(initial.size(), 2);
  EXPECT_EQ(initial.front().toMap().value("id").toString(), QStringLiteral("outage-watch.schedule"));
  EXPECT_TRUE(initial.front().toMap().value("pinned").toBool());

  runtime.moveSidebarExtension(QStringLiteral("second.page"), -1);
  runtime.setSidebarExtensionPinned(QStringLiteral("second.page"), false);

  const ShellRuntime reopened;
  EXPECT_TRUE(reopened.resourcesTab().value("pinned").toBool());
  const auto updated = reopened.sidebarExtensions();
  ASSERT_EQ(updated.size(), 2);
  EXPECT_EQ(updated.front().toMap().value("id").toString(), QStringLiteral("second.page"));
  EXPECT_FALSE(updated.front().toMap().value("pinned").toBool());
  EXPECT_EQ(reopened.sidebarTabIndex(QStringLiteral("outage-watch.schedule")), schedule);
}

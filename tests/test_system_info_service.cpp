#include "ConfigService.h"
#include "SystemInfo.h"
#include "SystemInfoService.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVirtualObject>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QRegularExpression>
#include <QSemaphore>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QUrl>

#include <chrono>
#include <cstdint>
#include <gtest/gtest.h>
#include <pwd.h>
#include <unistd.h>

namespace {

constexpr auto kAccountsService = "org.freedesktop.Accounts";
constexpr auto kAccountsPath = "/org/freedesktop/Accounts";
constexpr auto kUserPath = "/org/freedesktop/Accounts/User1";

void expectLocalUserName(const SystemInfoService& service) {
  const passwd* account = getpwuid(getuid());
  ASSERT_NE(account, nullptr);
  EXPECT_EQ(service.userName(), QString::fromLocal8Bit(account->pw_name));
}

// Swallows every incoming message without ever sending a reply — simulates a service that is
// registered (name owned) but never responds, exercising the client-side asynchronous timeout.
class SilentVirtualObject : public QDBusVirtualObject {
 public:
  [[nodiscard]] QString introspect(const QString& /*path*/) const override { return {}; }
  bool handleMessage(const QDBusMessage& /*message*/, const QDBusConnection& /*connection*/) override { return true; }
};

class FakeAccountsUser : public QObject {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Accounts.User")
  Q_PROPERTY(QString IconFile READ iconFile CONSTANT)
  Q_PROPERTY(QString UserName MEMBER user_name)
  Q_PROPERTY(QString RealName MEMBER real_name)

 public:
  [[nodiscard]] static QString iconFile() { return QStringLiteral("/fake/icon.png"); }
  [[nodiscard]] static QString userName() { return QStringLiteral("fakeuser"); }
  [[nodiscard]] static QString realName() { return QStringLiteral("Fake User"); }
  QString user_name = userName();
  QString real_name = realName();

 Q_SIGNALS:
  void Changed();
};

class FakeAccountsManager : public QObject {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Accounts")

 public:
  int delay_ms{0};

 public Q_SLOTS:
  // NOLINTNEXTLINE(readability-identifier-naming) — must match the real Accounts D-Bus method name.
  [[nodiscard]] QDBusObjectPath FindUserById(qlonglong /*uid*/) const {
    if (delay_ms > 0) {
      QThread::msleep(static_cast<unsigned long>(delay_ms));
    }
    return QDBusObjectPath(QString::fromLatin1(kUserPath));
  }
};

class FakeAccountsServerThread : public QThread {
 public:
  enum class Mode : std::uint8_t { Silent, RespondAfterDelay };

  explicit FakeAccountsServerThread(Mode mode, int delay_ms = 0) : mode_(mode), delay_ms_(delay_ms) {}

  ~FakeAccountsServerThread() override {
    quit();
    wait();
  }

  void setNames(const QString& name, const QString& username, unsigned long pause_ms = 0) {
    QMetaObject::invokeMethod(user_, [user = user_, name, username, pause_ms] {
      user->real_name = name;
      user->user_name = username;
      emit user->Changed();
      if (pause_ms > 0) {
        QThread::msleep(pause_ms);
      }
    });
  }

  bool waitUntilReady() { return ready_.tryAcquire(1, 2000); }

  void run() override {
    // Pointer identity used only to make each test's private bus connection name unique.
    const auto unique_suffix = reinterpret_cast<quintptr>(this);  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    QDBusConnection conn = QDBusConnection::connectToBus(QDBusConnection::SessionBus,
                                                         QStringLiteral("holonightFakeAccounts%1").arg(unique_suffix));
    if (!conn.registerService(QString::fromLatin1(kAccountsService))) {
      return;
    }

    SilentVirtualObject silent_manager;
    FakeAccountsManager responsive_manager;
    responsive_manager.delay_ms = delay_ms_;
    FakeAccountsUser user;
    user_ = &user;

    const bool registered =
        mode_ == Mode::Silent
            ? conn.registerVirtualObject(QString::fromLatin1(kAccountsPath), &silent_manager, QDBusConnection::SubPath)
            : conn.registerObject(QString::fromLatin1(kAccountsPath), &responsive_manager,
                                  QDBusConnection::ExportAllSlots) &&
                  conn.registerObject(QString::fromLatin1(kUserPath), &user,
                                      QDBusConnection::ExportAllProperties | QDBusConnection::ExportAllSignals);
    if (registered) {
      ready_.release();
      exec();
    }

    conn.unregisterService(QString::fromLatin1(kAccountsService));
    const QString conn_name = conn.name();
    conn = QDBusConnection(QString());
    QDBusConnection::disconnectFromBus(conn_name);
  }

 private:
  Mode mode_;
  int delay_ms_;
  QSemaphore ready_;
  FakeAccountsUser* user_{nullptr};
};

// Points XDG_CONFIG_HOME at a temp dir and returns the resulting config.toml path — mirrors the
// helper in test_config_service.cpp. Caller must qunsetenv("XDG_CONFIG_HOME") once ConfigService
// construction (and any dependent SystemInfoService construction) is done.
QString setTempXdgConfig(const QTemporaryDir& tmp) {
  qputenv("XDG_CONFIG_HOME", tmp.path().toUtf8());
  return tmp.path() + QStringLiteral("/holonight/config.toml");
}

void writeTempLogoConfig(const QString& path, const QByteArray& content) {
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile file(path);
  ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Text));
  file.write(content);
}

}  // namespace

TEST(SystemInfoService, NeverRespondingAccountsReturnsPromptlyWithFallbackValues) {
  FakeAccountsServerThread server(FakeAccountsServerThread::Mode::Silent);
  server.start();
  ASSERT_TRUE(server.waitUntilReady());

  SystemInfoService::setDbusConnection(QDBusConnection::sessionBus());
  const auto start = std::chrono::steady_clock::now();
  SystemInfoService service;
  const auto elapsed = std::chrono::steady_clock::now() - start;
  SystemInfoService::resetDbusConnection();

  server.quit();
  server.wait(2000);

  EXPECT_LT(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count(), 500);
  EXPECT_TRUE(service.avatarPath().isEmpty());
  expectLocalUserName(service);
  EXPECT_TRUE(service.realName().isEmpty());
}

TEST(SystemInfoService, SlowRespondingAccountsBoundedByTimeoutFallsBackWithinThreeSeconds) {
  FakeAccountsServerThread server(FakeAccountsServerThread::Mode::RespondAfterDelay, 2000);
  server.start();
  ASSERT_TRUE(server.waitUntilReady());

  SystemInfoService::setDbusConnection(QDBusConnection::sessionBus());
  const auto start = std::chrono::steady_clock::now();
  SystemInfoService service;
  const auto elapsed = std::chrono::steady_clock::now() - start;
  SystemInfoService::resetDbusConnection();

  // Keep processing events beyond the server's late reply. The expired lookup
  // must never replace the local profile.
  EXPECT_FALSE(QTest::qWaitFor([&] { return !service.realName().isEmpty(); }, 2400));
  EXPECT_LT(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count(), 500);
  EXPECT_TRUE(service.avatarPath().isEmpty());
  expectLocalUserName(service);
  EXPECT_TRUE(service.realName().isEmpty());
}

TEST(SystemInfoService, DisconnectedAccountsBusUsesLocalUserName) {
  const QDBusConnection disconnected_bus(QStringLiteral("holonightDisconnectedAccounts"));
  ASSERT_FALSE(disconnected_bus.isConnected());
  SystemInfoService::setDbusConnection(disconnected_bus);
  SystemInfoService service;
  SystemInfoService::resetDbusConnection();

  expectLocalUserName(service);
  EXPECT_TRUE(service.realName().isEmpty());
  EXPECT_TRUE(service.avatarPath().isEmpty());
}

TEST(SystemInfoService, AccountsServiceProfileTakesPrecedenceOverLocalUserName) {
  FakeAccountsServerThread server(FakeAccountsServerThread::Mode::RespondAfterDelay);
  server.start();
  ASSERT_TRUE(server.waitUntilReady());

  SystemInfoService::setDbusConnection(QDBusConnection::sessionBus());
  SystemInfoService service;
  SystemInfoService::resetDbusConnection();

  expectLocalUserName(service);
  ASSERT_TRUE(QTest::qWaitFor([&] { return service.realName() == FakeAccountsUser::realName(); }));
  EXPECT_EQ(service.userName(), FakeAccountsUser::userName());
  EXPECT_EQ(service.realName(), FakeAccountsUser::realName());
  EXPECT_EQ(service.avatarPath(), FakeAccountsUser::iconFile());
}

TEST(SystemInfoService, RefreshesChangedProfilesAndRecoversAfterDaemonLoss) {
  FakeAccountsServerThread server(FakeAccountsServerThread::Mode::RespondAfterDelay);
  server.start();
  ASSERT_TRUE(server.waitUntilReady());

  SystemInfoService::setDbusConnection(QDBusConnection::sessionBus());
  SystemInfoService service;
  SystemInfoService::resetDbusConnection();
  ASSERT_TRUE(QTest::qWaitFor([&] { return service.realName() == FakeAccountsUser::realName(); }));

  const QSignalSpy changes(&service, &SystemInfoService::profileChanged);
  const auto original_avatar = service.avatarPath();
  server.setNames({}, QStringLiteral("renamed"));
  ASSERT_TRUE(QTest::qWaitFor([&] { return service.userName() == QStringLiteral("renamed"); }));
  EXPECT_TRUE(service.realName().isEmpty());
  EXPECT_EQ(service.avatarPath(), original_avatar);
  EXPECT_EQ(changes.count(), 1);

  server.setNames(QStringLiteral("Late Profile"), QStringLiteral("late"), 1500);
  EXPECT_FALSE(QTest::qWaitFor([&] { return changes.count() != 1; }, 1800));
  EXPECT_EQ(service.userName(), QStringLiteral("renamed"));
  EXPECT_EQ(service.avatarPath(), original_avatar);

  server.setNames({}, {});
  ASSERT_TRUE(QTest::qWaitFor([&] { return changes.count() == 2; }));
  expectLocalUserName(service);

  server.quit();
  ASSERT_TRUE(server.wait(2000));
  ASSERT_TRUE(QTest::qWaitFor([&] { return service.avatarPath().isEmpty(); }));
  expectLocalUserName(service);

  FakeAccountsServerThread replacement(FakeAccountsServerThread::Mode::RespondAfterDelay);
  replacement.start();
  ASSERT_TRUE(replacement.waitUntilReady());
  ASSERT_TRUE(QTest::qWaitFor([&] { return service.realName() == FakeAccountsUser::realName(); }));
  EXPECT_EQ(service.avatarPath(), original_avatar);
}

// ---------------------------------------------------------------------------
// [logo] config precedence chain (REQ-F-001/002/003/006/007/010/011, REQ-NF-001/002)
// ---------------------------------------------------------------------------

TEST(SystemInfoService, ValidFileOverrideWinsOverGenericAndDistroTable) {
  QTemporaryDir cfg_dir;
  ASSERT_TRUE(cfg_dir.isValid());
  QTemporaryDir logo_dir;
  ASSERT_TRUE(logo_dir.isValid());

  QFile logo_file(logo_dir.filePath(QStringLiteral("custom-logo.svg")));
  ASSERT_TRUE(logo_file.open(QIODevice::WriteOnly));
  logo_file.write("<svg></svg>");
  logo_file.close();

  const QString config_path = setTempXdgConfig(cfg_dir);
  writeTempLogoConfig(config_path,
                      QStringLiteral("[logo]\nfile = \"%1\"\ngeneric = true\n").arg(logo_file.fileName()).toUtf8());

  ConfigService config;
  SystemInfoService service(&config);
  qunsetenv("XDG_CONFIG_HOME");

  EXPECT_EQ(service.logoSource(), QUrl::fromLocalFile(logo_file.fileName()).toString());
  EXPECT_FALSE(service.logoTinted());
}

TEST(SystemInfoService, GenericFlagWinsWhenNoValidFileOverride) {
  QTemporaryDir cfg_dir;
  ASSERT_TRUE(cfg_dir.isValid());
  const QString config_path = setTempXdgConfig(cfg_dir);
  writeTempLogoConfig(config_path, "[logo]\ngeneric = true\n");

  ConfigService config;
  SystemInfoService service(&config);
  qunsetenv("XDG_CONFIG_HOME");

  EXPECT_EQ(service.logoSource(), QStringLiteral("qrc:/HolonightShell/linux-logo/linux.svg"));
  EXPECT_TRUE(service.logoTinted());
}

TEST(SystemInfoService, InvalidFileOverrideFallsThroughToGenericWithoutCrash) {
  QTemporaryDir cfg_dir;
  ASSERT_TRUE(cfg_dir.isValid());
  const QString config_path = setTempXdgConfig(cfg_dir);
  writeTempLogoConfig(config_path, "[logo]\nfile = \"/nonexistent/path/does-not-exist.svg\"\ngeneric = true\n");

  ConfigService config;
  QTest::ignoreMessage(QtWarningMsg,
                       QRegularExpression(QStringLiteral("Logo file override not readable:.*does-not-exist\\.svg")));
  SystemInfoService service(&config);
  qunsetenv("XDG_CONFIG_HOME");

  EXPECT_EQ(service.logoSource(), QStringLiteral("qrc:/HolonightShell/linux-logo/linux.svg"));
  EXPECT_TRUE(service.logoTinted());
}

TEST(SystemInfoService, DistroTableUsedWhenNeitherFileNorGenericConfigured) {
  QTemporaryDir cfg_dir;
  ASSERT_TRUE(cfg_dir.isValid());
  const QString config_path = setTempXdgConfig(cfg_dir);
  writeTempLogoConfig(config_path, "[appearance]\nui_font = \"Inter\"\n");

  ConfigService config;
  SystemInfoService service(&config);
  qunsetenv("XDG_CONFIG_HOME");

  // Derived from the same /etc/os-release SystemInfoService reads internally, so this assertion
  // stays portable across distros/CI images instead of hardcoding one distro's ID.
  QFile os_release_file(QStringLiteral("/etc/os-release"));
  QString expected_dist_id;
  if (os_release_file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    const QHash<QString, QString> os_release = parseOsRelease(QString::fromUtf8(os_release_file.readAll()));
    expected_dist_id = os_release.value(QStringLiteral("ID")).trimmed();
  }
  const QString expected_mapped = mapDistroIdToLogoName(expected_dist_id);

  if (expected_mapped.isEmpty()) {
    // Unmapped distro on this machine: falls through to steps 4-5 (untinted pixmaps/icon-theme).
    EXPECT_FALSE(service.logoTinted());
  } else {
    EXPECT_EQ(service.logoSource(), QStringLiteral("qrc:/HolonightShell/linux-logo/%1.svg").arg(expected_mapped));
    EXPECT_TRUE(service.logoTinted());
  }
}

TEST(SystemInfoService, NullConfigServiceFallsThroughToDistroTableOrPixmapsWithoutCrash) {
  SystemInfoService service;  // default nullptr config_, matches pre-existing call sites
  EXPECT_FALSE(service.logoSource().isEmpty());
}

#include "test_system_info_service.moc"

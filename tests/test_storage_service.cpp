#include "ApplicationLaunchService.h"
#include "NotificationRuleModel.h"
#include "NotificationServer.h"
#include "NotificationService.h"
#include "StorageIconThemes.h"
#include "StorageService.h"

#include <QAbstractItemModelTester>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingReply>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <StorageBackend.h>
#include <atomic>
#include <gtest/gtest.h>
#include <memory>
#include <utility>
using namespace HoloNight::System;
namespace {
class FakeStorage : public StorageBackend {
 public:
  QList<StorageDrive> drives;
  QList<StorageVolume> volumes;
  QList<StorageResult> calls;
  void start() override {}
  void stop() override {}
  void execute(const QString& targetId, StorageOperation operation, const QString& target) override {
    calls.append({
        .requestId = targetId,
        .targetId = target,
        .operation = operation,
        .mountPath = {},
        .errorName = {},
        .errorMessage = {},
    });
  }
  void publish(bool available = true) {
    emit snapshotChanged(drives, volumes, available);
    QCoreApplication::processEvents();
  }
  // Completes the most recently dispatched request as the real UDisks2Backend eventually
  // would, correlating by the controller-assigned stepId recorded in `calls`.
  void completeLast(bool success, const QString& mountPath = {}) {
    const auto request = calls.last();
    emit operationFinished({
        .requestId = request.requestId,
        .targetId = request.targetId,
        .operation = request.operation,
        .mountPath = mountPath,
        .errorName = success ? QString() : QStringLiteral("org.holonight.Storage.Busy"),
        .errorMessage = success ? QString() : QStringLiteral("busy"),
    });
    QCoreApplication::processEvents();
  }
};
StorageDrive device(QString targetId = "drive", bool removable = true, bool media = true) {
  StorageDrive driveRecord;
  driveRecord.id = std::move(targetId);
  driveRecord.model = "USB SSD";
  driveRecord.removable = removable;
  driveRecord.mediaPresent = media;
  driveRecord.canPowerOff = true;
  return driveRecord;
}
StorageVolume volume(const QString& targetId = "volume", QString drive = "drive") {
  StorageVolume record;
  record.id = targetId;
  record.driveId = std::move(drive);
  record.label = targetId;
  record.usage = "filesystem";
  record.canMount = true;
  return record;
}

class StorageNotifications : public testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(state_dir_.isValid());
    previous_state_home_ = qgetenv("XDG_STATE_HOME");
    qputenv("XDG_STATE_HOME", state_dir_.path().toUtf8());
    notifications_ = std::make_unique<NotificationService>(nullptr, nullptr, &rules_);
    server_ = std::make_unique<NotificationServer>(notifications_.get());
    server_->start();
    ASSERT_FALSE(server_->conflictDetected());
    ASSERT_TRUE(QDBusConnection::sessionBus().isConnected());
  }
  void TearDown() override {
    auto bus = QDBusConnection::sessionBus();
    if (server_ && !server_->conflictDetected()) {
      bus.unregisterObject(QStringLiteral("/org/freedesktop/Notifications"));
      bus.unregisterService(QStringLiteral("org.freedesktop.Notifications"));
    }
    server_.reset();
    notifications_.reset();
    if (previous_state_home_.isNull()) {
      qunsetenv("XDG_STATE_HOME");
    } else {
      qputenv("XDG_STATE_HOME", previous_state_home_);
    }
  }
  static void flushNotifications() {
    // A bus round trip fences previously queued storage Notify calls without a timed sleep.
    auto message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
        QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("GetCapabilities"));
    QDBusPendingReply<QStringList> reply = QDBusConnection::sessionBus().asyncCall(message);
    ASSERT_TRUE(QTest::qWaitFor([&] { return reply.isFinished(); }));
    ASSERT_FALSE(reply.isError());
  }
  void expectLast(int count, const QString& summary, const QString& body, const QString& icon) const {
    flushNotifications();
    ASSERT_EQ(notifications_->rowCount(), count);
    const auto notification = notifications_->index(count - 1);
    EXPECT_EQ(notification.data(NotificationService::SummaryRole).toString(), summary);
    EXPECT_EQ(notification.data(NotificationService::BodyRole).toString(), body);
    EXPECT_EQ(notification.data(NotificationService::AppIconRole).toString(), icon);
  }
  // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes): TEST_F state.
  QTemporaryDir state_dir_;
  // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes): TEST_F state.
  QByteArray previous_state_home_;
  // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes): TEST_F state.
  NotificationRuleModel rules_;
  // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes): TEST_F state.
  std::unique_ptr<NotificationService> notifications_;
  // NOLINTNEXTLINE(cppcoreguidelines-non-private-member-variables-in-classes): TEST_F state.
  std::unique_ptr<NotificationServer> server_;
};
}  // namespace
TEST(ShellStorage, FiltersInfrastructureWithoutHidingHintSystemData) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::Fatal);
  backend.drives = {device()};
  auto data = volume();
  data.hintSystem = true;
  data.mountPoints = {"/mnt/backup"};
  auto root = volume("root");
  root.mountPoints = {"/"};
  auto home = volume("home");
  home.mountPoints = {"/home"};
  auto efi = volume("efi");
  efi.partitionType = "c12a7328-f81f-11d2-ba4b-00a0c93ec93b";
  auto swap = volume("swap");
  swap.usage = "other";
  swap.filesystemType = "swap";
  auto ignored = volume("ignored");
  ignored.hintIgnore = true;
  auto loop = volume("loop");
  loop.loop = true;
  auto container = volume("container");
  container.partitionContainer = true;
  backend.volumes = {data, root, home, efi, swap, ignored, loop, container};
  backend.publish();
  ASSERT_EQ(model.count(), 1);
  EXPECT_EQ(model.data(model.index(0), static_cast<int>(StorageService::Role::TargetId)).toString(), "volume");
}
TEST(ShellStorage, PreservesMultipleVolumesAndDoesNotDuplicateUnlockedBacking) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  auto locked = volume("locked");
  locked.usage = "crypto";
  locked.locked = true;
  locked.canMount = false;
  backend.volumes = {volume(), locked};
  backend.publish();
  EXPECT_EQ(model.count(), 2);
  locked.locked = false;
  auto clear = volume("clear");
  clear.cryptoBackingId = locked.id;
  backend.volumes = {volume(), locked, clear};
  backend.publish();
  EXPECT_EQ(model.count(), 2);
}
TEST(ShellStorage, PowerOffActsImmediatelyAndScopeIncludesHiddenSiblingVolumes) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  auto first = device("first");
  first.siblingId = "physical";
  auto second = device("second");
  second.siblingId = "physical";
  auto visible = volume("visible", "first");
  auto hidden = volume("hidden", "second");
  hidden.hintIgnore = true;
  backend.drives = {first, second};
  backend.volumes = {visible, hidden};
  backend.publish();
  EXPECT_TRUE(controller.removalScope("first", true).contains("hidden"));
  model.powerOff("first");
  ASSERT_TRUE(QTest::qWaitFor([&] { return !backend.calls.isEmpty(); }));
  EXPECT_EQ(backend.calls.last().targetId, "first");
  EXPECT_EQ(backend.calls.last().operation, StorageOperation::PowerOff);
}

TEST(ShellStorage, FiltersFixedDisksAndEmptyReadersAccordingToConsumerPolicy) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device("empty", true, false), device("fixed", false), device("external")};
  auto mounted = volume("mounted", "fixed");
  mounted.mountPoints = {"/mnt/backup"};
  backend.volumes = {mounted, volume("unmounted", "fixed"), volume("usb", "external")};
  backend.publish();
  EXPECT_EQ(model.count(), 1);
}

TEST(ShellStorage, DeviceCountAndHasMountedTrackDistinctDrivesAndMountState) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  auto stick = device("stick");
  auto reader = device("reader");
  backend.drives = {stick, reader};
  auto first = volume("first", "stick");
  auto second = volume("second", "stick");
  backend.volumes = {first, second, volume("third", "reader")};
  backend.publish();
  EXPECT_EQ(model.deviceCount(), 2);
  EXPECT_FALSE(model.hasMounted());
  first.mountPoints = {"/run/media/first"};
  backend.volumes = {first, second, volume("third", "reader")};
  backend.publish();
  EXPECT_EQ(model.deviceCount(), 2);
  EXPECT_TRUE(model.hasMounted());
}

TEST(ShellStorage, OperationTextTracksInFlightMountAndClearsOnCompletion) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  backend.volumes = {volume()};
  backend.publish();
  model.mount("volume");
  EXPECT_EQ(model.data(model.index(0), static_cast<int>(StorageService::Role::OperationText)).toString(), "Mounting…");
  // begin() defers to backend_->execute() via QTimer::singleShot(0, ...); let it fire before
  // the fake backend can report the request as completed.
  ASSERT_TRUE(QTest::qWaitFor([&] { return !backend.calls.isEmpty(); }));
  backend.completeLast(true, "/run/media/volume");
  EXPECT_TRUE(model.data(model.index(0), static_cast<int>(StorageService::Role::OperationText)).toString().isEmpty());
}

TEST(ShellStorage, FailedOperationStoresErrorAndRetryReplaysSameOperation) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  auto data = volume();
  data.canUnmount = true;
  data.mountPoints = {"/run/media/volume"};
  backend.volumes = {data};
  backend.publish();
  model.unmount("volume");
  ASSERT_TRUE(QTest::qWaitFor([&] { return !backend.calls.isEmpty(); }));
  ASSERT_EQ(backend.calls.size(), 1);
  backend.completeLast(false);
  const auto errorText = model.data(model.index(0), static_cast<int>(StorageService::Role::ErrorText)).toString();
  EXPECT_FALSE(errorText.isEmpty());
  model.retry("volume");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  EXPECT_EQ(backend.calls.last().operation, StorageOperation::Unmount);
  EXPECT_TRUE(model.data(model.index(0), static_cast<int>(StorageService::Role::ErrorText)).toString().isEmpty());
}

TEST(ShellStorage, DriveIconNameClassifiesByDeviceType) {
  StorageIconThemes themes;
  themes.select("Standard", {"media-optical-symbolic", "drive-harddisk-solidstate-symbolic", "drive-harddisk-symbolic",
                             "media-flash-symbolic", "drive-removable-media-symbolic", "device-notifier-symbolic",
                             "drive-removable-media-usb-pendrive-symbolic"});
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  auto optical = device("optical");
  optical.optical = true;
  auto usbSsd = device("usb-ssd");
  usbSsd.connectionBus = "usb";
  usbSsd.rotationRate = 0;
  usbSsd.model = "Samsung T7 SSD";
  auto usbHdd = device("usb-hdd");
  usbHdd.connectionBus = "usb";
  usbHdd.rotationRate = 5400;
  auto flashReader = device("flash-reader");
  flashReader.connectionBus = "usb";
  flashReader.mediaCompatibility = {"flash_sd", "flash_sdhc"};
  auto unknown = device("unknown");
  auto thumb = device("thumb");
  thumb.media = "thumb";
  backend.drives = {optical, usbSsd, usbHdd, flashReader, unknown, thumb};
  backend.publish();
  EXPECT_EQ(model.driveIconName("thumb"), "drive-removable-media-usb-pendrive-symbolic");
  EXPECT_EQ(model.driveIconName("optical"), "media-optical-symbolic");
  EXPECT_EQ(model.driveIconName("usb-ssd"), "drive-harddisk-solidstate-symbolic");
  EXPECT_EQ(model.driveIconName("usb-hdd"), "drive-harddisk-symbolic");
  EXPECT_EQ(model.driveIconName("flash-reader"), "media-flash-symbolic");
  EXPECT_EQ(model.driveIconName("unknown"), "drive-removable-media-symbolic");
  themes.select("Disk", {"drive", "drive-harddisk", "drive-removable", "device-notifier"});
  EXPECT_EQ(model.driveIconName("thumb"), "drive-removable");
  EXPECT_EQ(model.driveIconName("usb-ssd"), "drive-harddisk");
  EXPECT_TRUE(model.driveIconName("optical").isEmpty());
  themes.select("Notifier", {"device-notifier-symbolic"});
  EXPECT_EQ(model.statusIconName(), "device-notifier-symbolic");
  EXPECT_TRUE(model.driveIconName("unknown").isEmpty());
  EXPECT_TRUE(model.driveIconName("missing").isEmpty());
  themes.select("Ordinary", {"drive-removable-media"});
  EXPECT_EQ(model.driveIconName("missing"), "drive-removable-media");
  EXPECT_EQ(model.driveIconName("usb-hdd"), "drive-removable-media");
  themes.select("Minimal", {"drive-removable-media-symbolic"});
  EXPECT_EQ(model.driveIconName("usb-ssd"), "drive-removable-media-symbolic");
  EXPECT_EQ(model.driveIconName("missing"), "drive-removable-media-symbolic");
  themes.select("Empty", {});
  EXPECT_TRUE(model.driveIconName("unknown").isEmpty());
  EXPECT_TRUE(model.driveIconName("thumb").isEmpty());
  EXPECT_EQ(model.statusIconName(), "drive-removable-media");
}

TEST(ShellStorage, OpticalTokenWithoutFilesystemHonorsSuppression) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService service(&controller);
  auto drive = device();
  drive.media = "optical_cd";
  backend.drives = {drive};
  backend.publish();
  EXPECT_EQ(service.count(), 1);
  auto ignored = volume();
  ignored.hintIgnore = true;
  backend.volumes = {ignored};
  backend.publish();
  EXPECT_EQ(service.count(), 0);
  backend.volumes.clear();
  drive.mediaPresent = false;
  backend.drives = {drive};
  backend.publish();
  EXPECT_EQ(service.count(), 0);
}

TEST(ShellStorage, HotplugAfterStartupDoesNotCrashAndUpdatesDeviceCount) {
  // The first publish() is the startup snapshot (must not attempt to notify); a drive that
  // appears on a later publish() is a genuine hotplug and exercises the newly-connected path.
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device("first")};
  backend.volumes = {volume("a", "first")};
  backend.publish();
  EXPECT_EQ(model.deviceCount(), 1);
  backend.drives = {device("first"), device("second")};
  backend.volumes = {volume("a", "first"), volume("b", "second")};
  backend.publish();
  EXPECT_EQ(model.deviceCount(), 2);
}

TEST(ShellStorage, DriveCapacityCountsPhysicalDiskOnce) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  auto disk = volume("disk");
  disk.partitionContainer = true;
  disk.capacity = 1000000000000ULL;
  auto first = volume("first");
  first.capacity = 500000000000ULL;
  auto second = volume("second");
  second.capacity = 500000000000ULL;
  backend.volumes = {disk, first, second};
  backend.publish();
  EXPECT_EQ(model.driveCapacityText("drive"), "1 TB total");
}

TEST(ShellStorage, DriveCapacityDoesNotCountUnlockedBackingTwice) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  auto backing = volume("backing");
  backing.usage = "crypto";
  backing.capacity = 1000000000000ULL;
  auto clear = volume("clear");
  clear.cryptoBackingId = backing.id;
  clear.capacity = 999000000000ULL;
  backend.volumes = {backing, clear};
  backend.publish();
  EXPECT_EQ(model.driveCapacityText("drive"), "1 TB total");
}

TEST_F(StorageNotifications, InitialDiscoveryIsSilentAndHotplugNotifiesOnce) {
  StorageIconThemes themes;
  themes.select("Stick", {"drive-removable-symbolic"});
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device("first")};
  backend.volumes = {volume("a", "first")};
  backend.publish();
  flushNotifications();
  EXPECT_EQ(notifications_->rowCount(), 0);
  backend.drives.append(device("second"));
  backend.drives.last().media = "thumb";
  backend.drives.last().model = "JetFlash Transcend 64GB <Backup> & Photos";
  backend.volumes.append(volume("b", "second"));
  backend.volumes.append(volume("c", "second"));
  backend.publish();
  backend.publish();
  expectLast(1, "Drive connected", "JetFlash Transcend 64GB &lt;Backup&gt; &amp; Photos", "drive-removable-symbolic");

  backend.drives.last().model = "Updated name";
  backend.publish();
  backend.volumes = {volume("a", "first")};
  backend.publish();
  flushNotifications();
  EXPECT_EQ(notifications_->rowCount(), 1);
  backend.drives.removeLast();
  backend.publish();
  backend.publish();
  expectLast(2, "Drive disconnected", "Updated name", "drive-removable-symbolic");
}

TEST_F(StorageNotifications, VolumeChangesAreSilentAndMediaCanBeReinserted) {
  StorageIconThemes themes;
  themes.select("Generic", {"drive-removable-media"});
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  backend.volumes = {volume()};
  backend.publish();
  backend.volumes.clear();
  backend.publish();
  backend.volumes = {volume("replacement")};
  backend.publish();
  backend.drives.first().mediaPresent = false;
  backend.publish();
  expectLast(1, "Drive disconnected", "USB SSD", "drive-removable-media");
  backend.drives.first().mediaPresent = true;
  backend.publish();
  expectLast(2, "Drive connected", "USB SSD", "drive-removable-media");
}

TEST_F(StorageNotifications, ServiceLossAndRediscoveryAreSilent) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  backend.volumes = {volume()};
  backend.publish();
  backend.publish(false);
  backend.drives = {device("new")};
  backend.volumes = {volume("other", "new")};
  backend.publish();
  flushNotifications();
  EXPECT_EQ(notifications_->rowCount(), 0);
}

TEST_F(StorageNotifications, HotplugBypassesDndAndAppRulesWithoutEnteringHistory) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.publish();
  rules_.ensureApp(QStringLiteral("holonight-shell"));
  rules_.setEnabled(0, false);
  notifications_->setDndEnabled(true);
  backend.drives = {device()};
  backend.volumes = {volume()};
  backend.publish();
  flushNotifications();
  ASSERT_EQ(notifications_->rowCount(), 1);
  const auto identifier = notifications_->index(0).data(NotificationService::NotifIdRole).toUInt();
  notifications_->requestClose(identifier);
  EXPECT_TRUE(notifications_->recentHistoryGrouped(10).isEmpty());
  EXPECT_EQ(notifications_->unreadCount(), 0);
}

TEST_F(StorageNotifications, TransientExpirationSkipsHistoryWhileNormalExpirationIsArchived) {
  NotificationData transient;
  transient.app_name = QStringLiteral("holonight-shell");
  transient.monitor_name = QStringLiteral("DP-1");
  transient.summary = QStringLiteral("transient");
  transient.hints.insert(QStringLiteral("transient"), true);
  transient.expire_timeout_ms = 30;
  notifications_->addOrReplace(transient);
  auto normal = transient;
  normal.summary = QStringLiteral("normal");
  normal.hints.clear();
  notifications_->addOrReplace(normal);
  ASSERT_TRUE(QTest::qWaitFor([&] { return notifications_->rowCount() == 0; }));
  const auto history = notifications_->recentHistoryGrouped(10);
  ASSERT_EQ(history.size(), 1);
  EXPECT_EQ(history.first().toMap().value(QStringLiteral("totalCount")).toInt(), 1);
  EXPECT_EQ(history.first().toMap().value(QStringLiteral("latestSummary")).toString(), QStringLiteral("normal"));
}

TEST_F(StorageNotifications, MountAndUnmountRemainSilent) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  backend.volumes = {volume()};
  backend.publish();
  model.mount("volume");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  backend.volumes.first().mountPoints = {QStringLiteral("/run/media/volume")};
  backend.volumes.first().canMount = false;
  backend.volumes.first().canUnmount = true;
  backend.publish();
  backend.completeLast(true, QStringLiteral("/run/media/volume"));
  flushNotifications();
  EXPECT_EQ(notifications_->rowCount(), 0);
  model.unmount("volume");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  backend.volumes.first().mountPoints.clear();
  backend.publish();
  backend.completeLast(true);
  flushNotifications();
  EXPECT_EQ(notifications_->rowCount(), 0);
}

TEST_F(StorageNotifications, PowerOffRetainsNameAfterDriveDisappears) {
  StorageIconThemes themes;
  themes.select("Disk", {"drive-harddisk-symbolic"});
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device(), device("sibling")};
  backend.drives.first().rotationRate = 5400;
  for (auto& drive : backend.drives) {
    drive.siblingId = "physical";
  }
  backend.volumes = {volume(), volume("other", "sibling")};
  backend.publish();
  model.powerOff("drive");
  ASSERT_TRUE(QTest::qWaitFor([&] { return !backend.calls.isEmpty(); }));
  backend.drives.removeFirst();
  backend.volumes.removeFirst();
  backend.publish();
  flushNotifications();
  EXPECT_EQ(notifications_->rowCount(), 0);
  backend.completeLast(true);
  backend.drives.clear();
  backend.volumes.clear();
  backend.publish();
  expectLast(1, "Safe to remove", "USB SSD", "drive-harddisk-symbolic");
}

TEST_F(StorageNotifications, SuccessfulEjectSuppressesOnlyTheEjectedMedia) {
  StorageIconThemes themes;
  themes.select("Optical", {"drive-optical"});
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device()};
  auto& drive = backend.drives.first();
  drive.optical = true;
  drive.canEject = true;
  backend.publish();
  model.eject("drive");
  ASSERT_TRUE(QTest::qWaitFor([&] { return !backend.calls.isEmpty(); }));
  backend.completeLast(true);
  drive.mediaPresent = false;
  backend.publish();
  expectLast(1, "Safe to remove", "USB SSD", "drive-optical");
  drive.mediaPresent = true;
  backend.publish();
  expectLast(2, "Drive connected", "USB SSD", "drive-optical");
  model.eject("drive");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  drive.mediaPresent = false;
  backend.publish();
  backend.completeLast(true);
  expectLast(3, "Safe to remove", "USB SSD", "drive-optical");
}

TEST_F(StorageNotifications, FailedPowerOffDoesNotHideUnplugBeforeOrAfterCompletion) {
  StorageIconThemes themes;
  themes.select("Fallback", {"drive-removable-media-symbolic"});
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService model(&controller);
  backend.drives = {device(), device("sibling")};
  for (auto& drive : backend.drives) {
    drive.siblingId = "physical";
  }
  backend.volumes = {volume(), volume("other", "sibling")};
  backend.publish();
  model.powerOff("drive");
  ASSERT_TRUE(QTest::qWaitFor([&] { return !backend.calls.isEmpty(); }));
  backend.drives.removeLast();
  backend.volumes.removeLast();
  backend.publish();
  backend.completeLast(false);
  expectLast(1, "Drive disconnected", "USB SSD", "drive-removable-media-symbolic");
  backend.drives.clear();
  backend.volumes.clear();
  backend.publish();
  expectLast(2, "Drive disconnected", "USB SSD", "drive-removable-media-symbolic");
}

TEST_F(StorageNotifications, OtherBusClientsCannotBypassDndByImpersonatingStorage) {
  notifications_->setDndEnabled(true);
  const auto peer = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("storage-test-peer"));
  ASSERT_TRUE(peer.isConnected());
  auto message = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
  message << QStringLiteral("holonight-shell") << 0U << QString() << QStringLiteral("spoofed") << QString()
          << QStringList{} << QVariantMap{{"transient", true}, {"category", "x-holonight.storage"}} << 5000;
  QDBusPendingReply<uint> reply = peer.asyncCall(message);
  ASSERT_TRUE(QTest::qWaitFor([&] { return reply.isFinished(); }));
  EXPECT_FALSE(reply.isError());
  EXPECT_EQ(reply.value(), 0U);
  EXPECT_EQ(notifications_->rowCount(), 0);
  QDBusConnection::disconnectFromBus(QStringLiteral("storage-test-peer"));
}

TEST(ShellStorage, MetadataClassifierKeepsIconsAndSubtitlesConsistent) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService service(&controller);
  StorageIconThemes themes;
  themes.select("Native", {
                              "removable-devices",
                              "device-notifier-symbolic",
                              "drive-removable-media-symbolic",
                              "drive-removable-symbolic",
                              "drive-removable-media-usb-pendrive-symbolic",
                              "drive-ssd-symbolic",
                              "drive-harddisk-solidstate-symbolic",
                              "drive-harddisk-symbolic",
                              "drive-optical-symbolic",
                              "media-optical-symbolic",
                              "media-flash-symbolic",
                              "media-flash-sd-mmc-symbolic",
                              "media-flash-memory-stick-symbolic",
                              "media-flash-smart-media",
                              "media-floppy-symbolic",
                          });
  struct Case {
    QString media;
    QStringList compatibility;
    std::optional<int> rotation;
    QString icon;
    QString label;
    bool optical = false;
  };
  const QList<Case> cases = {
      {"thumb", {}, -1, "drive-removable-symbolic", "Flash drive"},
      {"", {"thumb", "flash_sd"}, 7200, "drive-removable-symbolic", "Flash drive"},
      {"", {}, 0, "drive-ssd-symbolic", "Solid state"},
      {"", {}, 5400, "drive-harddisk-symbolic", "Hard disk"},
      {"", {}, -1, "drive-harddisk-symbolic", "Hard disk"},
      {
          .media = "",
          .compatibility = {},
          .rotation = -2,
          .icon = "drive-removable-media-symbolic",
          .label = "Removable",
      },
      {
          .media = "",
          .compatibility = {},
          .rotation = {},
          .icon = "drive-removable-media-symbolic",
          .label = "Removable",
      },
      {"flash", {}, 0, "media-flash-symbolic", "Flash media"},
      {"", {"flash"}, 7200, "media-flash-symbolic", "Flash media"},
      {"flash_other", {}, {}, "media-flash-symbolic", "Flash media"},
      {"flash_sd", {"flash_mmc", "flash_sd"}, 7200, "media-flash-sd-mmc-symbolic", "SD card"},
      {"", {"flash_sdhc", "flash_sdxc"}, {}, "media-flash-sd-mmc-symbolic", "SD card"},
      {"flash_sdio", {}, {}, "media-flash-sd-mmc-symbolic", "SD card"},
      {"flash_sd_combo", {}, {}, "media-flash-sd-mmc-symbolic", "SD card"},
      {"", {"flash_mmc"}, {}, "media-flash-sd-mmc-symbolic", "MMC card"},
      {"", {"flash", "flash_sd"}, {}, "media-flash-sd-mmc-symbolic", "SD card"},
      {"", {"flash_mmc", "flash_sd"}, 0, "media-flash-symbolic", "Flash media"},
      {"flash_cf", {}, {}, "media-flash-symbolic", "CompactFlash"},
      {"flash_ms", {}, {}, "media-flash-memory-stick-symbolic", "Memory Stick"},
      {"flash_sm", {}, {}, "media-flash-smart-media", "SmartMedia"},
      {"floppy", {}, -1, "media-floppy-symbolic", "Floppy disk"},
      {"floppy_zip", {}, 0, "media-floppy-symbolic", "Zip disk"},
      {"", {"floppy_jaz"}, {}, "media-floppy-symbolic", "Jaz disk"},
      {"thumb", {"optical_cd"}, 0, "drive-optical-symbolic", "Optical"},
      {"optical", {"thumb"}, 7200, "drive-optical-symbolic", "Optical"},
      {"optical_dvd", {"flash_sd"}, {}, "drive-optical-symbolic", "Optical"},
      {"thumb", {}, {}, "drive-optical-symbolic", "Optical", true},
      {
          .media = "optical_unknown",
          .compatibility = {},
          .rotation = {},
          .icon = "drive-removable-media-symbolic",
          .label = "Removable",
      },
      {
          .media = "thumb_ssd",
          .compatibility = {"nvme", "not_flash_sd"},
          .rotation = {},
          .icon = "drive-removable-media-symbolic",
          .label = "Removable",
      },
  };
  auto drive = device();
  drive.connectionBus = "usb";
  backend.volumes = {volume()};
  QSignalSpy changes(&service, &StorageService::changed);
  for (const auto& item : cases) {
    SCOPED_TRACE(item.label.toStdString());
    drive.media = item.media;
    drive.mediaCompatibility = item.compatibility;
    drive.rotationRate = item.rotation;
    drive.optical = item.optical;
    backend.drives = {drive};
    changes.clear();
    backend.publish();
    EXPECT_EQ(service.driveIconName(drive.id), item.icon);
    EXPECT_EQ(service.driveSubtitle(drive.id), "USB · " + item.label);
    EXPECT_EQ(service.count(), 1);
    EXPECT_FALSE(changes.isEmpty());
  }
  drive.media.clear();
  drive.mediaCompatibility.clear();
  drive.rotationRate = -1;
  drive.connectionBus = "sata";
  drive.removable = false;
  drive.optical = false;
  backend.drives = {drive};
  backend.publish();
  EXPECT_EQ(service.driveIconName(drive.id), "drive-harddisk-symbolic");
  EXPECT_EQ(service.driveSubtitle(drive.id), "SATA · Hard disk");
  drive.rotationRate.reset();
  backend.drives = {drive};
  backend.publish();
  EXPECT_EQ(service.driveSubtitle(drive.id), "SATA");
}

TEST(ShellStorage, FilesStartupFailureRetainsVolumeContext) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService service(&controller);
  backend.drives = {device()};
  auto mounted = volume();
  mounted.mountPoints = {"/run/media/volume with spaces"};
  backend.volumes = {mounted};
  backend.publish();
  std::atomic<int> calls{0};
  ApplicationLaunchService launcher(
      nullptr,
      [&](ApplicationLaunchService::Backend, const LauncherCommand& command, const DesktopEntry*, const QString&) {
        ++calls;
        EXPECT_EQ(command.program, "hn-files");
        EXPECT_EQ(command.arguments, QStringList{"/run/media/volume with spaces"});
        return QString("Files startup rejected");
      },
      [] { return ApplicationLaunchService::Capabilities{}; });
  service.setApplicationLaunchService(&launcher);
  service.openVolume("volume");
  service.openVolume("volume");
  EXPECT_TRUE(service.errorMessage().isEmpty());
  ASSERT_TRUE(QTest::qWaitFor([&] { return service.errorMessage() == "Files startup rejected"; }));
  EXPECT_EQ(calls.load(), 1);
  EXPECT_EQ(service.data(service.index(0), static_cast<int>(StorageService::Role::ErrorText)).toString(),
            "Files startup rejected");
  service.retry("volume");
  ASSERT_TRUE(QTest::qWaitFor([&] { return calls.load() == 2 && !service.errorMessage().isEmpty(); }));
  EXPECT_TRUE(backend.calls.isEmpty());
}

TEST(ShellStorage, OpenVolumeMountsOnceAndRetainsOpenIntentOnRetry) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService service(&controller);
  backend.drives = {device()};
  backend.volumes = {volume()};
  backend.publish();
  std::atomic<int> calls{0};
  ApplicationLaunchService launcher(
      nullptr,
      [&](ApplicationLaunchService::Backend, const LauncherCommand& command, const DesktopEntry*, const QString&) {
        EXPECT_EQ(command.program, "hn-files");
        EXPECT_EQ(command.arguments, QStringList{"/run/media/My drive"});
        ++calls;
        return QString{};
      },
      [] { return ApplicationLaunchService::Capabilities{}; });
  service.setApplicationLaunchService(&launcher);
  service.openVolume("volume");
  service.openVolume("volume");
  service.powerOff("drive");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  EXPECT_EQ(backend.calls.last().operation, StorageOperation::Mount);
  backend.completeLast(false);
  EXPECT_EQ(calls.load(), 0);
  service.retry("volume");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  EXPECT_EQ(backend.calls.last().operation, StorageOperation::Mount);
  backend.completeLast(true, "/run/media/My drive");
  ASSERT_TRUE(QTest::qWaitFor([&] { return calls.load() == 1; }));
}

TEST(ShellStorage, PowerOffWaitsForVisibleAndHiddenUnmountsAndStopsOnFailure) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService service(&controller);
  backend.drives = {device()};
  backend.volumes = {volume("a"), volume("b")};
  backend.volumes.last().hintIgnore = true;
  for (auto& record : backend.volumes) {
    record.mountPoints = {"/run/media/" + record.id};
    record.canUnmount = true;
  }
  backend.publish();
  ASSERT_EQ(service.driveVolumes("drive").size(), 1);
  service.powerOff("drive");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  EXPECT_EQ(backend.calls.last().operation, StorageOperation::Unmount);
  backend.completeLast(false);
  EXPECT_EQ(backend.calls.size(), 1);
  EXPECT_FALSE(service.driveErrorText("drive").isEmpty());
  service.retry("drive");
  QSet<QString> unmounted;
  for (int step = 0; step < 2; ++step) {
    ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2 + step; }));
    const auto request = backend.calls.last();
    EXPECT_EQ(request.operation, StorageOperation::Unmount);
    unmounted.insert(request.targetId);
    for (auto& record : backend.volumes) {
      if (record.id == request.targetId) {
        record.mountPoints.clear();
      }
    }
    backend.publish();
    backend.completeLast(true);
  }
  EXPECT_EQ(unmounted, (QSet<QString>{"a", "b"}));
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 4; }));
  EXPECT_EQ(backend.calls.last().operation, StorageOperation::PowerOff);
}

TEST(ShellStorage, PartitionUnmountLeavesOtherVolumesAndDriveAlone) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService service(&controller);
  backend.drives = {device()};
  backend.volumes = {volume("a"), volume("b")};
  for (auto& record : backend.volumes) {
    record.mountPoints = {"/run/media/" + record.id};
    record.canUnmount = true;
  }
  backend.publish();
  service.unmount("b");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  EXPECT_EQ(backend.calls.last().targetId, "b");
  EXPECT_EQ(backend.calls.last().operation, StorageOperation::Unmount);
  backend.completeLast(true);
  EXPECT_EQ(backend.calls.size(), 1);
}

TEST(ShellStorage, OpticalMediaWithoutFilesystemOnlyAllowsEject) {
  FakeStorage backend;
  StorageController controller(&backend);
  StorageService service(&controller);
  backend.drives = {device()};
  backend.drives.first().optical = true;
  backend.drives.first().canPowerOff = false;
  backend.drives.first().canEject = true;
  backend.publish();
  service.openVolume("drive");
  service.powerOff("drive");
  service.eject("drive");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  EXPECT_EQ(backend.calls.last().operation, StorageOperation::Eject);
}

#include "BluetoothService.h"

#include <QCoreApplication>
#include <QFile>
#include <QIcon>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

#include <gtest/gtest.h>
using namespace HoloNight::System;
namespace {
class BluetoothFake : public BluetoothBackend {
 public:
  QList<BluetoothAdapter> adapters{
      {.id = "off", .address = "AA", .alias = "Off"},
      {.id = "on", .address = "BB", .alias = "On", .powered = true},
  };
  QList<BluetoothDevice> devices{{.id = "keyboard", .adapterId = "on", .alias = "Keyboard"}};
  QList<BluetoothResult> calls;
  void start() override { publish(); }
  void stop() override {}
  void execute(const QString& requestId, BluetoothOperation operation, const QString& target,
               const QVariant& /*value*/) override {
    calls.append(
        {.requestId = requestId, .targetId = target, .operation = operation, .errorName = {}, .errorMessage = {}});
  }
  void respond(const QString& requestId, bool /*accept*/, const QString& /*input*/) override {
    emit agentCanceled(requestId);
  }
  void requestDefaultAgent() override {}
  void publish(bool available = true) { emit snapshotChanged(adapters, devices, available); }
  void complete(bool success = true) {
    auto result = calls.last();
    if (!success) {
      result.errorName = "org.bluez.Error.Failed";
      result.errorMessage = "Test failure";
    }
    emit operationFinished(result);
  }
};
class BluetoothNotifications : public testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(theme.isValid());
    ASSERT_TRUE(QDir(theme.path()).mkpath("Test/24"));
    QFile index(theme.filePath("Test/index.theme"));
    ASSERT_TRUE(index.open(QIODevice::WriteOnly));
    index.write("[Icon Theme]\nName=Test\nDirectories=24\n[24]\nSize=24\n");
    index.close();
    QImage image(24, 24, QImage::Format_ARGB32);
    image.fill(Qt::black);
    for (const auto* name : {"input-keyboard", "audio-headphones", "custom-device"}) {
      ASSERT_TRUE(image.save(theme.filePath(QString("Test/24/%1-symbolic.png").arg(name))));
    }
    QIcon::setThemeSearchPaths({theme.path()});
    QIcon::setThemeName("Test");
    backend.devices.first().icon = "input-keyboard";
  }

  QTemporaryDir theme;
  BluetoothService::NotificationSender sender() {
    return [this](const QString& summary, const QString& body, const QString& icon) {
      icons.append(icon);
      notifications.append({summary, body});
    };
  }

  QStringList icons;
  BluetoothFake backend;
  QList<QPair<QString, QString>> notifications;
};
}  // namespace
TEST(BluetoothPresentation, SelectsPoweredAdapterAndRetainsExplicitChoice) {
  BluetoothFake backend;
  BluetoothService adapter(&backend, nullptr);
  // Synchronous injected snapshots are already present when the adapter is constructed.
  EXPECT_EQ(adapter.selectedId(), "on");
  adapter.selectAdapter("off");
  backend.publish();
  EXPECT_EQ(adapter.selectedId(), "off");
  backend.adapters.removeFirst();
  backend.publish();
  EXPECT_EQ(adapter.selectedId(), "on");
}
TEST(BluetoothPresentation, ExplicitPairingTrustsThenConnects) {
  BluetoothFake backend;
  BluetoothService adapter(&backend, nullptr);
  adapter.action("keyboard", "pair");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  EXPECT_EQ(backend.calls.last().operation, BluetoothOperation::Pair);
  backend.complete();
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  EXPECT_EQ(backend.calls.last().operation, BluetoothOperation::Trust);
  backend.complete();
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 3; }));
  EXPECT_EQ(backend.calls.last().operation, BluetoothOperation::Connect);
}
TEST(BluetoothPresentation, TrustFailurePreservesPairingAndReportsPartialFailure) {
  BluetoothFake backend;
  BluetoothService adapter(&backend, nullptr);
  adapter.action("keyboard", "pair");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  backend.devices.first().paired = true;
  backend.publish();
  backend.complete();
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  backend.complete(false);
  EXPECT_FALSE(adapter.errorMessage().isEmpty());
  EXPECT_TRUE(adapter.devices().first().toMap().value("paired").toBool());
  EXPECT_EQ(backend.calls.size(), 2);
}
TEST(BluetoothPresentation, ScanOwnershipFollowsSelectionAndVisibility) {
  BluetoothFake backend;
  BluetoothService adapter(&backend, nullptr);
  adapter.setActive(true);
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  EXPECT_EQ(backend.calls.last().operation, BluetoothOperation::StartDiscovery);
  backend.complete();
  adapter.scan(false);
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  EXPECT_EQ(backend.calls.last().operation, BluetoothOperation::StopDiscovery);
  backend.complete();
  backend.publish();
  EXPECT_FALSE(adapter.scanning());
  adapter.setActive(false);
  adapter.setActive(true);
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 3; }));
  backend.complete();
  adapter.setActive(false);
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 4; }));
  EXPECT_EQ(backend.calls.last().operation, BluetoothOperation::StopDiscovery);
}
TEST(BluetoothPresentation, IncomingRequestUsesDeviceOutsideSelectedAdapter) {
  BluetoothFake backend;
  backend.devices.first().adapterId = "off";
  backend.devices.first().address = "AA:BB";
  BluetoothService service(&backend, nullptr);
  ASSERT_EQ(service.selectedId(), "on");
  emit backend.agentRequested({.requestId = "one", .deviceId = "keyboard"});
  EXPECT_EQ(service.interaction().value("deviceName").toString(), "Keyboard");
  EXPECT_EQ(service.interaction().value("deviceAddress").toString(), "AA:BB");
  emit backend.agentRequested({.requestId = "two", .deviceId = "unknown"});
  EXPECT_EQ(service.interaction().value("deviceId").toString(), "unknown");
  EXPECT_TRUE(service.interaction().value("deviceName").toString().isEmpty());
}

TEST(BluetoothPresentation, DismissalCancelsPairingAndNeverTrustsIncomingAuthorization) {
  BluetoothFake backend;
  BluetoothService adapter(&backend, nullptr);
  adapter.setActive(true);
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  backend.complete();
  adapter.scan(false);
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  backend.complete();
  backend.calls.clear();
  emit backend.agentRequested({
      .requestId = "incoming",
      .deviceId = "keyboard",
      .interaction = BluetoothInteraction::PairingAuthorization,
      .code = {},
      .serviceUuid = {},
      .entered = 0,
  });
  adapter.respond(true);
  EXPECT_TRUE(backend.calls.isEmpty());
  adapter.action("keyboard", "pair");
  ASSERT_TRUE(QTest::qWaitFor([&] { return !backend.calls.isEmpty(); }));
  adapter.setActive(false);
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 2; }));
  EXPECT_EQ(backend.calls.last().operation, BluetoothOperation::CancelPairing);
  emit backend.operationFinished(backend.calls.first());
  EXPECT_EQ(backend.calls.size(), 2);
}

TEST(BluetoothPresentation, CancelingIncomingKeyboardDisplayCancelsBlueZPairing) {
  BluetoothFake backend;
  BluetoothService adapter(&backend, nullptr);
  emit backend.agentRequested({
      .requestId = "display",
      .deviceId = "keyboard",
      .interaction = BluetoothInteraction::PasskeyDisplay,
      .code = "000042",
      .serviceUuid = {},
      .entered = 0,
  });
  adapter.cancelPairing();
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  EXPECT_EQ(backend.calls.last().operation, BluetoothOperation::CancelPairing);
  EXPECT_TRUE(adapter.interaction().isEmpty());
}

TEST_F(BluetoothNotifications, KeepsDeviceIconsAcrossMissingMetadataAndRemoval) {
  BluetoothService service(&backend, nullptr, sender());
  QCoreApplication::processEvents();
  auto headphones = backend.devices.first();
  headphones.id = "headphones";
  headphones.alias = "Headphones";
  headphones.icon = "audio-headphones-symbolic";
  backend.devices.first().connected = true;
  backend.publish();
  QCoreApplication::processEvents();
  EXPECT_EQ(icons, QStringList{"input-keyboard-symbolic"});

  headphones.connected = true;
  backend.devices.append(headphones);
  backend.publish();
  QCoreApplication::processEvents();
  ASSERT_EQ(icons.size(), 2);
  EXPECT_EQ(icons.last(), "audio-headphones-symbolic");

  backend.devices.first().icon.clear();
  backend.devices.first().battery = 10;
  backend.publish();
  QCoreApplication::processEvents();
  ASSERT_EQ(icons.size(), 3);
  EXPECT_EQ(notifications.last().first, "Bluetooth battery low");
  EXPECT_EQ(icons.last(), "input-keyboard-symbolic");
  backend.devices.removeFirst();
  backend.publish();
  QCoreApplication::processEvents();
  ASSERT_EQ(icons.size(), 4);
  EXPECT_EQ(notifications.last().first, "Bluetooth device disconnected");
  EXPECT_EQ(icons.last(), "input-keyboard-symbolic");
}

TEST_F(BluetoothNotifications, ResolvesAdditionalSymbolicNamesAndFallsBackForMissingArtwork) {
  BluetoothService service(&backend, nullptr, sender());
  QCoreApplication::processEvents();
  for (const auto* icon : {"", "missing-device", "custom-device"}) {
    auto device = backend.devices.first();
    device.id = QString::number(backend.devices.size());
    device.icon = icon;
    device.connected = true;
    backend.devices.append(device);
    backend.publish();
    QCoreApplication::processEvents();
  }
  EXPECT_EQ(icons, (QStringList{"bluetooth-symbolic", "bluetooth-symbolic", "custom-device-symbolic"}));
}

TEST_F(BluetoothNotifications, BaselinesStartupAndRecoveryAndTracksNonSelectedDevices) {
  backend.devices.first().adapterId = "off";
  backend.devices.first().connected = true;
  BluetoothService service(&backend, nullptr, sender());
  ASSERT_EQ(service.selectedId(), "on");
  EXPECT_TRUE(service.devices().isEmpty());
  QCoreApplication::processEvents();
  EXPECT_TRUE(notifications.isEmpty());

  backend.devices.first().connected = false;
  backend.publish();
  QCoreApplication::processEvents();
  ASSERT_EQ(notifications.size(), 1);
  EXPECT_EQ(notifications.last(), qMakePair(QString("Bluetooth device disconnected"), QString("Keyboard")));

  backend.devices.first().connected = true;
  backend.publish();
  backend.publish();
  QCoreApplication::processEvents();
  ASSERT_EQ(notifications.size(), 2);
  EXPECT_EQ(notifications.last(), qMakePair(QString("Bluetooth device connected"), QString("Keyboard")));
  backend.publish();
  QCoreApplication::processEvents();
  EXPECT_EQ(notifications.size(), 2);

  const auto device = backend.devices.takeFirst();
  backend.publish();
  QCoreApplication::processEvents();
  ASSERT_EQ(notifications.size(), 3);
  EXPECT_EQ(notifications.last(), qMakePair(QString("Bluetooth device disconnected"), QString("Keyboard")));

  backend.devices.append(device);
  backend.publish();
  QCoreApplication::processEvents();
  ASSERT_EQ(notifications.size(), 4);
  backend.devices.clear();
  backend.publish(false);
  QCoreApplication::processEvents();
  EXPECT_EQ(notifications.size(), 4);
  backend.devices.append(device);
  backend.devices.first().id = "recovered-device";
  backend.publish();
  QCoreApplication::processEvents();
  EXPECT_EQ(notifications.size(), 4);
}

TEST_F(BluetoothNotifications, AlertsAtTwentyOrZeroAndRearmsAboveTwentyFive) {
  auto device = backend.devices.first();
  device.connected = true;
  device.battery = 20;
  backend.devices.first() = device;
  BluetoothService service(&backend, nullptr, sender());
  QCoreApplication::processEvents();
  ASSERT_EQ(notifications.size(), 1);
  EXPECT_EQ(notifications.last(),
            qMakePair(QString("Bluetooth battery low"), QString("Keyboard reports 20% battery.")));

  const auto publish = [&] {
    backend.devices.first() = device;
    backend.publish();
    QCoreApplication::processEvents();
  };
  device.battery = 25;
  publish();
  device.battery.reset();
  device.connected = false;
  publish();
  device.battery = 0;
  device.connected = true;
  publish();
  ASSERT_EQ(notifications.size(), 3);
  EXPECT_EQ(notifications.last().first, "Bluetooth device connected");

  device.battery = 26;
  publish();
  device.battery = 21;
  publish();
  EXPECT_EQ(notifications.size(), 3);
  device.battery = 0;
  publish();
  ASSERT_EQ(notifications.size(), 4);
  EXPECT_EQ(notifications.last(), qMakePair(QString("Bluetooth battery low"), QString("Keyboard reports 0% battery.")));
}

TEST_F(BluetoothNotifications, ReportsOnlyRequestedActionFailuresAndKeepsInlineGuidance) {
  BluetoothService service(&backend, nullptr, sender());
  for (const auto* action : {"connect", "disconnect", "pair", "trust"}) {
    const auto expectedCalls = backend.calls.size() + 1;
    service.action("keyboard", action);
    ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == expectedCalls; }));
    backend.complete(false);
    EXPECT_TRUE(service.errorMessage().contains("Try the operation again."));
  }
  ASSERT_EQ(notifications.size(), 3);
  EXPECT_EQ(icons, QStringList(3, "input-keyboard-symbolic"));
  for (const auto& notification : notifications) {
    EXPECT_EQ(notification.first, "Bluetooth action failed");
    EXPECT_TRUE(notification.second.startsWith("Keyboard"));
    EXPECT_TRUE(notification.second.contains("Test failure"));
  }
}

TEST_F(BluetoothNotifications, ReportsPartialPairingFailures) {
  BluetoothService service(&backend, nullptr, sender());
  for (const auto failingStep : {BluetoothOperation::Trust, BluetoothOperation::Connect}) {
    auto expectedCalls = backend.calls.size() + 1;
    service.action("keyboard", "pair");
    ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == expectedCalls; }));
    for (const auto step : {BluetoothOperation::Trust, BluetoothOperation::Connect}) {
      ++expectedCalls;
      backend.complete();
      ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == expectedCalls; }));
      ASSERT_EQ(backend.calls.last().operation, step);
      if (step == failingStep) {
        backend.complete(false);
        break;
      }
    }
    ASSERT_FALSE(notifications.isEmpty());
    EXPECT_TRUE(notifications.last().second.contains(service.errorMessage()));
  }
  ASSERT_EQ(notifications.size(), 2);
  EXPECT_EQ(icons, QStringList(2, "input-keyboard-symbolic"));
  EXPECT_TRUE(notifications.first().second.contains("Device paired, but trusting failed."));
  EXPECT_TRUE(notifications.last().second.contains("Device paired and trusted, but connecting failed."));
}

TEST_F(BluetoothNotifications, ExplicitCancellationStaysQuietEvenIfPairReportsFailure) {
  BluetoothService service(&backend, nullptr, sender());
  service.action("keyboard", "pair");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  service.cancelPairing();
  auto result = backend.calls.first();
  result.errorName = "org.bluez.Error.AuthenticationRejected";
  emit backend.operationFinished(result);
  EXPECT_TRUE(notifications.isEmpty());
}

TEST_F(BluetoothNotifications, BlueZCancellationStaysQuiet) {
  BluetoothService service(&backend, nullptr, sender());
  service.action("keyboard", "pair");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  auto result = backend.calls.first();
  result.errorName = "org.bluez.Error.AuthenticationCanceled";
  emit backend.operationFinished(result);
  EXPECT_TRUE(notifications.isEmpty());
}

TEST_F(BluetoothNotifications, SuccessfulActionNotifiesOnlyOnConnectionChange) {
  BluetoothService service(&backend, nullptr, sender());
  service.action("keyboard", "connect");
  ASSERT_TRUE(QTest::qWaitFor([&] { return backend.calls.size() == 1; }));
  backend.complete();
  EXPECT_TRUE(notifications.isEmpty());
  backend.devices.first().connected = true;
  backend.publish();
  QCoreApplication::processEvents();
  ASSERT_EQ(notifications.size(), 1);
  EXPECT_EQ(notifications.last().first, "Bluetooth device connected");
}

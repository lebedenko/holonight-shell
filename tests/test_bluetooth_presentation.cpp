#include "BluetoothService.h"

#include <QSignalSpy>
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
  void publish() { emit snapshotChanged(adapters, devices, true); }
  void complete(bool success = true) {
    auto result = calls.last();
    if (!success) {
      result.errorName = "org.bluez.Error.Failed";
      result.errorMessage = "Test failure";
    }
    emit operationFinished(result);
  }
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

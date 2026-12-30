#include "SessionOverlaySurface.h"
#include "SidebarManager.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QPointer>
#include <QQmlEngine>
#include <QScreen>
#include <QSignalSpy>

#include <gtest/gtest.h>

using Holonight::Wayland::LayerSurfaceHost;
using Holonight::Wayland::LayerSurfaceSpec;

class SidebarManagerHarness final : public SidebarManager {
 public:
  SidebarManagerHarness()
      : SidebarManager([this] {
          auto host = std::make_unique<LayerSurfaceHost>();
          hosts.append(host.get());
          return host;
        }) {}

  QList<LayerSurfaceHost*> hosts;
  QList<LayerSurfaceSpec> specs;
  QString launched;
  QString executable = QStringLiteral("/test/holonight-screenshot");
  bool available = true;
  bool open_succeeds = true;
  QScreen* screen = QGuiApplication::primaryScreen();

  void providerChanged() { handleProviderAvailabilityChanged(); }
  void outputRemoved(const QString& name) { handleOutputRemoved(name); }

 protected:
  QString screenshotExecutable() const override { return executable; }
  void launchScreenshot(const QString& path) override { launched = path; }
  bool openHost(LayerSurfaceHost& /*host*/, const LayerSurfaceSpec& spec) override {
    specs.append(spec);
    return open_succeeds;
  }
  [[nodiscard]] bool providerAvailable() const override { return available; }
  [[nodiscard]] QScreen* screenForName(const QString& name) const override {
    return !name.isEmpty() && screen != nullptr ? screen : nullptr;
  }
};

static void deliverQueuedSignals() { QCoreApplication::sendPostedEvents(nullptr, QEvent::MetaCall); }

TEST(SidebarManagerMonitorValidation, RejectsUnknownAndEmptyMonitorNames) {
  EXPECT_FALSE(SidebarManager::isKnownMonitor(QStringLiteral("definitely-not-a-real-monitor-xyz123")));
  EXPECT_FALSE(SidebarManager::isKnownMonitor(QString{}));
}

TEST(SidebarManagerLifecycle, OpensWithSelectedTabAndEmitsOnce) {
  SidebarManagerHarness manager;
  QSignalSpy opened(&manager, &SidebarManager::sidebarOpened);
  manager.onCurrentTabChanged(QStringLiteral("DP-3"), 4);
  manager.toggle(QStringLiteral("DP-3"));

  ASSERT_TRUE(manager.isOpen(QStringLiteral("DP-3")));
  ASSERT_EQ(opened.count(), 1);
  ASSERT_EQ(manager.specs.size(), 1);
  EXPECT_EQ(manager.specs[0].initial_properties.value(QStringLiteral("currentTab")).toInt(), 4);
}

TEST(SidebarManagerLifecycle, OpenSelectsInitialTabAndRetainsHostOnRepeatedRequests) {
  SidebarManagerHarness manager;
  const QString monitor = QStringLiteral("DP-3");
  QSignalSpy opened(&manager, &SidebarManager::sidebarOpened);
  QSignalSpy closed(&manager, &SidebarManager::sidebarClosed);
  manager.onCurrentTabChanged(monitor, 2);
  manager.open(monitor, 6);
  ASSERT_TRUE(manager.isOpen(monitor));
  ASSERT_EQ(manager.specs.size(), 1);
  EXPECT_EQ(manager.specs.front().initial_properties.value(QStringLiteral("currentTab")).toInt(), 6);

  manager.open(monitor, 0);
  manager.open(monitor, 0);
  EXPECT_TRUE(manager.isOpen(monitor));
  EXPECT_EQ(manager.currentTabForMonitor(monitor), 0);
  EXPECT_EQ(manager.specs.size(), 1);
  EXPECT_EQ(opened.count(), 1);
  EXPECT_EQ(closed.count(), 0);
}

TEST(SidebarManagerLifecycle, ConfigureNotificationDoesNotDuplicateOpenSignal) {
  SidebarManagerHarness manager;
  QSignalSpy opened(&manager, &SidebarManager::sidebarOpened);
  manager.toggle(QStringLiteral("DP-3"));
  QMetaObject::invokeMethod(manager.hosts.front(), "configured", Qt::DirectConnection);
  deliverQueuedSignals();
  EXPECT_TRUE(manager.isOpen(QStringLiteral("DP-3")));
  EXPECT_EQ(opened.count(), 1);
}

TEST(SidebarManagerLifecycle, AnimatedCloseRetainsHostUntilCallback) {
  SidebarManagerHarness manager;
  manager.toggle(QStringLiteral("DP-3"));
  QPointer<LayerSurfaceHost> host = manager.hosts.front();
  manager.close(QStringLiteral("DP-3"));
  EXPECT_FALSE(manager.isOpen(QStringLiteral("DP-3")));
  manager.onClosingAnimationFinished(QStringLiteral("DP-3"));
  deliverQueuedSignals();
  QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  EXPECT_TRUE(host.isNull());
}

TEST(SidebarManagerLifecycle, ReopensWithFreshHostAndSameEngineUntilManagerTeardown) {
  QPointer<QQmlEngine> engine;
  QPointer<LayerSurfaceHost> last_host;
  {
    SidebarManagerHarness manager;
    const QString monitor = QStringLiteral("DP-3");
    manager.open(monitor, 1);
    ASSERT_EQ(manager.specs.size(), 1);
    engine = manager.specs.front().engine;
    ASSERT_NE(engine, nullptr);
    auto* provider = engine->imageProvider(QStringLiteral("icon"));
    ASSERT_NE(provider, nullptr);
    manager.close(monitor);
    manager.onClosingAnimationFinished(monitor);
    manager.open(monitor, 3);
    ASSERT_EQ(manager.specs.size(), 2);
    last_host = manager.hosts.back();
    EXPECT_NE(manager.hosts.front(), last_host.data());
    EXPECT_EQ(manager.specs.back().engine, engine.data());
    EXPECT_EQ(engine->imageProvider(QStringLiteral("icon")), provider);
    EXPECT_EQ(manager.specs.back().initial_properties.value(QStringLiteral("currentTab")).toInt(), 3);
    QObject::connect(last_host, &QObject::destroyed, [engine] { EXPECT_FALSE(engine.isNull()); });
  }
  QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  EXPECT_TRUE(last_host.isNull());
  EXPECT_TRUE(engine.isNull());
}

TEST(SidebarManagerLifecycle, CrossMonitorOpenRetainsClosingHost) {
  SidebarManagerHarness manager;
  manager.toggle(QStringLiteral("DP-3"));
  manager.toggle(QStringLiteral("HDMI-A-1"));
  EXPECT_FALSE(manager.isOpen(QStringLiteral("DP-3")));
  EXPECT_TRUE(manager.isOpen(QStringLiteral("HDMI-A-1")));
  EXPECT_EQ(manager.hosts.size(), 2);
}

TEST(SidebarManagerLifecycle, SameMonitorReopenMakesOldAnimationCallbackNoOp) {
  SidebarManagerHarness manager;
  manager.toggle(QStringLiteral("DP-3"));
  manager.close(QStringLiteral("DP-3"));
  manager.toggle(QStringLiteral("DP-3"));
  manager.onClosingAnimationFinished(QStringLiteral("DP-3"));
  EXPECT_TRUE(manager.isOpen(QStringLiteral("DP-3")));
  EXPECT_EQ(manager.hosts.size(), 1);
}

TEST(SidebarManagerLifecycle, OpenFailureLeavesLogicalStateClosed) {
  SidebarManagerHarness manager;
  QSignalSpy opened(&manager, &SidebarManager::sidebarOpened);
  manager.open_succeeds = false;
  manager.toggle(QStringLiteral("DP-3"));
  EXPECT_FALSE(manager.isOpen(QStringLiteral("DP-3")));
  EXPECT_EQ(opened.count(), 0);
}

TEST(SidebarManagerLifecycle, HostFailureAndDuplicateTerminalCallbacksCloseOnce) {
  SidebarManagerHarness manager;
  QSignalSpy closed(&manager, &SidebarManager::sidebarClosed);
  manager.toggle(QStringLiteral("DP-3"));
  LayerSurfaceHost* host = manager.hosts.front();
  QMetaObject::invokeMethod(host, "failed", Qt::DirectConnection, Q_ARG(QString, QStringLiteral("failure")));
  QMetaObject::invokeMethod(host, "closed", Qt::DirectConnection);
  deliverQueuedSignals();
  EXPECT_FALSE(manager.isOpen(QStringLiteral("DP-3")));
  EXPECT_EQ(closed.count(), 1);
}

TEST(SidebarManagerLifecycle, StaleTerminalCallbackCannotCloseReplacement) {
  SidebarManagerHarness manager;
  manager.toggle(QStringLiteral("DP-3"));
  LayerSurfaceHost* stale = manager.hosts.front();
  manager.close(QStringLiteral("DP-3"));
  manager.onClosingAnimationFinished(QStringLiteral("DP-3"));
  manager.toggle(QStringLiteral("DP-3"));
  QMetaObject::invokeMethod(stale, "closed", Qt::DirectConnection);
  deliverQueuedSignals();
  EXPECT_TRUE(manager.isOpen(QStringLiteral("DP-3")));
}

TEST(SidebarManagerLifecycle, OutputRemovalClearsStateAndCache) {
  SidebarManagerHarness manager;
  QSignalSpy closed(&manager, &SidebarManager::sidebarClosed);
  manager.onCurrentTabChanged(QStringLiteral("DP-3"), 4);
  manager.toggle(QStringLiteral("DP-3"));
  manager.outputRemoved(QStringLiteral("DP-3"));
  EXPECT_FALSE(manager.isOpen(QStringLiteral("DP-3")));
  EXPECT_EQ(manager.currentTabForMonitor(QStringLiteral("DP-3")), 0);
  EXPECT_EQ(closed.count(), 1);
}

TEST(SidebarManagerLifecycle, ProviderLossClosesAllImmediatelyWithoutReplay) {
  SidebarManagerHarness manager;
  QSignalSpy closed(&manager, &SidebarManager::sidebarClosed);
  manager.toggle(QStringLiteral("DP-3"));
  manager.available = false;
  manager.providerChanged();
  EXPECT_FALSE(manager.isOpen(QStringLiteral("DP-3")));
  EXPECT_EQ(closed.count(), 1);
  manager.available = true;
  manager.providerChanged();
  EXPECT_FALSE(manager.isOpen(QStringLiteral("DP-3")));
  EXPECT_EQ(manager.specs.size(), 1);
}

TEST(SidebarManagerCurrentTab, EmitsRepeatedReportsAndKeepsPerMonitorState) {
  SidebarManagerHarness manager;
  QSignalSpy spy(&manager, &SidebarManager::currentTabChanged);
  manager.onCurrentTabChanged(QStringLiteral("DP-3"), 4);
  manager.onCurrentTabChanged(QStringLiteral("DP-3"), 4);
  manager.onCurrentTabChanged(QStringLiteral("HDMI-A-1"), 2);
  EXPECT_EQ(manager.currentTabForMonitor(QStringLiteral("DP-3")), 4);
  EXPECT_EQ(manager.currentTabForMonitor(QStringLiteral("HDMI-A-1")), 2);
  EXPECT_EQ(spy.count(), 3);
}

TEST(SidebarManagerLifecycle, ScreenshotLaunchWaitsForCloseAndSurfaceHandoff) {
  SidebarManagerHarness manager;
  const QString monitor = QStringLiteral("DP-3");
  bool finished = false;
  manager.request.finished = [&] {
    EXPECT_TRUE(manager.launched.isEmpty());
    finished = true;
  };
  manager.toggle(monitor);
  manager.captureArea(monitor);
  EXPECT_FALSE(manager.isOpen(monitor));
  EXPECT_FALSE(finished);
  EXPECT_TRUE(manager.launched.isEmpty());

  manager.onClosingAnimationFinished(monitor);
  EXPECT_TRUE(finished);
  EXPECT_EQ(manager.launched, manager.executable);
}

TEST(SidebarManagerLifecycle, MissingScreenshotExecutableKeepsSidebarOpen) {
  SidebarManagerHarness manager;
  const QString monitor = QStringLiteral("DP-3");
  manager.executable.clear();
  manager.toggle(monitor);
  EXPECT_FALSE(manager.screenshotAvailable());
  manager.captureArea(monitor);
  EXPECT_TRUE(manager.isOpen(monitor));
}

TEST(SessionOverlaySurfacePolicy, CoversOnlyTheRequestedOutputWithExclusiveKeyboardAndPointerInput) {
  const auto spec = sessionOverlaySpec(QGuiApplication::primaryScreen());
  using namespace Holonight::Wayland;
  EXPECT_EQ(spec.output, QGuiApplication::primaryScreen());
  EXPECT_EQ(spec.name_space, QStringLiteral("session-overlay"));
  EXPECT_EQ(spec.layer, Layer::Overlay);
  EXPECT_EQ(spec.anchors, Anchor::Top | Anchor::Bottom | Anchor::Left | Anchor::Right);
  EXPECT_EQ(spec.exclusive_zone, -1);
  EXPECT_EQ(spec.keyboard_interactivity, KeyboardInteractivity::Exclusive);
  EXPECT_EQ(spec.input_region_policy, InputRegionPolicy::Default);
}

#include "LauncherSurface.h"
#include "LauncherSurfaceLifecycle.h"

#include <QGuiApplication>
#include <QQmlAbstractUrlInterceptor>
#include <QScreen>
#include <QTest>

#include <atomic>
#include <gtest/gtest.h>

TEST(LauncherSurfaceLifecycle, DefersShowUntilProviderBecomesAvailable) {
  LauncherSurfaceLifecycle lifecycle;

  const LauncherSurfaceCommand pending = lifecycle.show(QStringLiteral("DP-1"), false);
  EXPECT_EQ(pending.type, LauncherSurfaceCommandType::None);
  EXPECT_TRUE(lifecycle.pendingShow());
  EXPECT_EQ(lifecycle.pendingScreen(), QStringLiteral("DP-1"));

  const LauncherSurfaceCommand create = lifecycle.providerAvailabilityChanged(true);
  EXPECT_EQ(create.type, LauncherSurfaceCommandType::CreateSurface);
  EXPECT_EQ(create.screen_name, QStringLiteral("DP-1"));
  EXPECT_FALSE(lifecycle.pendingShow());
  EXPECT_TRUE(lifecycle.pendingScreen().isEmpty());
}

TEST(LauncherSurfaceLifecycle, ActiveShowRequestsSurfaceCreationAndPublishesResult) {
  LauncherSurfaceLifecycle lifecycle;

  const LauncherSurfaceCommand create = lifecycle.show(QStringLiteral("HDMI-A-1"), true);
  EXPECT_EQ(create.type, LauncherSurfaceCommandType::CreateSurface);
  EXPECT_EQ(create.screen_name, QStringLiteral("HDMI-A-1"));

  const LauncherSurfaceCommand visible = lifecycle.surfaceCreated(true);
  ASSERT_TRUE(visible.visible.has_value());
  EXPECT_TRUE(*visible.visible);
  EXPECT_TRUE(lifecycle.visible());
}

TEST(LauncherSurfaceLifecycle, ToggleVisibleSurfaceStartsCloseAnimationOnce) {
  LauncherSurfaceLifecycle lifecycle;
  const LauncherSurfaceCommand create = lifecycle.show(QString(), true);
  EXPECT_EQ(create.type, LauncherSurfaceCommandType::CreateSurface);
  const LauncherSurfaceCommand visible = lifecycle.surfaceCreated(true);
  ASSERT_TRUE(visible.visible.has_value());
  EXPECT_TRUE(*visible.visible);

  const LauncherSurfaceCommand close = lifecycle.toggle(QString(), true, true);
  EXPECT_EQ(close.type, LauncherSurfaceCommandType::StartCloseAnimation);
  EXPECT_TRUE(lifecycle.closing());

  const LauncherSurfaceCommand duplicate = lifecycle.hide(true);
  EXPECT_EQ(duplicate.type, LauncherSurfaceCommandType::None);
}

TEST(LauncherSurfaceLifecycle, NotifyHideReadyDestroysSurfaceAndClearsVisibility) {
  LauncherSurfaceLifecycle lifecycle;
  const LauncherSurfaceCommand create = lifecycle.show(QString(), true);
  EXPECT_EQ(create.type, LauncherSurfaceCommandType::CreateSurface);
  const LauncherSurfaceCommand visible = lifecycle.surfaceCreated(true);
  ASSERT_TRUE(visible.visible.has_value());
  EXPECT_TRUE(*visible.visible);
  const LauncherSurfaceCommand close = lifecycle.hide(true);
  EXPECT_EQ(close.type, LauncherSurfaceCommandType::StartCloseAnimation);

  const LauncherSurfaceCommand destroy = lifecycle.notifyHideReady(true);
  EXPECT_EQ(destroy.type, LauncherSurfaceCommandType::DestroySurface);
  ASSERT_TRUE(destroy.visible.has_value());
  EXPECT_FALSE(*destroy.visible);
  EXPECT_FALSE(lifecycle.visible());
  EXPECT_FALSE(lifecycle.closing());
}

TEST(LauncherSurfaceLifecycle, SurfaceClosedClearsClosingAndVisibility) {
  LauncherSurfaceLifecycle lifecycle;
  const LauncherSurfaceCommand create = lifecycle.show(QString(), true);
  EXPECT_EQ(create.type, LauncherSurfaceCommandType::CreateSurface);
  const LauncherSurfaceCommand visible = lifecycle.surfaceCreated(true);
  ASSERT_TRUE(visible.visible.has_value());
  EXPECT_TRUE(*visible.visible);
  const LauncherSurfaceCommand close = lifecycle.hide(true);
  EXPECT_EQ(close.type, LauncherSurfaceCommandType::StartCloseAnimation);

  const LauncherSurfaceCommand closed = lifecycle.surfaceClosed();
  EXPECT_EQ(closed.type, LauncherSurfaceCommandType::DestroySurface);
  ASSERT_TRUE(closed.visible.has_value());
  EXPECT_FALSE(*closed.visible);
  EXPECT_FALSE(lifecycle.visible());
  EXPECT_FALSE(lifecycle.closing());
}

TEST(LauncherSurfaceLifecycle, RepeatedShowIsIdempotentAndStaleCloseCannotRetireReplacement) {
  LauncherSurfaceLifecycle lifecycle;
  EXPECT_EQ(lifecycle.show("DP-1", true).type, LauncherSurfaceCommandType::CreateSurface);
  EXPECT_TRUE(lifecycle.surfaceCreated(true).visible.value());
  EXPECT_EQ(lifecycle.show("DP-1", true).type, LauncherSurfaceCommandType::None);
  EXPECT_EQ(lifecycle.hide(true).type, LauncherSurfaceCommandType::StartCloseAnimation);
  EXPECT_EQ(lifecycle.show("DP-2", true).type, LauncherSurfaceCommandType::CreateSurface);
  EXPECT_TRUE(lifecycle.surfaceCreated(true).visible.value());
  EXPECT_EQ(lifecycle.notifyHideReady(true).type, LauncherSurfaceCommandType::None);
  EXPECT_TRUE(lifecycle.visible());
}

namespace {
class LauncherHarness : public LauncherSurface {
 public:
  LauncherHarness() {
    request.finished = [this] { ++finishes; };
    setEngineDecorator([this](QQmlEngine& engine) {
      ++engines;
      EXPECT_NE(engine.imageProvider("icon"), nullptr);
      engine.addUrlInterceptor(new Source(&engine, fail_first));
    });
  }

  bool available = true;
  bool fail_first = false;
  int engines = 0;
  int finishes = 0;
  QList<bool> modes;

 private:
  class Source : public QObject, public QQmlAbstractUrlInterceptor {
   public:
    Source(QQmlEngine* engine, bool fail_first) : QObject(engine), fail_first_(fail_first) {}

    QUrl intercept(const QUrl& url, DataType) override {
      if (!url.path().endsWith("/Launcher.qml") || fail_first_.exchange(false)) {
        return url;
      }
      return QUrl("data:text/plain,import QtQml%0AQtObject %7B%7D");
    }

   private:
    std::atomic_bool fail_first_;
  };

  bool providerAvailable() const override { return available; }
  bool openHost(Holonight::Wayland::LayerSurfaceHost&, const Holonight::Wayland::LayerSurfaceSpec& spec) override {
    EXPECT_EQ(spec.output, QGuiApplication::primaryScreen());
    EXPECT_EQ(spec.keyboard_interactivity, Holonight::Wayland::KeyboardInteractivity::Exclusive);
    modes.append(clipboardMode());
    return true;
  }
};
}  // namespace

TEST(LauncherLoading, ReplacementWinsAndReopenUsesResolvedEngineSynchronously) {
  LauncherHarness surface;
  surface.show();
  EXPECT_EQ(surface.engines, 1);
  EXPECT_FALSE(surface.isVisible());
  surface.show();
  surface.hide();
  surface.show();
  surface.toggleClipboard({});
  ASSERT_TRUE(QTest::qWaitFor([&] { return surface.isVisible(); }));
  EXPECT_EQ(surface.modes, QList<bool>({true}));
  surface.retire();
  surface.show();
  EXPECT_TRUE(surface.isVisible());
  EXPECT_EQ(surface.engines, 1);
  EXPECT_EQ(surface.modes, QList<bool>({true, false}));
}

TEST(LauncherLoading, FailureReleasesOwnershipAndAllowsRetry) {
  LauncherHarness surface;
  surface.fail_first = true;
  surface.show();
  ASSERT_TRUE(QTest::qWaitFor([&] { return surface.finishes == 1; }));
  EXPECT_FALSE(surface.isVisible());
  surface.show();
  ASSERT_TRUE(QTest::qWaitFor([&] { return surface.isVisible(); }));
  EXPECT_EQ(surface.modes.size(), 1);
}

TEST(LauncherLoading, ProviderLossCancelsAndDestructionDropsCompletion) {
  LauncherHarness surface;
  surface.show();
  surface.available = false;
  ASSERT_TRUE(QTest::qWaitFor([&] { return surface.finishes == 1; }));
  EXPECT_TRUE(surface.modes.isEmpty());
  {
    LauncherHarness pending;
    pending.show();
    EXPECT_EQ(pending.engines, 1);
  }
  QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

TEST(LauncherLoading, RemovingOutputRetiresPendingRequestBeforeReopen) {
  LauncherHarness surface;
  auto* screen = QGuiApplication::primaryScreen();
  ASSERT_NE(screen, nullptr);
  surface.show(screen->name());
  qGuiApp->screenRemoved(screen);
  EXPECT_EQ(surface.finishes, 1);
  EXPECT_FALSE(surface.isVisible());
  surface.toggleClipboard(screen->name());
  ASSERT_TRUE(QTest::qWaitFor([&] { return surface.isVisible(); }));
  EXPECT_EQ(surface.modes, QList<bool>({true}));
}

TEST(LauncherLoading, ReplacingOutputKeepsOnlyTheNewRequest) {
  const auto screens = QGuiApplication::screens();
  if (screens.size() < 2) {
    GTEST_SKIP() << "Requires two outputs";
  }
  LauncherHarness surface;
  surface.toggleClipboard(screens[1]->name());
  surface.show(screens[0]->name());
  qGuiApp->screenRemoved(screens[1]);
  ASSERT_TRUE(QTest::qWaitFor([&] { return surface.isVisible(); }));
  EXPECT_EQ(surface.modes, QList<bool>({false}));
  EXPECT_EQ(surface.finishes, 0);
}

#include "CompositorService.h"
#include "NotificationService.h"
#include "SessionService.h"
#include "ShellApplication.h"
#include "SurfaceRequest.h"
#include "TooltipSurface.h"
#include "WindowActivationServer.h"

#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickView>
#include <QScreen>
#include <QSignalSpy>
#include <QTest>

#include <gtest/gtest.h>

// Regression test for the Q_ASSERT(registered_ && services_started_) previously in startShell(),
// which aborted the process (even in default GTest Debug builds) when construction order was
// violated. Reaching the end of this test proves the qCritical-guarded early return replaced it.
TEST(ShellApplicationTest, StartShellBeforeReadyDoesNotAbort) {
  ShellApplication app;

  QTest::ignoreMessage(QtCriticalMsg,
                       "ShellApplication: startShell() called before registerQmlTypes()/startServices(); ignoring");
  app.startShell();

  EXPECT_FALSE(app.shellSurfaceManagersConstructedForTest());
}

// The guarded early return must not regress the normal, correctly-ordered startup path.
TEST(ShellApplicationTest, StartShellSucceedsInCorrectOrder) {
  ShellApplication app;

  app.markReadyForShellStartForTest();
  app.startShell();

  EXPECT_TRUE(app.shellSurfaceManagersConstructedForTest());
}

TEST(ShellApplicationTest, SessionCommandFailureCreatesNotification) {
  ShellApplication app;
  app.connectSessionFailureNotificationsForTest();
  NotificationService* notification_service = app.notificationServiceForTest();
  QSignalSpy notification_added(notification_service, &NotificationService::notificationAdded);

  app.sessionServiceForTest()->commandFailed(QStringLiteral("lock"),
                                             QStringLiteral("failed to launch loginctl lock-session"));

  ASSERT_EQ(notification_added.size(), 1);
  ASSERT_EQ(notification_service->rowCount(), 1);
  const QModelIndex idx = notification_service->index(0);
  EXPECT_EQ(idx.data(NotificationService::SummaryRole).toString(), QStringLiteral("Session command failed: lock"));
  EXPECT_EQ(idx.data(NotificationService::BodyRole).toString(),
            QStringLiteral("failed to launch loginctl lock-session"));
}

TEST(ShellApplicationTest, OwnsWindowActivationServerForItsCompositor) {
  ShellApplication app;

  ASSERT_NE(app.windowActivationServerForTest(), nullptr);
  EXPECT_EQ(app.windowActivationServerForTest()->parent(), &app);
  EXPECT_EQ(app.windowActivationServerForTest()->compositor(), app.compositorServiceForTest());
}

TEST(ShellApplicationTest, WindowActivationRegistrationConflictDoesNotAbortServiceStartup) {
  CompositorService blocker_compositor{};
  WindowActivationServer blocker(&blocker_compositor);
  ASSERT_TRUE(blocker.start());
  ShellApplication app;

  app.startServices();

  EXPECT_FALSE(app.windowActivationServerForTest()->start());
}

class ShellSurfaceTestAccess {
 public:
  static void coordinate(ShellApplication& app, SurfaceRequest& request, std::function<void()> dismiss,
                         std::function<void()> retire) {
    app.coordinateSurface(request, std::move(dismiss), std::move(retire));
  }
};

namespace {
class ClickableBar : public QQuickView {
 public:
  std::function<void()> click;

  void dispatchRightClick() {
    const QPointF position(10, 10);
    QMouseEvent press(QEvent::MouseButtonPress, position, position, Qt::RightButton, Qt::RightButton, Qt::NoModifier);
    QGuiApplication::sendEvent(this, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, position, position, Qt::RightButton, Qt::NoButton, Qt::NoModifier);
    QGuiApplication::sendEvent(this, &release);
    QCoreApplication::sendPostedEvents();
  }

 protected:
  void mouseReleaseEvent(QMouseEvent*) override { click(); }
};
}  // namespace

TEST(ShellApplicationTest, BarClickRetiresTheOldOwnerAndDeliversTheNewActionOnce) {
  ShellApplication app;
  ClickableBar bar;
  bar.resize(200, 64);
  bar.installEventFilter(&app);
  auto* tooltip = app.findChild<TooltipSurface*>();
  ASSERT_NE(tooltip, nullptr);

  SurfaceRequest sidebar;
  SurfaceRequest status;
  bool sidebar_open = false;
  int status_dismissed = 0;
  const auto retire_sidebar = [&] {
    sidebar_open = false;
    sidebar.finish();
  };
  const auto dismiss_status = [&] {
    ++status_dismissed;
    status.finish();
  };
  ShellSurfaceTestAccess::coordinate(app, sidebar, retire_sidebar, retire_sidebar);
  ShellSurfaceTestAccess::coordinate(app, status, dismiss_status, dismiss_status);
  ASSERT_TRUE(sidebar.open(QStringLiteral("clock"), {}));
  sidebar_open = true;
  EXPECT_TRUE(tooltip->suppressed());

  int clicks = 0;
  bar.click = [&] {
    ++clicks;
    EXPECT_TRUE(status.open(QStringLiteral("network"), {}, true));
    EXPECT_FALSE(sidebar_open);
  };
  bar.dispatchRightClick();
  EXPECT_EQ(clicks, 1);
  EXPECT_EQ(status_dismissed, 0);
  EXPECT_TRUE(tooltip->suppressed());

  bar.click = [&] { ++clicks; };
  bar.dispatchRightClick();
  EXPECT_EQ(clicks, 2);
  EXPECT_EQ(status_dismissed, 1);
  EXPECT_FALSE(tooltip->suppressed());
}

TEST(ShellApplicationTest, SameTriggerTogglesAndRemovingItsOutputRetiresTheRequest) {
  ShellApplication app;
  auto* screen = QGuiApplication::primaryScreen();
  ASSERT_NE(screen, nullptr);
  auto* tooltip = app.findChild<TooltipSurface*>();
  ASSERT_NE(tooltip, nullptr);

  SurfaceRequest tray;
  int dismissed = 0;
  int retired = 0;
  ShellSurfaceTestAccess::coordinate(
      app, tray,
      [&] {
        ++dismissed;
        tray.finish();
      },
      [&] {
        ++retired;
        tray.finish();
      });
  ASSERT_TRUE(tray.open(QStringLiteral("first"), screen->name(), true));
  EXPECT_FALSE(tray.open(QStringLiteral("first"), screen->name(), true));
  EXPECT_EQ(dismissed, 1);
  EXPECT_EQ(retired, 0);

  ASSERT_TRUE(tray.open(QStringLiteral("first"), screen->name(), true));
  EXPECT_TRUE(tray.open(QStringLiteral("second"), screen->name(), true));
  EXPECT_EQ(retired, 1);
  EXPECT_TRUE(tooltip->suppressed());

  ASSERT_TRUE(QMetaObject::invokeMethod(qGuiApp, "screenRemoved", Qt::DirectConnection, screen));
  EXPECT_EQ(retired, 2);
  EXPECT_FALSE(tooltip->suppressed());
}

TEST(ShellApplicationTest, FocusChangesKeepTheSurfaceAndWorkspaceChangesDismissIt) {
  ShellApplication app;
  app.startServices();

  CompositorSnapshot snapshot;
  snapshot.connected = true;
  snapshot.focused_output = QStringLiteral("DP-1");
  snapshot.workspaces = {
      {.id = QStringLiteral("first"), .outputs = {QStringLiteral("DP-1")}, .active = true, .focused = true},
      {.id = QStringLiteral("second"), .outputs = {QStringLiteral("DP-2")}, .active = true},
      {.id = QStringLiteral("third"), .outputs = {QStringLiteral("DP-2")}},
  };
  app.compositorServiceForTest()->publishSnapshotForTest(snapshot);

  SurfaceRequest status;
  int dismissals = 0;
  const auto dismiss = [&] {
    ++dismissals;
    status.finish();
  };
  ShellSurfaceTestAccess::coordinate(app, status, dismiss, dismiss);
  ASSERT_TRUE(status.open(QStringLiteral("network"), {}));

  snapshot.focused_output = QStringLiteral("DP-2");
  snapshot.workspaces[0].focused = false;
  snapshot.workspaces[1].focused = true;
  app.compositorServiceForTest()->publishSnapshotForTest(snapshot);
  EXPECT_EQ(dismissals, 0);

  snapshot.workspaces[1].active = false;
  snapshot.workspaces[1].focused = false;
  snapshot.workspaces[2].active = true;
  snapshot.workspaces[2].focused = true;
  app.compositorServiceForTest()->publishSnapshotForTest(snapshot);
  EXPECT_EQ(dismissals, 1);
}

#include "StatusPopupGeometry.h"
#include "StatusPopupSurface.h"
#include "TrayMenuSurface.h"
#include "TrayMenuSurfacePolicy.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QScreen>

#include <algorithm>
#include <gtest/gtest.h>

using namespace Holonight::Wayland;

namespace {
void expectDismissPolicy(const LayerSurfaceSpec& spec, QScreen* screen, const QString& name, const QUrl& url) {
  EXPECT_EQ(spec.output, screen);
  EXPECT_EQ(spec.name_space, name);
  EXPECT_EQ(spec.layer, Layer::Top);
  EXPECT_EQ(spec.anchors, Anchor::Top | Anchor::Bottom | Anchor::Left | Anchor::Right);
  EXPECT_EQ(spec.width, 0);
  EXPECT_EQ(spec.height, 0);
  EXPECT_EQ(spec.exclusive_zone, 0);
  EXPECT_EQ(spec.input_region_policy, InputRegionPolicy::Default);
  EXPECT_TRUE(spec.input_region.isEmpty());
  EXPECT_EQ(spec.qml_url, url);
  EXPECT_EQ(spec.color, QColor(Qt::transparent));
}
}  // namespace

TEST(PairedSurfacePolicy, DescribesStatusContentAndDismissSurfacesCompletely) {
  QScreen* screen = QGuiApplication::primaryScreen();
  ASSERT_NE(screen, nullptr);
  const int anchor_x = screen->geometry().x() + 300;
  const PairedLayerSurfaceSpec pair = StatusPopupSurface::surfaceSpec(screen, QStringLiteral("audio"), anchor_x, 40);
  const StatusPopupSurfacePlacement placement =
      statusPopupSurfacePlacement(screen->geometry(), screen->availableGeometry(), anchor_x, 40);
  expectDismissPolicy(pair.dismiss, screen, QStringLiteral("status-popup-dismiss"),
                      QUrl(QStringLiteral("qrc:/HolonightShell/Popups/Status/StatusPopupDismissOverlay.qml")));
  EXPECT_EQ(pair.content.name_space, QStringLiteral("status-popup"));
  EXPECT_EQ(pair.content.anchors, Anchor::Top | Anchor::Left);
  EXPECT_EQ(QSize(pair.content.width, pair.content.height), placement.surface_size);
  EXPECT_EQ(pair.content.margin_left, placement.left_margin);
  EXPECT_EQ(pair.content.input_region_policy, InputRegionPolicy::Empty);
  EXPECT_EQ(pair.content.keyboard_interactivity, KeyboardInteractivity::OnDemand);
  EXPECT_EQ(pair.content.initial_properties.value(QStringLiteral("popupId")).toString(), QStringLiteral("audio"));
  EXPECT_EQ(pair.content.initial_properties.value(QStringLiteral("maximumSurfaceHeight")).toInt(),
            statusPopupMaximumSize(screen->geometry(), screen->availableGeometry()).height());
  EXPECT_EQ(pair.content.initial_properties.value(QStringLiteral("anchorCenter")).toInt(), placement.anchor_center);
  EXPECT_TRUE(static_cast<bool>(pair.content.before_load));
  QQmlEngine engine;
  pair.content.before_load(&engine);
  EXPECT_NE(engine.imageProvider(QStringLiteral("icon")), nullptr);
}

TEST(PairedSurfacePolicy, ReservesSubmenuSpaceOnEitherSideBeforeOpening) {
  const QRect screen(1920, 0, 1920, 1080);
  for (const int anchor_x : {2500, 3800}) {
    const auto placement = trayMenuPlacement(screen, anchor_x, 50, true);
    const auto geometry = trayMenuGeometry(screen, placement);
    const bool opens_left = anchor_x == 3800;
    const int stride = placement.width + kTraySubmenuGap;
    ASSERT_EQ(geometry.column_count, 2);
    EXPECT_EQ(geometry.column_index, opens_left ? 1 : 0);
    EXPECT_EQ(placement.column_step, opens_left ? -1 : 1);
    EXPECT_EQ(geometry.margin_left + geometry.padding_left + geometry.column_index * stride, placement.x);
    EXPECT_EQ(geometry.margin_top + geometry.padding_top, 52);
    EXPECT_GT(placement.height, 480);
    EXPECT_LE(geometry.margin_top + geometry.surface_height, screen.height());

    const QRect parent(geometry.padding_left + geometry.column_index * stride, geometry.padding_top, placement.width,
                       40);
    const QRect child = parent.translated(placement.column_step * stride, 0);
    const QPoint gap(std::min(parent.right(), child.right()) + 1, parent.center().y());
    const auto closed_region = trayMenuInputRegion({QRectF(parent)});
    EXPECT_TRUE(closed_region.contains(parent.center()));
    EXPECT_FALSE(closed_region.contains(child.center()));
    EXPECT_FALSE(closed_region.contains(parent.bottomLeft() + QPoint(0, 1)));
    const auto open_region = trayMenuInputRegion({QRectF(parent), QRectF(child)});
    EXPECT_TRUE(open_region.contains(child.center()));
    EXPECT_FALSE(open_region.contains(gap));
  }
}

TEST(PairedSurfacePolicy, ShiftsTrayPairOnlyAsFarAsNeededToFit) {
  const QRect screen(0, 0, 520, 1080);
  const auto placement = trayMenuPlacement(screen, 200, 50, true);
  EXPECT_EQ(placement.column_step, -1);
  const auto geometry = trayMenuGeometry(screen, placement);
  EXPECT_EQ(geometry.column_count, 2);
  EXPECT_EQ(geometry.margin_left + geometry.padding_left, 8);
  const auto standalone = trayMenuGeometry(screen, trayMenuPlacement(screen, 200, 50, false));
  EXPECT_EQ(standalone.column_count, 1);
  EXPECT_EQ(standalone.margin_left + standalone.padding_left, 200);
}

TEST(PairedSurfacePolicy, FitsTrayMenuOnNarrowAndShortOutputs) {
  const QRect screen(0, 0, 200, 80);
  const auto placement = trayMenuPlacement(screen, 100, 62, true);
  EXPECT_EQ(placement.y, 64);
  EXPECT_EQ(placement.height, 8);
  const auto geometry = trayMenuGeometry(screen, placement);
  EXPECT_EQ(geometry.column_count, 1);
  EXPECT_EQ(geometry.column_index, 0);
  EXPECT_LE(geometry.margin_left + geometry.surface_width, screen.width());
  EXPECT_LE(geometry.margin_top + geometry.surface_height, screen.height());
}

TEST(PairedSurfacePolicy, TrayInputRegionExcludesShadowsGapAndSpaceBelowShorterPanel) {
  const auto region = trayMenuInputRegion({QRectF(12, 12, 244, 40), QRectF(262, 20, 244, 100)});
  EXPECT_TRUE(region.contains(QPoint(12, 12)));
  EXPECT_TRUE(region.contains(QPoint(505, 119)));
  EXPECT_FALSE(region.contains(QPoint(11, 30)));
  EXPECT_FALSE(region.contains(QPoint(258, 30)));
  EXPECT_FALSE(region.contains(QPoint(20, 52)));
  EXPECT_FALSE(region.contains(QPoint(270, 19)));
  EXPECT_FALSE(region.contains(QPoint(506, 60)));
  EXPECT_TRUE(trayMenuInputRegion({}).isEmpty());
}

TEST(PairedSurfacePolicy, DescribesTrayContentPropertiesAndImageProvider) {
  QScreen* screen = QGuiApplication::primaryScreen();
  ASSERT_NE(screen, nullptr);
  TrayMenuSurface tray;
  DbusMenuModel model({DbusMenuItem{.id = 1, .label = QStringLiteral("Item")}});
  const QPoint request = screen->geometry().topLeft() + QPoint(100, 100);
  const PairedLayerSurfaceSpec pair = tray.surfaceSpec(screen, request.x(), request.y(), &model);
  expectDismissPolicy(pair.dismiss, screen, QStringLiteral("tray-menu-dismiss"),
                      QUrl(QStringLiteral("qrc:/HolonightShell/Tray/TrayMenuDismissOverlay.qml")));
  EXPECT_EQ(pair.content.name_space, QStringLiteral("tray-menu"));
  EXPECT_EQ(pair.content.input_region_policy, InputRegionPolicy::Empty);
  EXPECT_TRUE(pair.content.input_region.isEmpty());
  EXPECT_EQ(pair.content.initial_properties.value(QStringLiteral("columnCount")).toInt(), 1);
  EXPECT_EQ(pair.content.initial_properties.value(QStringLiteral("columnIndex")).toInt(), 0);
  EXPECT_LT(pair.content.width, 2 * kTrayMenuWidth);
  EXPECT_EQ(pair.content.anchors, Anchor::Top | Anchor::Left);
  EXPECT_EQ(pair.content.keyboard_interactivity, KeyboardInteractivity::OnDemand);
  EXPECT_EQ(pair.content.initial_properties.value(QStringLiteral("menuModel")).value<DbusMenuModel*>(), &model);
  EXPECT_EQ(pair.content.initial_properties.value(QStringLiteral("menuClient")).value<QObject*>(), &tray);
  EXPECT_EQ(pair.content.initial_properties.value(QStringLiteral("columnWidth")).toInt(), kTrayMenuWidth);
  EXPECT_TRUE(static_cast<bool>(pair.content.before_load));
  QQmlEngine engine;
  pair.content.before_load(&engine);
  EXPECT_NE(engine.imageProvider(QStringLiteral("icon")), nullptr);
}

TEST(PairedSurfacePolicy, ReservesTraySubmenuColumnOnlyForOpenableRows) {
  QScreen* screen = QGuiApplication::primaryScreen();
  ASSERT_NE(screen, nullptr);
  if (screen->geometry().width() < 2 * kTrayMenuWidth + kTraySubmenuGap + 16) {
    GTEST_SKIP() << "Screen must fit two submenu columns";
  }
  const QPoint anchor = screen->geometry().topLeft() + QPoint(100, 100);
  TrayMenuSurface tray;
  const auto columns = [&](DbusMenuModel& model) {
    return tray.surfaceSpec(screen, anchor.x(), anchor.y(), &model)
        .content.initial_properties.value(QStringLiteral("columnCount"))
        .toInt();
  };
  const DbusMenuItem child{.id = 3, .label = QStringLiteral("Child")};
  DbusMenuModel unavailable({
      DbusMenuItem{.id = 1, .enabled = false, .children = {child}},
      DbusMenuItem{.id = 2, .visible = false, .children = {child}},
  });
  DbusMenuModel available({DbusMenuItem{.id = 1, .children = {child}}});
  EXPECT_EQ(columns(unavailable), 1);
  EXPECT_EQ(columns(available), 2);
}

#include "WindowSurface.h"

#include "IconImageProvider.h"
#include "ShellConstants.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickView>
#include <QScreen>

using namespace Holonight::Wayland;

void WindowSurface::toggle(const QString& screen, const QRectF& anchor) {
  if (!request.open(QStringLiteral("windows"), screen, true)) {
    return;
  }
  mode_ = 0;
  target_.clear();
  choices_.clear();
  beside_anchor_ = false;
  show(screen, anchor);
}
void WindowSurface::toggleWorkspaceOverview(const QString& screen) {
  if (request.open(QStringLiteral("workspace-overview"), screen, true)) {
    mode_ = kWorkspaceOverviewMode;
    show(screen);
  }
}
void WindowSurface::menu(const QString& identifier, const QString& screen, const QRectF& anchor, bool beside) {
  if (!request.open(QStringLiteral("window-menu:") + identifier, screen, true)) {
    return;
  }
  mode_ = 1;
  target_ = identifier;
  beside_anchor_ = beside;
  show(screen, anchor);
}
void WindowSurface::chooser(const QStringList& ids, const QString& screen, const QRectF& anchor,
                            const QString& group_key) {
  if (!request.open(QStringLiteral("window-chooser:") + group_key, screen, true)) {
    return;
  }
  mode_ = 2;
  choices_ = ids;
  target_.clear();
  beside_anchor_ = false;
  show(screen, anchor);
}
void WindowSurface::desktopMenu(const QString& screen, qreal position_x, qreal position_y) {
  if (!request.open(QStringLiteral("desktop-menu"), screen, true)) {
    return;
  }
  mode_ = 3;
  menu_position_ = QPointF(position_x, position_y);
  target_.clear();
  show(screen);
}
QRectF WindowSurface::localAnchor(const QRectF& global, const QRect& geometry) {
  return global.isValid() ? global.translated(-geometry.topLeft()) : QRectF(8, kBarHeight, 0, 0);
}
void WindowSurface::show(const QString& name, const QRectF& anchor) {
  auto* screen = QGuiApplication::primaryScreen();
  for (auto* candidate : QGuiApplication::screens()) {
    if (candidate->name() == name) {
      screen = candidate;
    }
  }
  if (screen == nullptr) {
    request.finish();
    return;
  }
  screen_name_ = screen->name();
  anchor_ = localAnchor(anchor, screen->geometry());
  emit opened();
  emit changed();
  auto spec = surfaceSpec(screen, mode_ == 3, workspaceOverview());
  // Either overview can initialize the engine first. Install both providers once.
  if (overview_engine_setup_) {
    spec.before_load = [setup = overview_engine_setup_, decorate = spec.before_load](QQmlEngine* engine) {
      decorate(engine);
      setup(*engine);
    };
  }
  engine_.prepare(spec, *this);
  const bool opened_surface = openSurface(spec);
  emit changed();
  if (!opened_surface) {
    hide();
  }
}
LayerSurfaceSpec WindowSurface::surfaceSpec(QScreen* screen, bool /*desktop_menu*/, bool workspace_overview) {
  return {
      .output = screen,
      .name_space = workspace_overview ? QStringLiteral("workspace-overview") : QStringLiteral("window-overview"),
      .layer = Layer::Overlay,
      .anchors = Anchor::Top | Anchor::Bottom | Anchor::Left | Anchor::Right,
      .width = 0,
      .height = 0,
      // All menu anchors use the full output coordinate space.
      .exclusive_zone = -1,
      .keyboard_interactivity = KeyboardInteractivity::Exclusive,
      .input_region_policy = workspace_overview ? InputRegionPolicy::Default : InputRegionPolicy::Region,
      .input_region = workspace_overview ? QRegion{} : inputBelowBar(screen->geometry().size()),
      .qml_url = QUrl(workspace_overview ? QStringLiteral("qrc:/HolonightShell/Windows/WorkspaceOverview.qml")
                                         : QStringLiteral("qrc:/HolonightShell/Windows/WindowOverlay.qml")),
      .window_flags = Qt::FramelessWindowHint | Qt::BypassWindowManagerHint,
      .color = Qt::transparent,
      .before_load =
          [](QQmlEngine* engine) { engine->addImageProvider(QStringLiteral("icon"), new IconImageProvider()); },
  };
}
void WindowSurface::hide() {
  const bool was_visible = hasSurface();
  clearPendingSurface();
  closeSurface();
  if (was_visible) {
    emit changed();
  }
  emit dismissed();
  request.finish();
}
QRegion WindowSurface::inputBelowBar(const QSize& size) {
  return QRegion(0, kBarHeight, size.width(), qMax(0, size.height() - kBarHeight));
}

void WindowSurface::onSurfaceConfigured() {
  if (!workspaceOverview() && view() != nullptr) {
    host()->setInputRegion(InputRegionPolicy::Region, inputBelowBar(view()->size()));
  }
}

void WindowSurface::onSurfaceTerminated() {
  clearPendingSurface();
  emit changed();
  emit dismissed();
  request.finish();
}

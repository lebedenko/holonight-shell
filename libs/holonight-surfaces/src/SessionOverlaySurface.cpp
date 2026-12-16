#include "SessionOverlaySurface.h"

#include "IconImageProvider.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QScreen>

using namespace Holonight::Wayland;

LayerSurfaceSpec sessionOverlaySpec(QScreen* output) {
  return {
      .output = output,
      .name_space = QStringLiteral("session-overlay"),
      .layer = Layer::Overlay,
      .anchors = Anchor::Top | Anchor::Bottom | Anchor::Left | Anchor::Right,
      .exclusive_zone = -1,
      .keyboard_interactivity = KeyboardInteractivity::Exclusive,
      .input_region_policy = InputRegionPolicy::Default,
      .qml_url = QUrl(QStringLiteral("qrc:/HolonightShell/Session/SessionOverlay.qml")),
      .before_load =
          [](QQmlEngine* engine) { engine->addImageProvider(QStringLiteral("icon"), new IconImageProvider); },
  };
}

SessionOverlaySurface::SessionOverlaySurface(QObject* parent) : TransientSurfaceHost("SessionOverlay", parent) {
  dismissal_.setSingleShot(true);
  dismissal_.setInterval(110);
  connect(&dismissal_, &QTimer::timeout, this, &SessionOverlaySurface::retire);
}

void SessionOverlaySurface::setSessionLocked(bool locked) {
  locked_ = locked;
  if (locked_) {
    retire();
  }
}

void SessionOverlaySurface::open(const QString& monitor_name) {
  if (locked_ || !providerAvailable() || monitor_name.isEmpty()) {
    return;
  }
  for (auto* screen : QGuiApplication::screens()) {
    if (screen->name() != monitor_name) {
      continue;
    }
    if (request.open(QStringLiteral("session-overlay"), monitor_name) && !openSurface(sessionOverlaySpec(screen))) {
      retire();
    }
    return;
  }
}

void SessionOverlaySurface::onSurfaceConfigured() {
  if (auto* root = rootObject(); root && !root->property("presented").toBool() && !dismissal_.isActive()) {
    active_ = true;
    root->setProperty("presented", true);
  }
}

void SessionOverlaySurface::dismiss() {
  if (!active_) {
    return;
  }
  active_ = false;
  dismissal_.start();
  if (auto* root = rootObject()) {
    root->setProperty("presented", false);
  }
}

void SessionOverlaySurface::commit(int action) {
  if (!active_ || action < 0 || action > 4) {
    return;
  }
  active_ = false;
  const auto generation = generation_;
  // Leave the QML input handler before destroying its layer surface.
  QMetaObject::invokeMethod(
      this,
      [this, generation, action] {
        if (generation == generation_) {
          retire();
          Q_EMIT actionCommitted(action);
        }
      },
      Qt::QueuedConnection);
}

void SessionOverlaySurface::retire() {
  closeSurface();
  onSurfaceTerminated();
}

void SessionOverlaySurface::onSurfaceTerminated() {
  ++generation_;
  active_ = false;
  dismissal_.stop();
  clearPendingSurface();
  request.finish();
}

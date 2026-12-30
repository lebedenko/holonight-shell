#include "SurfaceEngine.h"

#include <QCoreApplication>
#include <QQmlEngine>

void SurfaceEngine::prepare(Holonight::Wayland::LayerSurfaceSpec& spec, QObject& owner) {
  if (!engine_) {
    // The host queues view deletion during teardown. Queue engine deletion after
    // those views, with application ownership if the event loop has stopped.
    engine_ = new QQmlEngine(QCoreApplication::instance());
    QObject::connect(&owner, &QObject::destroyed, engine_, &QObject::deleteLater);
    if (spec.before_load) {
      spec.before_load(engine_);
    }
  }
  spec.engine = engine_;
  spec.before_load = {};
}

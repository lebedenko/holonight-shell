#pragma once

#include <QPointer>

#include <holonight/wayland/layersurfacespec.h>

class QQmlEngine;

// Keep compiled components and image providers local to one surface manager.
// Each open still creates its own view, root object and Wayland role.
class SurfaceEngine {
 public:
  void prepare(Holonight::Wayland::LayerSurfaceSpec& spec, QObject& owner);

 private:
  QPointer<QQmlEngine> engine_;
};

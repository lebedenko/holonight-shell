#include "SidebarSurfacePolicy.h"

#include "IconImageProvider.h"

#include <QQmlEngine>
#include <QScreen>

using Holonight::Wayland::Anchor;
using Holonight::Wayland::KeyboardInteractivity;
using Holonight::Wayland::Layer;
using Holonight::Wayland::LayerSurfaceSpec;

LayerSurfaceSpec sidebarSurfaceSpec(QScreen* screen, const QString& monitor_name, int current_tab,
                                    KeyboardInteractivity keyboard_interactivity) {
  return {
      .output = screen,
      .name_space = QStringLiteral("sidebar"),
      .layer = Layer::Top,
      .anchors = Anchor::Top | Anchor::Bottom | Anchor::Left | Anchor::Right,
      .width = 0,
      .height = 0,
      .exclusive_zone = 0,
      .keyboard_interactivity = keyboard_interactivity,
      .qml_url = QUrl(QStringLiteral("qrc:/HolonightShell/RightSidebar/RightSidebar.qml")),
      .initial_properties =
          {
              {QStringLiteral("barMonitorName"), monitor_name},
              {QStringLiteral("active"), false},
              {QStringLiteral("currentTab"), current_tab},
          },
      .window_flags = Qt::FramelessWindowHint | Qt::BypassWindowManagerHint,
      .color = Qt::transparent,
      .before_load =
          [](QQmlEngine* engine) {
            if (engine != nullptr) {
              engine->addImageProvider(QStringLiteral("icon"), new IconImageProvider());
            }
          },
  };
}

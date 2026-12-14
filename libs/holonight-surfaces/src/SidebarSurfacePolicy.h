#pragma once

#include <holonight/wayland/layersurfacespec.h>

class QScreen;

[[nodiscard]] Holonight::Wayland::LayerSurfaceSpec sidebarSurfaceSpec(
    QScreen* screen, const QString& monitor_name, int current_tab,
    Holonight::Wayland::KeyboardInteractivity keyboard_interactivity);

#pragma once

#include <QRect>
#include <QRegion>
#include <QVariantList>

struct TrayMenuPlacement {
  int x{0};
  int y{0};
  int width{244};
  int height{40};
  int column_capacity{1};
  int column_step{1};
};

struct TrayMenuGeometry {
  int surface_width{};
  int surface_height{};
  int margin_left{};
  int margin_top{};
  int padding_left{};
  int padding_top{};
  int column_count{1};
  int column_index{};
};

inline constexpr int kTrayMenuWidth = 244;
inline constexpr int kTraySubmenuGap = 6;

[[nodiscard]] TrayMenuPlacement trayMenuPlacement(const QRect& screen_geometry, int screen_x, int screen_y,
                                                  bool has_submenu);
[[nodiscard]] TrayMenuGeometry trayMenuGeometry(const QRect& screen_geometry, const TrayMenuPlacement& placement);

[[nodiscard]] QRegion trayMenuInputRegion(const QVariantList& panel_bounds);

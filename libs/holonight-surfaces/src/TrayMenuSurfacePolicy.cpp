#include "TrayMenuSurfacePolicy.h"

#include "ShellConstants.h"

#include <algorithm>

namespace {
constexpr int kMenuGap = 2;
constexpr int kMenuMaxColumns = 2;
constexpr int kShadowPadding = 12;
}  // namespace

TrayMenuPlacement trayMenuPlacement(const QRect& screen, int screen_x, int screen_y, bool has_submenu) {
  const int edge = std::min(kScreenEdgeMargin, std::max(0, (screen.width() - 1) / 2));
  const int available_width = std::max(1, screen.width() - (edge * 2));
  constexpr int pair_width = (kTrayMenuWidth * kMenuMaxColumns) + kTraySubmenuGap;

  TrayMenuPlacement result;
  result.width = std::min(kTrayMenuWidth, available_width);
  result.x = std::clamp(screen_x - screen.x(), edge, screen.width() - result.width - edge);
  if (has_submenu && available_width >= pair_width) {
    result.column_capacity = kMenuMaxColumns;
    const int right_overflow = std::max(0, result.x + pair_width - (screen.width() - edge));
    const int left_overflow = std::max(0, edge - (result.x - kTrayMenuWidth - kTraySubmenuGap));
    result.column_step = left_overflow < right_overflow ? -1 : 1;
  }
  result.y = std::clamp(screen_y - screen.y() + kMenuGap, 0, std::max(0, screen.height() - 1));
  result.height = std::max(1, screen.height() - result.y - kScreenEdgeMargin);
  return result;
}

TrayMenuGeometry trayMenuGeometry(const QRect& screen, const TrayMenuPlacement& placement) {
  TrayMenuGeometry result;
  result.column_count = placement.column_capacity;
  result.column_index = result.column_count == kMenuMaxColumns && placement.column_step < 0 ? 1 : 0;
  const int stride = placement.width + kTraySubmenuGap;
  const int active_width = result.column_count * stride - kTraySubmenuGap;
  const int edge = std::min(kScreenEdgeMargin, (screen.width() - active_width) / 2);
  const int active_x =
      std::clamp(placement.x - result.column_index * stride, edge, screen.width() - active_width - edge);

  result.margin_left = std::max(0, active_x - kShadowPadding);
  result.margin_top = std::max(0, placement.y - kShadowPadding);
  result.padding_left = active_x - result.margin_left;
  result.padding_top = placement.y - result.margin_top;
  result.surface_width =
      active_width + result.padding_left + std::min(kShadowPadding, screen.width() - active_x - active_width);
  result.surface_height = placement.height + result.padding_top +
                          std::min(kShadowPadding, screen.height() - placement.y - placement.height);
  return result;
}

QRegion trayMenuInputRegion(const QVariantList& panel_bounds) {
  QRegion region;
  for (const QVariant& bounds : panel_bounds) {
    region += bounds.toRectF().toAlignedRect();
  }
  return region;
}

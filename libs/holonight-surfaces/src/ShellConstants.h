#pragma once

// Shared geometry constants for layer-shell surfaces.

// Height of the top bar in logical pixels. The bar reserves this as its exclusive zone, so any
// surface that must sit clear of the bar (e.g. top-anchored desktop widgets) offsets by it.
inline constexpr int kBarHeight = 64;
inline constexpr int kStatusPopupTopGap = 4;

// Minimum clearance kept between a popup/menu surface and the screen edge.
inline constexpr int kScreenEdgeMargin = 8;

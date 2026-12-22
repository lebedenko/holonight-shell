#pragma once

#include <QImage>

#include <cstdint>
#include <wayland-client-protocol.h>

namespace overview {
constexpr QImage::Format imageFormat(std::uint32_t format) {
  switch (format) {
    case WL_SHM_FORMAT_XRGB8888:
      return QImage::Format_RGB32;
    case WL_SHM_FORMAT_ARGB8888:
      return QImage::Format_ARGB32_Premultiplied;
    case WL_SHM_FORMAT_XBGR8888:
      // Wayland XB24 stores R, G, B, X in byte order.
      return QImage::Format_RGBX8888;
    case WL_SHM_FORMAT_BGR888:
      // Packed BG24 has three bytes per pixel in R, G, B order.
      return QImage::Format_RGB888;
    default:
      return QImage::Format_Invalid;
  }
}

constexpr int rowStride(int width, std::uint32_t format) {
  // Keep each QImage scanline aligned even for odd-width packed RGB.
  return format == WL_SHM_FORMAT_BGR888 ? (width * 3 + 3) & ~3 : width * 4;
}
}  // namespace overview

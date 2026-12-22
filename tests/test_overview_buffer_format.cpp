#include "OverviewBufferFormat.h"

#include <gtest/gtest.h>

TEST(OverviewBufferFormat, XbgrPreservesRedAndBlueWhenDownscaled) {
  alignas(4) const uchar pixels[]{255, 0, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255, 0, 0, 255, 255};
  const QImage source(pixels, 4, 1, 16, overview::imageFormat(WL_SHM_FORMAT_XBGR8888));
  const auto preview = source.scaled(2, 1, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
  EXPECT_EQ(preview.pixelColor(0, 0), QColor(Qt::red));
  EXPECT_EQ(preview.pixelColor(1, 0), QColor(Qt::blue));
}

TEST(OverviewBufferFormat, PreservesExistingFormatsAndRejectsUnsupportedBuffers) {
  EXPECT_EQ(overview::imageFormat(WL_SHM_FORMAT_XRGB8888), QImage::Format_RGB32);
  EXPECT_EQ(overview::imageFormat(WL_SHM_FORMAT_ARGB8888), QImage::Format_ARGB32_Premultiplied);
  EXPECT_EQ(overview::imageFormat(WL_SHM_FORMAT_RGB565), QImage::Format_Invalid);
}

TEST(OverviewBufferFormat, PackedBgrUsesAlignedRows) {
  constexpr auto format = WL_SHM_FORMAT_BGR888;
  constexpr auto stride = overview::rowStride(3, format);
  ASSERT_EQ(stride, 12);
  EXPECT_EQ(overview::rowStride(4, format), 12);
  EXPECT_EQ(overview::rowStride(4, WL_SHM_FORMAT_XBGR8888), 16);
  alignas(4) uchar pixels[24]{};
  pixels[0] = 255;
  pixels[stride + 2] = 255;
  const QImage frame(pixels, 3, 2, stride, overview::imageFormat(format));
  EXPECT_EQ(frame.pixelColor(0, 0), QColor(Qt::red));
  EXPECT_EQ(frame.pixelColor(0, 1), QColor(Qt::blue));
}

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 HoloNight contributors
#include "CalendarTypes.h"

#include <QColor>
#include <QCryptographicHash>
#include <QRegularExpression>

#include <array>
#include <cmath>

namespace CalendarColors {
QString normalize(QString value) {
  value = value.trimmed();
  if (value.startsWith('#')) {
    // Apple appends alpha after RGB. Calendar markers are always opaque.
    static const QRegularExpression hex("^#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$");
    if (!hex.match(value).hasMatch()) return {};
    value.truncate(7);
  }
  const auto color = QColor::fromString(value);
  return color.isValid() && color.alpha() == 255 ? color.name() : QString{};
}

QString resolve(const QString& account, const QString& collection, const QString& remote,
                const QStringList& overrides) {
  for (const auto& entry : overrides)
    if (entry.startsWith(collection + "=")) return entry.section('=', 1);
  if (!remote.isEmpty()) return remote;
  // HoloNight data hues, stable across scheme changes.
  static constexpr std::array palette{"#56d7ff", "#5ea2ff", "#9a8cff", "#f2c46b", "#ff718c", "#61d9a5"};
  auto digest = QCryptographicHash::hash((account + ":" + collection).toUtf8(), QCryptographicHash::Sha256);
  return QString::fromLatin1(palette.at(static_cast<unsigned char>(digest.front()) % palette.size()));
}

QString contrast(const QString& value, const QString& background) {
  const auto luminance = [](QColor c) {
    auto channel = [](double x) { return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4); };
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
  };
  const double bg = luminance(QColor::fromString(background));
  const auto base = QColor::fromString(value);
  const double target = bg > 0.179 ? 0 : 1;
  auto color = base;
  for (int i = 1; i <= 20; ++i) {
    const double fg = luminance(color);
    if ((std::max(bg, fg) + 0.05) >= 3 * (std::min(bg, fg) + 0.05)) break;
    auto mix = [&](double x) { return std::lerp(x, target, i / 20.0); };
    color = QColor::fromRgbF(mix(base.redF()), mix(base.greenF()), mix(base.blueF()));
  }
  return color.name();
}
}  // namespace CalendarColors

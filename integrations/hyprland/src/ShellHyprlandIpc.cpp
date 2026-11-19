#include "ShellHyprlandIpc.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QLoggingCategory>

#include <cmath>
#include <limits>

Q_LOGGING_CATEGORY(lcShellHyprlandIpc, "holonight.hyprland.ipc")

std::optional<ShellHyprlandKeyboardLayout> parseShellHyprlandKeyboardLayoutEvent(const QByteArray& line) {
  constexpr QByteArrayView kPrefix{"activelayout>>"};
  if (!line.startsWith(kPrefix)) {
    return std::nullopt;
  }

  const QByteArray payload = line.sliced(kPrefix.size());
  const qsizetype comma = payload.indexOf(',');
  if (comma < 0) {
    return std::nullopt;
  }

  return ShellHyprlandKeyboardLayout{
      .keyboard_name = QString::fromUtf8(payload.left(comma)),
      .layout_name = QString::fromUtf8(payload.sliced(comma + 1)),
  };
}

std::optional<QString> parseShellHyprlandKeyboardLayoutDevicesJson(const QByteArray& response) {
  const QJsonDocument doc = QJsonDocument::fromJson(response);
  if (!doc.isObject()) {
    qCWarning(lcShellHyprlandIpc) << "parseShellHyprlandKeyboardLayoutDevicesJson: expected JSON object";
    return std::nullopt;
  }

  const QJsonArray keyboards = doc.object().value(QStringLiteral("keyboards")).toArray();
  QString first_layout;
  for (const auto& value : keyboards) {
    if (!value.isObject()) {
      continue;
    }

    const QJsonObject keyboard = value.toObject();
    QString layout = keyboard.value(QStringLiteral("active_keymap")).toString();
    if (layout.isEmpty()) {
      continue;
    }
    if (first_layout.isEmpty()) {
      first_layout = layout;
    }
    if (keyboard.value(QStringLiteral("main")).toBool(false)) {
      return layout;
    }
  }

  if (!first_layout.isEmpty()) {
    return first_layout;
  }
  return std::nullopt;
}

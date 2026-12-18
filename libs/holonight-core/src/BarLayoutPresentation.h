#pragma once

#include "ConfigService.h"

#include <QtQml/qqmlregistration.h>

class BarLayoutPresentation final : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(QStringList order READ order NOTIFY changed)
  Q_PROPERTY(QString fillWidth READ fillWidth NOTIFY changed)
  Q_PROPERTY(QStringList disabled READ disabled NOTIFY changed)

 public:
  explicit BarLayoutPresentation(ConfigService* config = nullptr) : QObject(config) {
    if (config) {
      layout_ = config->bar();
      connect(config, &ConfigService::barChanged, this, [this, config] {
        layout_ = config->bar();
        emit changed();
      });
    }
  }
  [[nodiscard]] QStringList order() const { return layout_.order; }
  [[nodiscard]] QString fillWidth() const { return layout_.fill_width; }
  [[nodiscard]] QStringList disabled() const { return layout_.disabled; }

 signals:
  void changed();

 private:
  HoloNight::ShellConfig::BarLayoutConfig layout_;
};

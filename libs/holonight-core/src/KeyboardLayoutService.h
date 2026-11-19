#pragma once
#include "KeyboardLayoutProvider.h"

#include <QtQml/qqml.h>

#include <memory>

class KeyboardLayoutService : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool available READ available NOTIFY layoutCodeChanged)
  Q_PROPERTY(QString layoutCode READ layoutCode NOTIFY layoutCodeChanged)
  Q_PROPERTY(QString layoutName READ layoutName NOTIFY layoutNameChanged)
 public:
  explicit KeyboardLayoutService(QObject* parent = nullptr);
  explicit KeyboardLayoutService(std::unique_ptr<KeyboardLayoutProvider> provider, QObject* parent = nullptr);
  void start();
  [[nodiscard]] bool available() const { return !layoutCode().isEmpty(); }
  [[nodiscard]] QString layoutCode() const { return layout_code_; }
  [[nodiscard]] QString layoutName() const { return layout_name_; }
 Q_SIGNALS:
  void layoutCodeChanged();
  void layoutNameChanged();
  void layoutChanged();

 private:
  void updateLayout();

  std::unique_ptr<KeyboardLayoutProvider> provider_;
  QString layout_name_;
  QString layout_code_;
};

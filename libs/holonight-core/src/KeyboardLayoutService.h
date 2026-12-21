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
  Q_PROPERTY(QVariantList layouts READ layouts NOTIFY layoutsChanged)
  Q_PROPERTY(int activeIndex READ activeIndex NOTIFY layoutsChanged)
  Q_PROPERTY(bool canSwitch READ canSwitch NOTIFY layoutsChanged)
  Q_PROPERTY(bool pending READ pending NOTIFY operationChanged)
  Q_PROPERTY(QString error READ error NOTIFY operationChanged)
 public:
  [[nodiscard]] QVariantList layouts() const;
  [[nodiscard]] int activeIndex() const;
  [[nodiscard]] bool canSwitch() const { return switcher_ && switcher_->canSwitch(); }
  [[nodiscard]] bool pending() const { return pending_; }
  [[nodiscard]] QString error() const { return error_; }
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void selectLayout(int index);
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
  void layoutsChanged();
  void operationChanged();
  void selectionSucceeded();

 private:
  void updateLayout();

  std::unique_ptr<KeyboardLayoutProvider> provider_;
  SwitchableKeyboardLayoutProvider* switcher_{nullptr};
  bool pending_{false};
  QString error_;
  QString layout_name_;
  QString layout_code_;
};

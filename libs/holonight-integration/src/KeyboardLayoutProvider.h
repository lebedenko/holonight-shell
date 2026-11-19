#pragma once
#include <QObject>
#include <QString>

QString keyboardLayoutCode(const QString& layout_name);

class KeyboardLayoutProvider : public QObject {
  Q_OBJECT
 public:
  using QObject::QObject;
  virtual void start() = 0;
  [[nodiscard]] virtual QString layoutCode() const = 0;
  [[nodiscard]] virtual QString layoutName() const = 0;
 Q_SIGNALS:
  void layoutCodeChanged();
  void layoutNameChanged();
};

class NamedKeyboardLayoutProvider : public KeyboardLayoutProvider {
 public:
  using KeyboardLayoutProvider::KeyboardLayoutProvider;
  [[nodiscard]] QString layoutCode() const override { return keyboardLayoutCode(layout_name_); }
  [[nodiscard]] QString layoutName() const override { return layout_name_; }

 protected:
  void setLayoutName(const QString& name);

 private:
  QString layout_name_;
};

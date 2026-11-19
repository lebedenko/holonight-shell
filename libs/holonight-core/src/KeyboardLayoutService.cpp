#include "KeyboardLayoutService.h"
KeyboardLayoutService::KeyboardLayoutService(QObject* parent) : KeyboardLayoutService({}, parent) {}
KeyboardLayoutService::KeyboardLayoutService(std::unique_ptr<KeyboardLayoutProvider> provider, QObject* parent)
    : QObject(parent), provider_(std::move(provider)) {
  if (provider_) {
    connect(provider_.get(), &KeyboardLayoutProvider::layoutNameChanged, this, &KeyboardLayoutService::updateLayout);
    updateLayout();
  }
}
void KeyboardLayoutService::start() {
  if (provider_) {
    provider_->start();
  }
}

void KeyboardLayoutService::updateLayout() {
  const QString name = provider_->layoutName();
  if (layout_name_ == name) {
    return;
  }

  const QString code = keyboardLayoutCode(name);
  const bool code_changed = code != layout_code_;
  layout_name_ = name;
  layout_code_ = code;
  emit layoutNameChanged();
  if (code_changed) {
    emit layoutCodeChanged();
  }
  emit layoutChanged();
}

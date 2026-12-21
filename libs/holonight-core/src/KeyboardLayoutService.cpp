#include "KeyboardLayoutService.h"
KeyboardLayoutService::KeyboardLayoutService(QObject* parent) : KeyboardLayoutService({}, parent) {}
KeyboardLayoutService::KeyboardLayoutService(std::unique_ptr<KeyboardLayoutProvider> provider, QObject* parent)
    : QObject(parent), provider_(std::move(provider)) {
  if (provider_) {
    connect(provider_.get(), &KeyboardLayoutProvider::layoutNameChanged, this, &KeyboardLayoutService::updateLayout);
    switcher_ = qobject_cast<SwitchableKeyboardLayoutProvider*>(provider_.get());
    if (switcher_) {
      connect(switcher_, &SwitchableKeyboardLayoutProvider::layoutsChanged, this,
              &KeyboardLayoutService::layoutsChanged);
      connect(switcher_, &SwitchableKeyboardLayoutProvider::selectionFinished, this, [this](const QString& error) {
        pending_ = false;
        error_ = error;
        emit operationChanged();
        if (error.isEmpty()) emit selectionSucceeded();
      });
    }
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
  if (!switcher_) emit layoutsChanged();
  emit layoutChanged();
}

QVariantList KeyboardLayoutService::layouts() const {
  QVariantList result;
  QStringList names = switcher_ ? switcher_->layouts() : QStringList{};
  if (names.empty() && available()) names.append(layout_name_);
  for (const auto& name : names) {
    result.append(QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("code"), keyboardLayoutCode(name)}});
  }
  return result;
}

int KeyboardLayoutService::activeIndex() const {
  if (switcher_ && !switcher_->layouts().empty()) return switcher_->activeIndex();
  return available() ? 0 : -1;
}

void KeyboardLayoutService::refresh() {
  if (!switcher_ || pending_) return;
  error_.clear();
  emit operationChanged();
  switcher_->refresh();
}

void KeyboardLayoutService::selectLayout(int index) {
  if (pending_ || !canSwitch() || index < 0 || index >= switcher_->layouts().size()) return;
  pending_ = true;
  error_.clear();
  emit operationChanged();
  switcher_->selectLayout(index);
}

#include "KeyboardLayoutChannelSource.h"

#include "KeyboardLayoutService.h"

KeyboardLayoutChannelSource::KeyboardLayoutChannelSource(KeyboardLayoutService* service, QObject* parent)
    : OsdChannelSource(parent), service_(service) {
  if (service_ == nullptr) {
    return;
  }

  available_ = service_->available();
  connect(service_, &KeyboardLayoutService::layoutChanged, this, [this] {
    if (available_ != service_->available()) {
      available_ = service_->available();
      emit availableChanged(available_);
    }
    emitCurrentState();
  });
}

void KeyboardLayoutChannelSource::emitCurrentState() {
  if (!available_) {
    return;
  }
  emit eventObserved(OsdSelectionEvent{
      .channel = channel(), .short_label = service_->layoutCode(), .full_label = service_->layoutName()});
}

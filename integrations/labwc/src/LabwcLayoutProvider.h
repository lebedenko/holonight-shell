#pragma once

#include "KeyboardLayoutProvider.h"

#include <memory>

class KeyboardLayout;

class LabwcLayoutProvider final : public SwitchableKeyboardLayoutProvider {
 public:
  LabwcLayoutProvider();
  LabwcLayoutProvider(const LabwcLayoutProvider&) = delete;
  LabwcLayoutProvider& operator=(const LabwcLayoutProvider&) = delete;
  LabwcLayoutProvider(LabwcLayoutProvider&&) = delete;
  LabwcLayoutProvider& operator=(LabwcLayoutProvider&&) = delete;
  ~LabwcLayoutProvider() override;
  void start() override;
  QStringList layouts() const override { return layouts_; }
  int activeIndex() const override { return active_index_; }
  bool canSwitch() const override;
  void refresh() override {}
  void selectLayout(int index) override;

 private:
  void publish(const QStringList& names, int active);
  KeyboardLayout* controls_{nullptr};
  QStringList layouts_;
  int active_index_{-1};
  class Connection;
  std::unique_ptr<Connection> connection_;
};

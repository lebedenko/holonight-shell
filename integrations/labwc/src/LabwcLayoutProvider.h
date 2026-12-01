#pragma once

#include "KeyboardLayoutProvider.h"

#include <memory>

class LabwcLayoutProvider final : public NamedKeyboardLayoutProvider {
 public:
  LabwcLayoutProvider();
  LabwcLayoutProvider(const LabwcLayoutProvider&) = delete;
  LabwcLayoutProvider& operator=(const LabwcLayoutProvider&) = delete;
  LabwcLayoutProvider(LabwcLayoutProvider&&) = delete;
  LabwcLayoutProvider& operator=(LabwcLayoutProvider&&) = delete;
  ~LabwcLayoutProvider() override;
  void start() override;

 private:
  class Connection;
  std::unique_ptr<Connection> connection_;
};

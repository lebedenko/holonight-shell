#pragma once

#include "KeyboardLayoutProvider.h"

#include <memory>

class LabwcLayoutProvider final : public NamedKeyboardLayoutProvider {
 public:
  LabwcLayoutProvider();
  ~LabwcLayoutProvider() override;
  void start() override;

 private:
  class Connection;
  std::unique_ptr<Connection> connection_;
};

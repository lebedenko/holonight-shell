#pragma once

#include <QString>

#include <functional>

// ShellApplication supplies these hooks. Standalone managers can still use their local lifecycle.
struct SurfaceRequest {
  std::function<bool(const QString& trigger, const QString& output, bool toggle)> begin;
  std::function<void()> finished;

  [[nodiscard]] bool open(const QString& trigger, const QString& output, bool toggle = false) const {
    return !begin || begin(trigger, output, toggle);
  }

  void finish() const {
    if (finished) {
      finished();
    }
  }
};

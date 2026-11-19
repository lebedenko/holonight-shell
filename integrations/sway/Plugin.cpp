#include "IntegrationPlugin.h"
#include "SwaySessionBackend.h"

#include <holonight_system/compositor/CompositorFactory.h>
#include <holonight_system/compositor/SwayInputObserver.h>

namespace {
class SwayLayoutProvider final : public NamedKeyboardLayoutProvider {
 public:
  SwayLayoutProvider() {
    connect(&observer_, &HoloNight::System::SwayInputObserver::layoutNameChanged, this,
            [this] { setLayoutName(observer_.layoutName()); });
  }

  void start() override { observer_.start(); }

 private:
  HoloNight::System::SwayInputObserver observer_;
};
}  // namespace

class Plugin final : public QObject, public IntegrationPlugin {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID HolonightIntegration_iid FILE "metadata.json")
  Q_INTERFACES(IntegrationPlugin)
 public:
  std::unique_ptr<KeyboardLayoutProvider> createKeyboard() override { return std::make_unique<SwayLayoutProvider>(); }
  std::unique_ptr<CompositorBackend> createCompositor() override {
    return createCompositorBackend(QStringLiteral("sway"));
  }
  std::unique_ptr<SessionBackend> createSession(const ProcessEnvironment* env, CommandRunner* runner) override {
    return std::make_unique<SwaySessionBackend>(env, runner);
  }
};
#include "Plugin.moc"

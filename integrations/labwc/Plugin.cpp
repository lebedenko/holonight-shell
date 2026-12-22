#include "IntegrationPlugin.h"
#include "LabwcConfigWatcher.h"
#include "LabwcLayoutProvider.h"
#include "LabwcSessionBackend.h"

#include <QDir>

#include <holonight_system/compositor/CompositorFactory.h>

class Plugin final : public QObject, public IntegrationPlugin {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID HolonightIntegration_iid FILE "metadata.json")
  Q_INTERFACES(IntegrationPlugin)
 public:
  [[nodiscard]] WindowPresentationPolicy windowPresentationPolicy() const override {
    return WindowPresentationPolicy::TaskManagement;
  }
  std::unique_ptr<KeyboardLayoutProvider> createKeyboard() override { return std::make_unique<LabwcLayoutProvider>(); }
  std::unique_ptr<CompositorBackend> createCompositor() override {
    if (!watcher_ && QDir::isAbsolutePath(qEnvironmentVariable("HOLONIGHT_LABWC_EFFECTIVE_CONFIG")) &&
        !qEnvironmentVariableIsEmpty("HOLONIGHT_LABWC_CONFIG_DIR")) {
      watcher_ = std::make_unique<LabwcConfigWatcher>(nullptr);
    }
    return createCompositorBackend(QStringLiteral("labwc"));
  }
  std::unique_ptr<SessionBackend> createSession(const ProcessEnvironment* env, CommandRunner* runner) override {
    return std::make_unique<LabwcSessionBackend>(env, runner);
  }

 private:
  std::unique_ptr<LabwcConfigWatcher> watcher_;
};
#include "Plugin.moc"

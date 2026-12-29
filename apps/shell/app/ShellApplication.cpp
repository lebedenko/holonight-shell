#include "ShellApplication.h"

#include "ActivityGateManager.h"
#include "AiChatService.h"
#include "AppearanceService.h"
#include "AudioChannelSource.h"
#include "AudioService.h"
#include "BackgroundManager.h"
#include "BarLayoutPresentation.h"
#include "BatteryService.h"
#include "BluetoothService.h"
#include "BrightnessChannelSource.h"
#include "BrightnessService.h"
#include "CalendarService.h"
#include "ClipboardHistory.h"
#include "CompositorService.h"
#include "ConfigService.h"
#include "ControlServer.h"
#include "HeadsetService.h"
#include "IdleService.h"
#include "IntegrationLoader.h"
#include "KeyboardLayoutChannelSource.h"
#include "KeyboardLayoutService.h"
#include "LauncherService.h"
#include "LauncherSurface.h"
#include "LayerShellManager.h"
#include "LidStateMonitor.h"
#include "LowBatteryMonitor.h"
#include "MimeService.h"
#include "MprisArtworkCache.h"
#include "MprisService.h"
#include "MprisWidgetManager.h"
#include "NetworkService.h"
#include "NotificationManager.h"
#include "NotificationRuleModel.h"
#include "NotificationRuleStore.h"
#include "NotificationServer.h"
#include "NotificationService.h"
#include "NotificationSettings.h"
#include "OsdController.h"
#include "OsdSurface.h"
#include "OverviewThumbnails.h"
#include "PackageUpdatesService.h"
#include "PortalService.h"
#include "StorageService.h"
#include "WindowCatalog.h"
#include "WindowPresentation.h"
#include "WindowSurface.h"
#include "WorkspacePresentation.h"

using namespace HoloNight::ShellConfig;
#include "PowerProfilesService.h"
#include "RecentAppsTracker.h"
#include "ResourceMonitorService.h"
#include "ScreenSaverAdaptor.h"
#include "SessionIntegrationService.h"
#include "SessionOverlaySurface.h"
#include "SessionService.h"
#include "SettingsNavigationService.h"
#include "ShellRuntime.h"
#include "SidebarManager.h"
#include "StatusPopupSurface.h"
#include "SurfaceRequest.h"
#include "SuspendInhibitorService.h"
#include "SystemInfoService.h"
#include "TooltipSurface.h"
#include "TrayMenuSurface.h"
#include "TrayModel.h"
#include "TrayWatcher.h"
#include "WeatherIconBridge.h"
#include "WeatherService.h"
#include "WidgetManager.h"
#include "WindowActivationServer.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QMouseEvent>
#include <QPointer>
#include <QQuickView>
#include <QScreen>
#include <QSet>
#include <QTimer>
#include <QtGui/qguiapplication_platform.h>
#include <QtQml/qqml.h>
#include <QtQml/qqmlengine.h>
#include <QtWaylandClient/QWaylandClientExtension>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <holonight/wayland/layershellcontext.h>
#include <holonight_system/compositor/OutputArrangement.h>
#include <utility>
#include <wayland-client-core.h>

Q_LOGGING_CATEGORY(lcWidgetCoord, "holonight.widgets")

namespace {

// Monitor-filters of earlier widgets that share this widget's position. An earlier widget blocks this
// one on a monitor it targets (empty filter = all monitors), so this widget is dropped there.
QList<QStringList> blockersForWidget(const QList<WidgetDefinition>& defs, qsizetype index) {
  QList<QStringList> blockers;
  for (qsizetype j = 0; j < index; ++j) {
    if (defs.at(j).position == defs.at(index).position) {
      blockers.append(defs.at(j).monitors);
    }
  }
  return blockers;
}

// Warn once per configured monitor name that is not currently connected (REQ-F-011). The name is still
// honored: WidgetManager::shouldCreateSurface matches it live, so the widget appears on hotplug.
void warnUnknownMonitors(const WidgetDefinition& def, const QSet<QString>& connected, QSet<QString>& warned) {
  for (const QString& name : def.monitors) {
    if (!connected.contains(name) && !warned.contains(name)) {
      warned.insert(name);
      qCWarning(lcWidgetCoord) << "Configured widget monitor" << name
                               << "is not currently connected; the widget will appear if it is plugged in";
    }
  }
}

}  // namespace

class ShellFrameProfiler : public QObject {
 public:
  using Clock = std::chrono::steady_clock;

  ShellFrameProfiler(int seconds, QObject* parent)
      : QObject(parent), start_(Clock::now()), deadline_(start_ + std::chrono::seconds(seconds)) {
    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &ShellFrameProfiler::report);
    scheduleReport();
  }

  void watch(PerMonitorLayerManager* manager, const QString& name) {
    connect(manager, &PerMonitorLayerManager::surfaceCreated, this,
            [this, name](QQuickView* view, const QString& output) {
              auto counter = std::make_shared<std::atomic<quint64>>(0);
              const auto connection = connect(
                  view, &QQuickWindow::frameSwapped, this,
                  [counter, deadline = deadline_] {
                    if (Clock::now() < deadline) {
                      counter->fetch_add(1, std::memory_order_relaxed);
                    }
                  },
                  Qt::DirectConnection);
              surfaces_.push_back({.view = view,
                                   .name = name,
                                   .output = output,
                                   .id = next_id_++,
                                   .count = std::move(counter),
                                   .connection = connection});
            });
  }

 private:
  struct Surface {
    QPointer<QQuickView> view;
    QString name;
    QString output;
    quint64 id;
    std::shared_ptr<std::atomic<quint64>> count;
    QMetaObject::Connection connection;
  };

  void scheduleReport() {
    const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(deadline_ - Clock::now());
    timer_.start(std::clamp(remaining, std::chrono::milliseconds(0), std::chrono::milliseconds(10000)));
  }

  void report() {
    const auto now = Clock::now();
    const bool finished = now >= deadline_;
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::min(now, deadline_) - start_);
    for (const auto& surface : surfaces_) {
      qInfo() << "Shell frame profile" << "surface" << surface.name << "output" << surface.output << "id" << surface.id
              << "elapsed_ms" << elapsed.count() << "frames_total" << surface.count->load(std::memory_order_relaxed);
      if (finished) {
        disconnect(surface.connection);
      }
    }
    if (finished) {
      qInfo() << "Shell frame profile finished" << "elapsed_ms" << elapsed.count();
    }
    // The application logger writes info messages to stdout, which can be buffered when redirected to the journal.
    std::fflush(stdout);
    if (finished) {
      deleteLater();
      return;
    }
    std::erase_if(surfaces_, [](const Surface& surface) { return surface.view.isNull(); });
    scheduleReport();
  }

  Clock::time_point start_;
  Clock::time_point deadline_;
  QTimer timer_;
  quint64 next_id_ = 1;
  std::vector<Surface> surfaces_;
};

ShellApplication::ShellApplication(QObject* parent)
    : QObject(parent),
      activity_gate_manager_(new ActivityGateManager(this)),
      config_service_(new ConfigService(this)),
      calendar_service_(new CalendarService(this)),
      integration_(new IntegrationLoader(this)),
      compositor_(new CompositorService(integration_->createCompositor(), this)),
      workspace_presentation_(new WorkspacePresentation(
          compositor_, dynamic_cast<NumberedWorkspaceProvider*>(compositor_->backend()), this)),
      window_activation_server_(new WindowActivationServer(compositor_, this)),
      keyboard_layout_(new KeyboardLayoutService(
          (integration_->integration() != nullptr) ? integration_->integration()->createKeyboard() : nullptr, this)),
      ai_chat_service_(new AiChatService(this)),
      settings_navigation_service_(new SettingsNavigationService(this)),
      battery_(new BatteryService(this)),
      headset_(new HeadsetService(this)),
      audio_(new AudioService(this)),
      storage_(new StorageService(this)),
      package_updates_(new PackageUpdatesService(this)),
      bluetooth_(new BluetoothService(this)),
      network_(new NetworkService(this)),
      power_profiles_(new PowerProfilesService(this)),
      session_(new SessionService(integration_->integration(), this)),
      system_info_(new SystemInfoService(config_service_, this)),
      appearance_(new AppearanceService(this)),
      weather_(new WeatherService(config_service_, this)),
      mpris_(new MprisService(this)),
      // Constructed here (well before rebuildWidgets() ever runs, per DESIGN.md §2.7/T-032) —
      // no async dependency, and rebuildWidgets() only needs a raw pointer into it.
      mpris_artwork_cache_(std::make_unique<MprisArtworkCache>()),
      recent_apps_tracker_(new RecentAppsTracker(this)),
      clipboard_(new ClipboardHistory(this)),
      launcher_(new LauncherService(DesktopEntryScanner(), std::make_unique<ProcessLauncherBackend>(), {},
                                    recent_apps_tracker_, this)),
      status_popup_surface_(new StatusPopupSurface(this)),
      launcher_surface_(new LauncherSurface(this)),
      tooltip_surface_(new TooltipSurface(this)),
      tray_menu_surface_(new TrayMenuSurface(this)),
      tray_model_(new TrayModel(config_service_, this)),
      tray_watcher_(new TrayWatcher(tray_model_, this)),
      notification_rule_model_(new NotificationRuleModel(new NotificationRuleStore(this), this)),
      notification_service_(new NotificationService(config_service_, compositor_, notification_rule_model_, this)),
      notification_server_(new NotificationServer(notification_service_, this)),
      notification_manager_(new NotificationManager(notification_service_, this)),
      brightness_service_(new BrightnessService(this)),
      // The three channel sources are created here rather than kept as members: nothing outside the
      // controller ever addresses one, and parenting them to `this` (not to the controller) matches
      // what OsdController documents about their lifetime -- sources outlive it (REQ-C-001/F-025).
      // The empty NowFn is the controller's documented "use the real clock" argument; it is only
      // spelled out because `parent` follows it.
      osd_controller_(new OsdController(
          {
              new AudioChannelSource(audio_, this),
              new BrightnessChannelSource(brightness_service_, this),
              new KeyboardLayoutChannelSource(keyboard_layout_, this),
          },
          {}, this)),
      osd_surface_(new OsdSurface(this)),
      idle_service_(new IdleService(notification_service_, this)),
      session_integration_service_(new SessionIntegrationService(this)),
      mime_service_(new MimeService(DesktopEntryScanner::defaultApplicationDirs(), this)),
      portal_service_(new PortalService(this)),
      suspend_inhibitor_service_(new SuspendInhibitorService(this)),
      screen_saver_adaptor_(new ScreenSaverAdaptor(idle_service_, this)),
      control_server_(new ControlServer(this)) {
  coordinateSurface(
      status_popup_surface_->request, [this] { status_popup_surface_->hide(); },
      [this] { status_popup_surface_->hide(); });
  coordinateSurface(
      launcher_surface_->request, [this] { launcher_surface_->hide(); }, [this] { launcher_surface_->retire(); },
      [this] { return launcher_surface_->closing(); });
  coordinateSurface(
      tray_menu_surface_->request, [this] { tray_menu_surface_->hide(); }, [this] { tray_menu_surface_->hide(); });
  auto* context = Holonight::Wayland::LayerShellContext::instance();
  connect(context, &Holonight::Wayland::LayerShellContext::availabilityChanged, this, [this, context] {
    if (!context->isAvailable()) {
      retireInteractiveSurface();
    }
  });
  connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen* screen) {
    if (interactive_surface_.owner && interactive_surface_.output == screen->name()) {
      retireInteractiveSurface();
    }
  });
  session_integration_service_->setExpectedCursorTheme(appearance_->cursorTheme());
  connect(appearance_, &AppearanceService::cursorThemeChanged, this,
          [this] { session_integration_service_->setExpectedCursorTheme(appearance_->cursorTheme()); });
}

ShellApplication::~ShellApplication() = default;

void ShellApplication::setupOverviewThumbnails(OverviewThumbnails* thumbnails, WindowSurface* window_surface) {
  window_surface->setOverviewEngineSetup([thumbnails](QQmlEngine& engine) { thumbnails->decorateEngine(engine); });
  const auto update = [this, thumbnails, window_surface] {
    using Backend = OverviewThumbnails::Backend;
    const auto& snapshot = compositor_->snapshot();
    const bool active = window_surface->visible() && window_surface->workspaceOverview() &&
                        !idle_service_->sessionLocked() && snapshot.capabilities.window_workspace_membership;
    workspace_presentation_->setLayoutSubscribed(active);
    if (!active) {
      thumbnails->stop();
      return;
    }
    const auto name = integration_->backendName();
    const bool hyprland = name == QLatin1String("hyprland");
    const bool desktop = name == QLatin1String("labwc");
    const auto resolve = [this, hyprland, desktop](const QString& id) {
      const auto& catalog = compositor_->windowCatalog();
      const auto* window = catalog.find(id);
      if (!window) {
        return QString{};
      }
      if (desktop) {
        const auto& workspaces = compositor_->snapshot().workspaces;
        if (!window->workspace_id ||
            std::ranges::find(workspaces, *window->workspace_id, &CompositorWorkspace::id) == workspaces.end()) {
          return QString{};
        }
      }
      return hyprland ? id : catalog.captureIdentifier(id);
    };
    if ((hyprland || name == QLatin1String("sway") || desktop) &&
        std::ranges::any_of(snapshot.windows, [&](const auto& window) { return !resolve(window.id).isEmpty(); })) {
      thumbnails->reconcile(hyprland ? Backend::Hyprland : Backend::ForeignIdentifier, resolve);
    } else {
      thumbnails->stop();
    }
  };
  connect(window_surface, &WindowSurface::changed, thumbnails, update);
  connect(compositor_, &CompositorService::revisionChanged, thumbnails, update);
  connect(window_surface, &WindowSurface::dismissed, thumbnails, [this, thumbnails] {
    workspace_presentation_->setLayoutSubscribed(false);
    thumbnails->stop();
  });
  connect(idle_service_, &IdleService::sessionLockedChanged, window_surface, [this, thumbnails, window_surface] {
    if (idle_service_->sessionLocked() && window_surface->workspaceOverview()) {
      workspace_presentation_->setLayoutSubscribed(false);
      thumbnails->stop();
      window_surface->hide();
    }
  });
}

void ShellApplication::registerQmlTypes() {
  if (registered_) {
    return;
  }

  auto reg = [](auto* obj, const char* name) {
    using T = std::remove_pointer_t<decltype(obj)>;
    QQmlEngine::setObjectOwnership(obj, QQmlEngine::CppOwnership);
    qmlRegisterSingletonType<T>("HolonightShell", 1, 0, name,
                                [obj](QQmlEngine*, QJSEngine*) -> QObject* { return obj; });
  };

  reg(brightness_service_, "BrightnessService");
  reg(session_integration_service_, "SessionIntegrationService");
  reg(mime_service_, "MimeService");
  reg(portal_service_, "PortalService");
  reg(calendar_service_, "CalendarService");
  reg(compositor_, "CompositorService");
  auto* windows = new WindowPresentation(
      compositor_,
      (integration_->integration() != nullptr) &&
          integration_->integration()->windowPresentationPolicy() == WindowPresentationPolicy::TaskManagement,
      this);
  reg(windows, "WindowPresentation");
  reg(new BarLayoutPresentation(config_service_, integration_->backendName()), "BarLayoutPresentation");
  const auto configure_windows = [this, windows] {
    const auto& cfg = config_service_->taskbar();
    windows->configure(cfg.enabled, cfg.grouped, cfg.overview_access, cfg.desktop_menu);
  };
  configure_windows();
  connect(config_service_, &ConfigService::taskbarChanged, this, configure_windows);
  window_surface_ = new WindowSurface(this);
  auto* window_surface = window_surface_;
  coordinateSurface(
      window_surface->request, [window_surface] { window_surface->hide(); },
      [window_surface] { window_surface->hide(); });
  reg(window_surface, "WindowSurface");
  auto* thumbnails = new OverviewThumbnails(this);
  reg(thumbnails, "OverviewThumbnails");
  setupOverviewThumbnails(thumbnails, window_surface);
  connect(window_surface, &WindowSurface::opened, windows, [windows, window_surface] {
    if (!window_surface->workspaceOverview()) {
      windows->beginOverview();
    }
  });
  connect(window_surface, &WindowSurface::dismissed, windows, &WindowPresentation::endOverview);
  // Qt only knows the last pointer position over our own surfaces. Ask the
  // compositor at shortcut time, keeping the focused-output fallback elsewhere.
  auto* outputs = OutputArrangement::create(this);
  const auto pointer_shortcut = [this, outputs](auto signal, auto toggle) {
    connect(control_server_, signal, this, [this, outputs, toggle] {
      if (!outputs || !outputs->available()) {
        toggle(resolveOsdMonitor());
        return;
      }
      outputs->requestPointerOutput([this, toggle](const QString& connector) {
        if (idle_service_->sessionLocked()) return;
        const bool present = std::ranges::any_of(QGuiApplication::screens(),
                                                 [&](const QScreen* screen) { return screen->name() == connector; });
        toggle(present ? connector : resolveOsdMonitor());
      });
    });
  };
  pointer_shortcut(&ControlServer::toggleLauncherRequested,
                   [this](const QString& monitor) { launcher_surface_->toggle(monitor); });
  pointer_shortcut(&ControlServer::toggleWorkspaceOverviewRequested, [this, window_surface](const QString& monitor) {
    if (workspace_presentation_->overviewAvailable() && !idle_service_->sessionLocked()) {
      window_surface->toggleWorkspaceOverview(monitor);
    }
  });
  connect(workspace_presentation_, &WorkspacePresentation::revisionChanged, window_surface, [this, window_surface] {
    if (window_surface->visible() && window_surface->workspaceOverview() &&
        !workspace_presentation_->overviewAvailable()) {
      window_surface->hide();
    }
  });
  pointer_shortcut(&ControlServer::toggleWindowOverviewRequested, [windows, window_surface](const QString& monitor) {
    if (windows->overviewAccess()) {
      window_surface->toggle(monitor);
    }
  });
  reg(workspace_presentation_, "WorkspacePresentation");
  reg(integration_, "IntegrationLoader");
  reg(keyboard_layout_, "KeyboardLayoutService");
  reg(battery_, "BatteryService");
  reg(headset_, "HeadsetService");
  reg(audio_, "AudioService");
  reg(storage_, "StorageService");
  reg(package_updates_, "PackageUpdatesService");
  reg(bluetooth_, "BluetoothService");
  reg(settings_navigation_service_, "SettingsNavigationService");
  shell_runtime_ = new ShellRuntime(this);
  reg(shell_runtime_, "ShellRuntime");
  reg(new ResourceMonitorService(this), "ResourceMonitorService");
  reg(network_, "NetworkService");
  reg(power_profiles_, "PowerProfilesService");
  reg(session_, "SessionService");
  reg(system_info_, "SystemInfoService");
  reg(appearance_, "AppearanceService");
  reg(weather_, "WeatherService");
  reg(mpris_, "MprisService");
  reg(launcher_, "LauncherService");
  reg(clipboard_, "ClipboardHistory");
  reg(recent_apps_tracker_, "RecentAppsTracker");
  reg(status_popup_surface_, "StatusPopupSurface");
  reg(launcher_surface_, "LauncherSurface");
  reg(tooltip_surface_, "TooltipSurface");
  reg(tray_menu_surface_, "TrayMenuSurface");
  reg(tray_model_, "TrayModel");
  reg(notification_service_, "NotificationService");
  reg(notification_rule_model_, "NotificationRuleModel");
  reg(idle_service_, "IdleService");
  reg(suspend_inhibitor_service_, "SuspendInhibitorService");
  reg(osd_controller_, "OsdController");
  // OsdView.qml calls back into this one when its exit animation ends; the controller is registered
  // alongside it so a QML console session can reach setSuppressed()/setChannelEnabled() too.
  reg(osd_surface_, "OsdSurface");

  qmlRegisterSingletonType<WeatherIconBridge>(
      "HolonightShell", 1, 0, "WeatherIconBridge",
      [](QQmlEngine* engine, QJSEngine*) -> QObject* { return new WeatherIconBridge(engine); });

  registered_ = true;
}

void ShellApplication::startServices() {
  if (services_started_) {
    return;
  }

  package_updates_->start();

  tray_model_->setMenuSurface(tray_menu_surface_);
  workspace_presentation_->setWorkspaceDisplayCount(config_service_->barWorkspaces().count);
  connect(config_service_, &ConfigService::barWorkspacesChanged, this,
          [this] { workspace_presentation_->setWorkspaceDisplayCount(config_service_->barWorkspaces().count); });
  connect(compositor_, &CompositorService::revisionChanged, this, [this] {
    QSet<QPair<QString, QString>> visible_workspaces;
    for (const auto& workspace : compositor_->snapshot().workspaces) {
      if (!workspace.active) {
        continue;
      }
      if (workspace.outputs.isEmpty()) {
        visible_workspaces.insert({{}, workspace.id});
      }
      for (const auto& output : workspace.outputs) {
        visible_workspaces.insert({output, workspace.id});
      }
    }
    if (!visible_workspaces_.isEmpty() && visible_workspaces_ != visible_workspaces) {
      closeTransientOverlays();
    }
    visible_workspaces_ = std::move(visible_workspaces);
  });

  compositor_->start();
  if (!QDBusConnection::sessionBus().registerObject(
          "/org/holonight/Shell/NotificationSettings1",
          new NotificationSettings(notification_rule_model_, notification_service_),
          QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals)) {
    qWarning() << "Failed to export notification settings";
  }
  (void)window_activation_server_->start();
  keyboard_layout_->start();
  battery_->start();
  audio_->start();
  network_->start();
  power_profiles_->start();
  weather_->start();
  connect(launcher_, &LauncherService::notificationCatalogReady, notification_rule_model_,
          &NotificationRuleModel::applyCatalog);
  launcher_->start();
  clipboard_->start();
  launcher_surface_->setEngineDecorator([this](QQmlEngine& engine) { clipboard_->decorateEngine(engine); });
  connect(launcher_, &LauncherService::entriesUpdated, mime_service_, &MimeService::refreshAllRoles);
  session_integration_service_->setPostRebuildRefreshCallbacks([this] { mime_service_->refreshAllRoles(); },
                                                               [this] { launcher_->reload(); });
  tray_watcher_->start();
  notification_server_->start();
  if (notification_server_->conflictDetected()) {
    notification_service_->setDaemonConflict(notification_server_->conflictOwner());
  }
  connectSessionFailureNotifications();
  connectNotificationRuleFailureNotifications();
  screen_saver_adaptor_->registerService();
  connect(idle_service_, &IdleService::idleChanged, screen_saver_adaptor_, &ScreenSaverAdaptor::onIdleChanged);
  connect(idle_service_, &IdleService::idleChanged, weather_, &WeatherService::onIdleChanged);
  connect(idle_service_, &IdleService::idleChanged, calendar_service_, &CalendarService::onIdleChanged);
  connect(control_server_, &ControlServer::toggleClipboardRequested, this,
          [this] { launcher_surface_->toggleClipboard(resolveOsdMonitor()); });
  connect(control_server_, &ControlServer::openSidebarRequested, this, [this](const QString& tab_id) {
    if (sidebar_manager_ != nullptr) {
      sidebar_manager_->open(resolveOsdMonitor(), shell_runtime_->sidebarTabIndexOrOverview(tab_id));
    }
  });
  connect(control_server_, &ControlServer::toggleSidebarRequested, this, [this](const QString& monitor_name) {
    if (sidebar_manager_ != nullptr) {
      sidebar_manager_->toggle(monitor_name);
    }
  });
  connect(control_server_, &ControlServer::toggleChatRequested, this, [this](const QString& monitor_name) {
    ai_chat_service_->togglePanel(monitor_name.isEmpty() ? resolveOsdMonitor() : monitor_name);
  });
  control_server_->start();

  // REQ-F-008/REQ-C-012: the controller decides *what* to show, this hop decides *where*. The
  // monitor is resolved at emit time so the surface follows focus; ensureSurface() no-ops when the
  // OSD is already on that output and rebuilds it when focus has moved.
  connect(osd_controller_, &OsdController::displayLevelEvent, this, [this](const OsdLevelEvent& event) {
    osd_surface_->ensureSurface(resolveOsdMonitor());
    osd_surface_->showLevel(event.channel, event.value, event.muted);
  });
  connect(osd_controller_, &OsdController::displaySelectionEvent, this, [this](const OsdSelectionEvent& event) {
    osd_surface_->ensureSurface(resolveOsdMonitor());
    osd_surface_->showSelection(event.channel, event.short_label, event.full_label);
  });
  // hide() only starts the exit animation; OsdView.qml calls back into OsdSurface to destroy the
  // surface once it finishes, so there is nothing to tear down here.
  connect(osd_controller_, &OsdController::hideRequested, osd_surface_, &OsdSurface::hide);

  // REQ-C-007. Both signals matter: `popupVisibleChanged` covers open/close, `activePopupChanged`
  // covers switching straight from one popup to another without an intervening hide.
  connect(status_popup_surface_, &StatusPopupSurface::popupVisibleChanged, this,
          &ShellApplication::updateAudioOsdSuppression);
  connect(status_popup_surface_, &StatusPopupSurface::activePopupChanged, this,
          &ShellApplication::updateAudioOsdSuppression);
  bluetooth_->setDiscoveryReleaseDelay(2000);
  bluetooth_->requestDefaultAgent();
  auto updateBluetooth = [this] {
    bluetooth_->setActive(status_popup_surface_->isPopupVisible() &&
                          status_popup_surface_->activePopupId() == QStringLiteral("bluetooth"));
  };
  connect(status_popup_surface_, &StatusPopupSurface::popupVisibleChanged, this, updateBluetooth);
  connect(status_popup_surface_, &StatusPopupSurface::activePopupChanged, this, updateBluetooth);
  connect(bluetooth_, &BluetoothService::pairingRequested, this, [this] {
    if (status_popup_surface_->isPopupVisible() &&
        status_popup_surface_->activePopupId() == QStringLiteral("bluetooth")) {
      return;
    }
    const auto monitor = resolveOsdMonitor();
    QScreen* screen = QGuiApplication::primaryScreen();
    for (auto* candidate : QGuiApplication::screens()) {
      if (candidate->name() == monitor) {
        screen = candidate;
      }
    }
    const auto geometry = screen ? screen->geometry() : QRect(0, 0, 800, 600);
    const auto anchor = bluetooth_->anchor(monitor).value_or(QPair<int, int>{geometry.x() + (geometry.width() / 2), 1});
    status_popup_surface_->show(QStringLiteral("bluetooth"), monitor, anchor.first, anchor.second);
  });
  // Brightness suppression is wired in startLayerSurfaces() instead because SidebarManager does
  // not exist until the layer-shell provider is ready.

  // REQ-C-005/C-010/C-011. Applied once up front so the OSD never runs on the struct defaults, then
  // re-applied on every reload; the setters are all idempotent, so re-pushing unchanged fields is free.
  applyOsdConfig();
  connect(config_service_, &ConfigService::osdConfigChanged, this, &ShellApplication::applyOsdConfig);

  low_battery_monitor_ = new LowBatteryMonitor(battery_, this);

  suspend_inhibitor_service_->start();

  lid_monitor_ = new LidStateMonitor(this);
  activity_gate_manager_->registerGate(calendar_service_);
  activity_gate_manager_->registerGate(weather_);
  activity_gate_manager_->registerGate(suspend_inhibitor_service_);
  connect(lid_monitor_, &LidStateMonitor::lidStateChanged, activity_gate_manager_,
          &ActivityGateManager::onLidStateChanged);
  lid_monitor_->start();

  services_started_ = true;
}

void ShellApplication::startShell() {
  if (shell_started_) {
    return;
  }

  if (!registered_ || !services_started_) {
    qCritical("ShellApplication: startShell() called before registerQmlTypes()/startServices(); ignoring");
    return;
  }

  bool valid_seconds = false;
  const int profile_seconds = qEnvironmentVariableIntValue("HOLONIGHT_SHELL_PROFILE_SECONDS", &valid_seconds);
  if (valid_seconds && profile_seconds > 0) {
    frame_profiler_ = new ShellFrameProfiler(profile_seconds, this);
  }

  layer_shell_manager_ = std::make_unique<LayerShellManager>(tray_model_, this);
  connect(layer_shell_manager_.get(), &PerMonitorLayerManager::surfaceCreated, this,
          [this](QQuickView* view) { view->installEventFilter(this); });
  background_manager_ = std::make_unique<BackgroundManager>(config_service_, this);
  const auto update_desktop_input = [this] {
    const bool supported = integration_->integration() && integration_->integration()->windowPresentationPolicy() ==
                                                              WindowPresentationPolicy::TaskManagement;
    background_manager_->setDesktopMenuEnabled(supported && config_service_->taskbar().desktop_menu);
  };
  update_desktop_input();
  connect(config_service_, &ConfigService::taskbarChanged, this, update_desktop_input);
  startLayerSurfacesWhenReady();

  shell_started_ = true;
}

void ShellApplication::connectSessionFailureNotifications() {
  connect(session_, &SessionService::commandFailed, this, [this](const QString& action, const QString& reason) {
    notification_server_->Notify(QStringLiteral("HoloNight Shell"), 0, QStringLiteral("holonight-shell"),
                                 QStringLiteral("Session command failed: %1").arg(action), reason, {}, {}, -1);
  });
}

void ShellApplication::connectNotificationRuleFailureNotifications() {
  connect(notification_rule_model_, &NotificationRuleModel::rulePersistenceFailed, this,
          [this](const QString& action, const QString& reason) {
            notification_server_->Notify(QStringLiteral("HoloNight Shell"), 0, QStringLiteral("holonight-shell"),
                                         QStringLiteral("Notification rule save failed: %1").arg(action), reason, {},
                                         {}, -1);
          });
}

void ShellApplication::startLayerSurfacesWhenReady() {
  auto* context = Holonight::Wayland::LayerShellContext::instance();
  if (context->isAvailable()) {
    startLayerSurfaces();
    return;
  }

  connect(context, &Holonight::Wayland::LayerShellContext::availabilityChanged, this, [this, context] {
    if (context->isAvailable()) {
      startLayerSurfaces();
    }
  });

  // Fallback if the compositor never announces the global.
  QTimer::singleShot(3000, this, [this, context] {
    if (managers_started_) {
      return;
    }
    if (!context->isAvailable()) {
      qCritical("ShellApplication: wlr-layer-shell protocol not available: %s", qPrintable(context->diagnostic()));
      QCoreApplication::exit(1);
      return;
    }
    startLayerSurfaces();
  });
}

void ShellApplication::startLayerSurfaces() {
  if (managers_started_) {
    return;
  }
  managers_started_ = true;

  // Register as a QML singleton before any QML loads so ClockSection.qml can call
  // SidebarManager.toggle() once T-014 wires the clock trigger.
  sidebar_manager_ = std::make_unique<SidebarManager>(this);
  coordinateSurface(
      sidebar_manager_->request, [this] { sidebar_manager_->closeAll(); }, [this] { sidebar_manager_->retire(); },
      [this] { return !sidebar_manager_->isOpen(interactive_surface_.output); });
  QQmlEngine::setObjectOwnership(sidebar_manager_.get(), QQmlEngine::CppOwnership);
  qmlRegisterSingletonType<SidebarManager>(
      "HolonightShell", 1, 0, "SidebarManager",
      [this](QQmlEngine*, QJSEngine*) -> QObject* { return sidebar_manager_.get(); });

  auto* session_overlay = new SessionOverlaySurface(this);
  coordinateSurface(
      session_overlay->request, [session_overlay] { session_overlay->dismiss(); },
      [session_overlay] { session_overlay->retire(); });
  session_overlay->setSessionLocked(idle_service_->sessionLocked());
  connect(idle_service_, &IdleService::sessionLockedChanged, session_overlay,
          [this, session_overlay] { session_overlay->setSessionLocked(idle_service_->sessionLocked()); });
  connect(session_overlay, &SessionOverlaySurface::actionCommitted, this, [this](int action) {
    switch (action) {
      case 0:
        session_->lockScreen();
        break;
      case 1:
        session_->logout();
        break;
      case 2:
        session_->sleep();
        break;
      case 3:
        session_->reboot();
        break;
      case 4:
        session_->shutdown();
        break;
    }
  });
  QQmlEngine::setObjectOwnership(session_overlay, QQmlEngine::CppOwnership);
  qmlRegisterSingletonType<SessionOverlaySurface>(
      "HolonightShell", 1, 0, "SessionOverlaySurface",
      [session_overlay](QQmlEngine*, QJSEngine*) -> QObject* { return session_overlay; });

  connect(sidebar_manager_.get(), &SidebarManager::sidebarOpened, notification_service_,
          &NotificationService::onSidebarOpened);

  if (frame_profiler_) {
    frame_profiler_->watch(layer_shell_manager_.get(), QStringLiteral("bar"));
    frame_profiler_->watch(background_manager_.get(), QStringLiteral("background"));
  }
  layer_shell_manager_->start();
  background_manager_->start();
  using Holonight::Wayland::KeyboardInteractivity;
  constexpr quint32 kOnDemandKeyboardVersion = 4;
  // Exclusive focus can make Hyprland restore the source workspace when the sidebar closes.
  const bool use_on_demand = integration_ && integration_->backendName() == QStringLiteral("hyprland") &&
                             Holonight::Wayland::LayerShellContext::instance()->version() >= kOnDemandKeyboardVersion;
  sidebar_manager_->start(use_on_demand ? KeyboardInteractivity::OnDemand : KeyboardInteractivity::Exclusive);
  notification_manager_->start();

  // REQ-C-008. Wired after start() on purpose: SidebarManager installs its own screenRemoved
  // handler inside start(), and same-sender direct connections fire in connection order, so ours
  // must come second to observe the already-cleaned-up state. Without the screenRemoved hop,
  // unplugging a monitor whose sidebar sat on QuickSettings would latch brightness suppression on
  // forever -- SidebarManager drops that monitor's state silently, with no signal of its own.
  connect(sidebar_manager_.get(), &SidebarManager::sidebarOpened, this,
          &ShellApplication::updateBrightnessOsdSuppression);
  connect(sidebar_manager_.get(), &SidebarManager::sidebarClosed, this,
          &ShellApplication::updateBrightnessOsdSuppression);
  connect(sidebar_manager_.get(), &SidebarManager::currentTabChanged, this,
          &ShellApplication::updateBrightnessOsdSuppression);
  connect(qGuiApp, &QGuiApplication::screenRemoved, this, &ShellApplication::updateBrightnessOsdSuppression);

  rebuildWidgets();
  connect(config_service_, &ConfigService::widgetsConfigChanged, this, &ShellApplication::rebuildWidgets);
}

void ShellApplication::coordinateSurface(SurfaceRequest& request, std::function<void()> dismiss,
                                         std::function<void()> retire, std::function<bool()> closing) {
  request.begin = [this, &request, dismiss = std::move(dismiss), retire = std::move(retire),
                   closing = std::move(closing)](const QString& trigger, const QString& output, bool toggle) {
    QString resolved_output = output;
    const auto screens = QGuiApplication::screens();
    if (std::ranges::none_of(screens, [&](const QScreen* screen) { return screen->name() == output; })) {
      const auto* primary = QGuiApplication::primaryScreen();
      if (!primary) {
        return false;
      }
      resolved_output = primary->name();
    }

    if (toggle && interactive_surface_.owner == &request && interactive_surface_.trigger == trigger &&
        interactive_surface_.output == resolved_output && (!closing || !closing())) {
      dismiss();
      return false;
    }

    ++interactive_generation_;
    auto outgoing = std::exchange(interactive_surface_, {});
    tooltip_surface_->setSuppressed(true);
    if (outgoing.retire) {
      outgoing.retire();
      // Send the role destruction before loading the replacement QML.
      const auto* wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
      if (wayland && wayland->display()) {
        wl_display_flush(wayland->display());
      }
    }
    interactive_surface_ = {&request, trigger, resolved_output, dismiss, retire};
    return true;
  };

  request.finished = [this, &request] {
    if (interactive_surface_.owner == &request) {
      interactive_surface_ = {};
      ++interactive_generation_;
      tooltip_surface_->setSuppressed(false);
    }
  };
}

void ShellApplication::retireInteractiveSurface() {
  auto outgoing = std::exchange(interactive_surface_, {});
  ++interactive_generation_;
  if (outgoing.retire) {
    outgoing.retire();
  }
  tooltip_surface_->setSuppressed(false);
}

bool ShellApplication::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick ||
      event->type() == QEvent::TouchBegin) {
    tooltip_surface_->cancelHovers();
  }
  if (event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::TouchEnd) {
    const auto* bar = qobject_cast<QQuickView*>(watched);
    const auto* pointer = static_cast<QPointerEvent*>(event);
    if (bar && !pointer->points().empty() &&
        QRectF(QPointF(), bar->size()).contains(pointer->points().constFirst().position())) {
      const quint64 generation = interactive_generation_;
      // Deliver the click to the bar first. Its action can dismiss or replace the request.
      QMetaObject::invokeMethod(
          this,
          [this, generation] {
            if (generation == interactive_generation_ && interactive_surface_.dismiss) {
              auto dismiss = interactive_surface_.dismiss;
              dismiss();
            }
          },
          Qt::QueuedConnection);
    }
  }
  return QObject::eventFilter(watched, event);
}

void ShellApplication::closeTransientOverlays() {
  tooltip_surface_->cancelHovers();
  if (interactive_surface_.dismiss) {
    auto dismiss = interactive_surface_.dismiss;
    dismiss();
  }
}

QString ShellApplication::resolveOsdMonitor() const {
  if (QString focused = compositor_->focusedOutput();
      compositor_->connected() && compositor_->hasFocusedOutput() && !focused.isEmpty()) {
    return focused;
  }
  // Resolve the primary screen's *name* rather than handing OsdSurface an empty string: the surface
  // keys its "already on this monitor" check on the name it was given, so an empty one would force a
  // needless rebuild the first time the same monitor arrives under its real name.
  const QScreen* primary = QGuiApplication::primaryScreen();
  return primary != nullptr ? primary->name() : QString();
}

void ShellApplication::applyOsdConfig() {
  const OsdConfig& cfg = config_service_->osd();
  osd_controller_->setEnabled(cfg.enabled);
  // The channel ids are the strings each OsdChannelSource returns from channel(); there is no shared
  // constant, so these three literals are the coupling to AudioChannelSource.h et al.
  osd_controller_->setChannelEnabled(QStringLiteral("audio-volume"), cfg.volume.enabled);
  osd_controller_->setChannelEnabled(QStringLiteral("screen-brightness"), cfg.brightness.enabled);
  osd_controller_->setChannelEnabled(QStringLiteral("keyboard-layout"), cfg.keyboard_layout.enabled);
  osd_controller_->setTimeoutMs(cfg.timeout_ms);
  osd_surface_->setPosition(cfg.position);
}

void ShellApplication::updateAudioOsdSuppression() {
  // Matches AudioWidget.qml's `popupId: "audio"`. Stringly-typed by necessity: the id crosses the
  // QML/C++ boundary as data, so a rename there has to be mirrored here.
  const bool suppress =
      status_popup_surface_->isPopupVisible() && status_popup_surface_->activePopupId() == QStringLiteral("audio");
  osd_controller_->setSuppressed(QStringLiteral("audio-volume"), suppress);
}

void ShellApplication::updateBrightnessOsdSuppression() {
  if (sidebar_manager_ == nullptr) {
    return;
  }
  const int quick_settings_tab = shell_runtime_->sidebarTabIndex(QStringLiteral("quick-settings"));
  // Suppression is one flag per channel, but sidebar state is per monitor, so any monitor showing
  // the QuickSettings tab suppresses the (single) OSD.
  bool suppress = false;
  for (const QScreen* screen : QGuiApplication::screens()) {
    const QString name = screen->name();
    if (sidebar_manager_->isOpen(name) && sidebar_manager_->currentTabForMonitor(name) == quick_settings_tab) {
      suppress = true;
      break;
    }
  }
  osd_controller_->setSuppressed(QStringLiteral("screen-brightness"), suppress);
}

void ShellApplication::rebuildWidgets() {
  if (!managers_started_) {
    return;
  }
  // Destroy every existing widget surface before rebuilding (config order / collisions may have
  // changed). The unique_ptr reset tears down each shared host.
  widget_managers_.clear();

  const WidgetsConfig& cfg = config_service_->widgets();
  QSet<QString> connected;
  for (const QScreen* screen : QGuiApplication::screens()) {
    connected.insert(screen->name());
  }

  // Disabled definitions create no surfaces and must not block a later widget's position, so drop
  // them before computing collisions/indices.
  QList<WidgetDefinition> defs;
  for (const WidgetDefinition& def : cfg.definitions) {
    if (def.enabled) {
      defs.append(def);
    }
  }

  QSet<QString> warned_unknown_monitors;
  for (qsizetype i = 0; i < defs.size(); ++i) {
    warnUnknownMonitors(defs.at(i), connected, warned_unknown_monitors);
    std::unique_ptr<PerMonitorLayerManager> manager;
    if (defs.at(i).type == WidgetType::Mpris) {
      manager =
          std::make_unique<MprisWidgetManager>(defs.at(i), cfg.margin, static_cast<int>(i), blockersForWidget(defs, i),
                                               compositor_, mpris_, mpris_artwork_cache_.get(), this);
    } else {
      manager = std::make_unique<WidgetManager>(defs.at(i), cfg.margin, static_cast<int>(i), blockersForWidget(defs, i),
                                                compositor_, this);
    }
    if (frame_profiler_) {
      frame_profiler_->watch(manager.get(), QStringLiteral("widget[%1]").arg(i));
    }
    manager->start();
    widget_managers_.push_back(std::move(manager));
  }
  emit widgetsChanged();
}

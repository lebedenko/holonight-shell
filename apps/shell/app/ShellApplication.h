#pragma once

#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>

#include <functional>
#include <memory>
#include <vector>

class QGuiApplication;
struct SurfaceRequest;
class ClipboardHistory;
class CompositorService;
class IntegrationLoader;
class WorkspacePresentation;
class AiChatService;
class AppearanceService;
class CalendarService;
class BackgroundManager;
class BrightnessService;
class IdleService;
class MimeService;
class PortalService;
class ScreenSaverAdaptor;
class SessionIntegrationService;
class SettingsNavigationService;
class ConfigService;
class ControlServer;
class AudioService;
class StorageService;
class PackageUpdatesService;
class BluetoothService;
class BatteryService;
class HeadsetService;
class KeyboardLayoutService;
class LayerShellManager;
class PerMonitorLayerManager;
class ShellFrameProfiler;
class LauncherService;
class MprisArtworkCache;
class MprisService;
class LauncherSurface;
class OverviewThumbnails;
class WindowSurface;
class RecentAppsTracker;
class NetworkService;
class NotificationManager;
class NotificationRuleModel;
class NotificationServer;
class NotificationService;
class OsdController;
class OsdSurface;
class PowerProfilesService;
class ShellRuntime;
class SidebarManager;
class StatusPopupSurface;
class SessionService;
class SystemInfoService;
class TooltipSurface;
class TrayMenuSurface;
class TrayModel;
class TrayWatcher;
class ActivityGateManager;
class LidStateMonitor;
class LowBatteryMonitor;
class SuspendInhibitorService;
class WeatherService;
class WindowActivationServer;

class ShellApplication : public QObject {
  Q_OBJECT

 public:
  explicit ShellApplication(QObject* parent = nullptr);
  ~ShellApplication() override;
  ShellApplication(const ShellApplication&) = delete;
  ShellApplication& operator=(const ShellApplication&) = delete;
  ShellApplication(ShellApplication&&) = delete;
  ShellApplication& operator=(ShellApplication&&) = delete;

  void registerQmlTypes();
  void startServices();
  void startShell();

#ifdef HOLONIGHT_TESTS
  friend class ShellSurfaceTestAccess;

  void markReadyForShellStartForTest() {
    registered_ = true;
    services_started_ = true;
  }
  void connectSessionFailureNotificationsForTest() { connectSessionFailureNotifications(); }
  [[nodiscard]] bool shellSurfaceManagersConstructedForTest() const {
    return layer_shell_manager_ != nullptr && background_manager_ != nullptr;
  }
  [[nodiscard]] NotificationService* notificationServiceForTest() const { return notification_service_; }
  [[nodiscard]] SessionService* sessionServiceForTest() const { return session_; }
  [[nodiscard]] WindowActivationServer* windowActivationServerForTest() const { return window_activation_server_; }
  [[nodiscard]] CompositorService* compositorServiceForTest() const { return compositor_; }
#endif

 Q_SIGNALS:
  // Emitted after desktop widget managers have been rebuilt from the latest config and started.
  void widgetsChanged();

 private:
  // Single readiness gate for persistent layer-surface managers: waits for LayerShellContext
  // (with a 3s fallback that aborts with its diagnostic), then starts all managers.
  void startLayerSurfacesWhenReady();
  void startLayerSurfaces();
  void setupOverviewThumbnails(OverviewThumbnails* thumbnails, WindowSurface* window_surface);
  void connectSessionFailureNotifications();
  void connectNotificationRuleFailureNotifications();
  // (Re)build the desktop-widget managers from the current config: resolve per-widget collision
  // blockers, warn once about configured-but-absent monitors, then create and start one
  // WidgetManager per definition. Runs on initial layer-surface start and on every widgetsConfigChanged.
  void rebuildWidgets();
  void closeTransientOverlays();
  void coordinateSurface(SurfaceRequest& request, std::function<void()> dismiss, std::function<void()> retire,
                         std::function<bool()> closing = {});
  void retireInteractiveSurface();
  bool eventFilter(QObject* watched, QEvent* event) override;

  struct InteractiveSurface {
    const SurfaceRequest* owner = nullptr;
    QString trigger;
    QString output;
    std::function<void()> dismiss;
    std::function<void()> retire;
  };
  InteractiveSurface interactive_surface_;
  quint64 interactive_generation_ = 0;
  // Which monitor the next OSD event belongs on: the focused one, falling back to the primary
  // screen's name when nothing is focused yet (REQ-F-008). Resolved per event rather than cached, so
  // moving focus between monitors routes the *next* event without any explicit teardown.
  [[nodiscard]] QString resolveOsdMonitor() const;
  // REQ-F-006: an OSD is redundant while the surface that already shows the same value is on screen.
  // Both recompute from scratch on every relevant change rather than tracking a counter, so a missed
  // or duplicated signal cannot leave the flag stuck.
  void updateAudioOsdSuppression();
  void updateBrightnessOsdSuppression();
  // REQ-C-005: ShellApplication is the only thing that reads OSD config; the controller and surface
  // never touch ConfigService. Pushes the whole struct every time -- same relationship rebuildWidgets()
  // has to widgetsConfigChanged().
  void applyOsdConfig();

  // Constructed first (destroyed first) so it never outlives an IActivityGate implementer it
  // holds a raw, non-owning pointer to (CalendarService, WeatherService, SuspendInhibitorService).
  ActivityGateManager* activity_gate_manager_ = nullptr;
  ConfigService* config_service_ = nullptr;
  CalendarService* calendar_service_ = nullptr;
  IntegrationLoader* integration_ = nullptr;
  CompositorService* compositor_ = nullptr;
  WorkspacePresentation* workspace_presentation_ = nullptr;
  WindowActivationServer* window_activation_server_ = nullptr;
  KeyboardLayoutService* keyboard_layout_ = nullptr;
  AiChatService* ai_chat_service_ = nullptr;
  SettingsNavigationService* settings_navigation_service_ = nullptr;
  BatteryService* battery_ = nullptr;
  HeadsetService* headset_ = nullptr;
  AudioService* audio_ = nullptr;
  StorageService* storage_ = nullptr;
  PackageUpdatesService* package_updates_ = nullptr;
  BluetoothService* bluetooth_ = nullptr;
  NetworkService* network_ = nullptr;
  PowerProfilesService* power_profiles_ = nullptr;
  SessionService* session_ = nullptr;
  SystemInfoService* system_info_ = nullptr;
  AppearanceService* appearance_ = nullptr;
  WeatherService* weather_ = nullptr;
  MprisService* mpris_ = nullptr;
  // Plain (non-QObject) class, shared by reference across every MprisWidgetManager instance
  // (docs/sdd/mpris-desktop-widget/DESIGN.md §2.4) — not a QML singleton, so the two-file
  // registerQmlTypes() gotcha that bit the MPRIS topbar pill does not apply here (see
  // MprisArtworkCache.h's own header comment).
  std::unique_ptr<MprisArtworkCache> mpris_artwork_cache_;
  RecentAppsTracker* recent_apps_tracker_ = nullptr;
  ClipboardHistory* clipboard_ = nullptr;
  LauncherService* launcher_ = nullptr;
  StatusPopupSurface* status_popup_surface_ = nullptr;
  WindowSurface* window_surface_ = nullptr;
  LauncherSurface* launcher_surface_ = nullptr;
  TooltipSurface* tooltip_surface_ = nullptr;
  TrayMenuSurface* tray_menu_surface_ = nullptr;
  TrayModel* tray_model_ = nullptr;
  TrayWatcher* tray_watcher_ = nullptr;
  NotificationRuleModel* notification_rule_model_ = nullptr;
  NotificationService* notification_service_ = nullptr;
  NotificationServer* notification_server_ = nullptr;
  NotificationManager* notification_manager_ = nullptr;
  BrightnessService* brightness_service_ = nullptr;
  // Declared here, after every service an OSD channel source reads from (audio_, keyboard_layout_,
  // brightness_service_), because members initialize in declaration order and the sources are
  // constructed inline in the controller's initializer (REQ-C-001).
  OsdController* osd_controller_ = nullptr;
  OsdSurface* osd_surface_ = nullptr;
  IdleService* idle_service_ = nullptr;
  LidStateMonitor* lid_monitor_ = nullptr;
  LowBatteryMonitor* low_battery_monitor_ = nullptr;
  SuspendInhibitorService* suspend_inhibitor_service_ = nullptr;
  SessionIntegrationService* session_integration_service_ = nullptr;
  MimeService* mime_service_ = nullptr;
  PortalService* portal_service_ = nullptr;
  ScreenSaverAdaptor* screen_saver_adaptor_ = nullptr;
  ShellRuntime* shell_runtime_ = nullptr;
  ControlServer* control_server_ = nullptr;
  std::unique_ptr<LayerShellManager> layer_shell_manager_;
  std::unique_ptr<BackgroundManager> background_manager_;
  QPointer<ShellFrameProfiler> frame_profiler_;
  std::unique_ptr<SidebarManager> sidebar_manager_;
  // Element type is the common base, not WidgetManager, since WidgetType::Mpris definitions
  // construct a MprisWidgetManager instead (rebuildWidgets()'s switch on def.type).
  std::vector<std::unique_ptr<PerMonitorLayerManager>> widget_managers_;

  bool registered_ = false;
  bool services_started_ = false;
  bool shell_started_ = false;
  bool managers_started_ = false;
  QSet<QPair<QString, QString>> visible_workspaces_;
};

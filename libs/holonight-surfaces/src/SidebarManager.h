#pragma once

#include "SurfaceEngine.h"
#include "SurfaceRequest.h"

#include <QHash>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <holonight/wayland/layersurfacehost.h>
#include <memory>

class QScreen;

// Owns one short-lived sidebar host per open or closing monitor. Closing hosts remain alive until
// QML reports that their animation finished; host identity and generation guard every asynchronous
// terminal callback.
class SidebarManager : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  SurfaceRequest request;

  explicit SidebarManager(QObject* parent = nullptr);
  ~SidebarManager() override;

  SidebarManager(const SidebarManager&) = delete;
  SidebarManager& operator=(const SidebarManager&) = delete;
  SidebarManager(SidebarManager&&) = delete;
  SidebarManager& operator=(SidebarManager&&) = delete;

  void start(Holonight::Wayland::KeyboardInteractivity keyboard_interactivity);
  void retire();
  [[nodiscard]] Q_INVOKABLE bool isOpen(const QString& monitor_name) const;
  [[nodiscard]] Q_INVOKABLE static bool isKnownMonitor(const QString& monitor_name);
  void open(const QString& monitor_name, int tab_index);
  Q_INVOKABLE void toggle(const QString& monitor_name, const QString& trigger = QStringLiteral("sidebar"));
  Q_INVOKABLE void close(const QString& monitor_name);
  Q_INVOKABLE void closeAll();
  Q_INVOKABLE void onClosingAnimationFinished(const QString& monitor_name);
  Q_INVOKABLE bool screenshotAvailable() const;
  Q_INVOKABLE void captureArea(const QString& monitor_name);
  Q_INVOKABLE void onCurrentTabChanged(const QString& monitor_name, int tab_index);
  [[nodiscard]] Q_INVOKABLE int currentTabForMonitor(const QString& monitor_name) const;

 Q_SIGNALS:
  void sidebarOpened(const QString& monitor_name);
  void sidebarClosed(const QString& monitor_name);
  void currentTabChanged(const QString& monitor_name, int tab_index);

 protected:
  using HostFactory = std::function<std::unique_ptr<Holonight::Wayland::LayerSurfaceHost>()>;
  explicit SidebarManager(HostFactory host_factory, QObject* parent = nullptr);
  virtual bool openHost(Holonight::Wayland::LayerSurfaceHost& host, const Holonight::Wayland::LayerSurfaceSpec& spec);
  [[nodiscard]] virtual bool providerAvailable() const;
  [[nodiscard]] virtual QScreen* screenForName(const QString& monitor_name) const;
  [[nodiscard]] virtual QString screenshotExecutable() const;
  virtual void launchScreenshot(const QString& executable);
  void handleProviderAvailabilityChanged();
  void handleOutputRemoved(const QString& monitor_name);

 private:
  struct SidebarSurface {
    std::shared_ptr<Holonight::Wayland::LayerSurfaceHost> host;
    quint64 generation{0};
    bool closing{false};
    QString screenshot{};
  };

  void openOnMonitor(const QString& monitor_name);
  void closeOnMonitor(const QString& monitor_name);
  void destroySurface(const QString& monitor_name, quint64 generation);
  void handleHostTerminated(const QString& monitor_name, quint64 generation,
                            Holonight::Wayland::LayerSurfaceHost* expected_host);
  [[nodiscard]] QObject* rootObject(const QString& monitor_name) const;

  SurfaceEngine engine_;
  HostFactory host_factory_;
  Holonight::Wayland::KeyboardInteractivity keyboard_interactivity_{
      Holonight::Wayland::KeyboardInteractivity::Exclusive};
  bool started_{false};
  quint64 next_generation_{0};
  QHash<QString, bool> open_state_;
  QHash<QString, int> current_tabs_;
  QHash<QString, SidebarSurface> surfaces_;
};

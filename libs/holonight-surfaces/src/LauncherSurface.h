#pragma once

#include "LauncherSurfaceLifecycle.h"
#include "SurfaceEngine.h"
#include "SurfaceRequest.h"
#include "TransientSurfaceHost.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>

#include <functional>

class QQmlComponent;
class QScreen;

class LauncherSurface : public TransientSurfaceHost {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool clipboardMode READ clipboardMode WRITE setClipboardMode NOTIFY clipboardModeChanged)
  Q_PROPERTY(bool visible READ isVisible NOTIFY visibleChanged)

 public:
  SurfaceRequest request;

  explicit LauncherSurface(QObject* parent = nullptr);
  ~LauncherSurface() override;

  LauncherSurface(const LauncherSurface&) = delete;
  LauncherSurface& operator=(const LauncherSurface&) = delete;
  LauncherSurface(LauncherSurface&&) = delete;
  LauncherSurface& operator=(LauncherSurface&&) = delete;

  [[nodiscard]] bool isVisible() const { return visible_; }

  [[nodiscard]] bool clipboardMode() const { return clipboard_mode_; }
  void setClipboardMode(bool clipboard);
  void setEngineDecorator(std::function<void(QQmlEngine&)> decorator);
  void retire();
  [[nodiscard]] bool closing() const { return lifecycle_.closing(); }
  void toggleClipboard(const QString& screen_name);

  Q_INVOKABLE void toggle(const QString& screen_name = {});
  Q_INVOKABLE void show(const QString& screen_name = {});
  Q_INVOKABLE void hide();
  // Called by QML after the close animation completes.
  Q_INVOKABLE void notifyHideReady();

  [[nodiscard]] static Holonight::Wayland::LayerSurfaceSpec surfaceSpec(QScreen* screen);

 Q_SIGNALS:
  void visibleChanged();
  void clipboardModeChanged();

 private:
  void toggleMode(bool clipboard, const QString& screen_name);
  void ensureSurface(const QString& screen_name);
  void destroySurface();
  void executeCommand(const LauncherSurfaceCommand& command);
  void setVisible(bool visible);

  void onSurfaceTerminated() override;

  SurfaceEngine engine_;
  QQmlComponent* loading_ = nullptr;
  QPointer<QScreen> loading_output_;
  bool resolved_ = false;
  std::function<void(QQmlEngine&)> decorate_engine_;
  LauncherSurfaceLifecycle lifecycle_;
  bool visible_{false};
  bool clipboard_mode_{false};
};

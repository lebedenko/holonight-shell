#pragma once

#include "DbusMenuClient.h"
#include "DbusMenuItem.h"
#include "PairedTransientSurfaceHost.h"
#include "SurfaceRequest.h"

#include <QQmlEngine>
#include <QRegion>

class QScreen;

class TrayMenuSurface : public PairedTransientSurfaceHost {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool menuVisible READ isMenuVisible NOTIFY menuVisibleChanged)

 public:
  SurfaceRequest request;

  explicit TrayMenuSurface(QObject* parent = nullptr);
  ~TrayMenuSurface() override;
  TrayMenuSurface(const TrayMenuSurface&) = delete;
  TrayMenuSurface& operator=(const TrayMenuSurface&) = delete;
  TrayMenuSurface(TrayMenuSurface&&) = delete;
  TrayMenuSurface& operator=(TrayMenuSurface&&) = delete;

  [[nodiscard]] bool isMenuVisible() const { return menu_visible_; }

  [[nodiscard]] PairedLayerSurfaceSpec surfaceSpec(QScreen* screen, int screen_x, int screen_y, DbusMenuModel* model);
  [[nodiscard]] bool reserve(const QString& key, const QString& screen_name, int screen_x, int screen_y);
  void show(int screen_x, int screen_y, DbusMenuModel* model, DbusMenuClient* client);
  Q_INVOKABLE void hide();
  Q_INVOKABLE void activateItem(int item_id);
  Q_INVOKABLE void close();

 Q_SIGNALS:
  void menuVisibleChanged();
  void requestEnded();

 protected:
  void onPairOpened() override;
  void onPairConfigured() override;
  void onPairTerminated() override;

 private Q_SLOTS:
  void applyInputRegion();

 private:
  void closePendingDismiss();
  void destroySurface();
  void setMenuVisible(bool visible);

  QPointer<QScreen> reserved_output_;
  std::unique_ptr<Holonight::Wayland::LayerSurfaceHost> pending_dismiss_;
  DbusMenuClient* active_client_{nullptr};
  DbusMenuModel* active_model_{nullptr};
  bool menu_visible_{false};
  QRegion applied_input_region_;
};

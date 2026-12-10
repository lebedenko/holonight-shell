#pragma once

#include "DbusMenuClient.h"
#include "DbusMenuItem.h"
#include "PairedTransientSurfaceHost.h"

#include <QQmlEngine>
#include <QRegion>

class QScreen;

class TrayMenuSurface : public PairedTransientSurfaceHost {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(bool menuVisible READ isMenuVisible NOTIFY menuVisibleChanged)

 public:
  explicit TrayMenuSurface(QObject* parent = nullptr);
  ~TrayMenuSurface() override;
  TrayMenuSurface(const TrayMenuSurface&) = delete;
  TrayMenuSurface& operator=(const TrayMenuSurface&) = delete;
  TrayMenuSurface(TrayMenuSurface&&) = delete;
  TrayMenuSurface& operator=(TrayMenuSurface&&) = delete;

  [[nodiscard]] bool isMenuVisible() const { return menu_visible_; }

  [[nodiscard]] PairedLayerSurfaceSpec surfaceSpec(QScreen* screen, int screen_x, int screen_y, DbusMenuModel* model);
  Q_INVOKABLE void show(const QString& screen_name, int screen_x, int screen_y, DbusMenuModel* model,
                        DbusMenuClient* client);
  Q_INVOKABLE void hide();
  Q_INVOKABLE void activateItem(int item_id);
  Q_INVOKABLE void close();

 Q_SIGNALS:
  void menuVisibleChanged();

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override;
  void onPairOpened() override;
  void onPairConfigured() override;
  void onPairTerminated() override;

 private Q_SLOTS:
  void applyInputRegion();

 private:
  [[nodiscard]] bool ensureSurface(const QString& screen_name, int screen_x, int screen_y, DbusMenuModel* model);
  void destroySurface();
  void setMenuVisible(bool visible);

  DbusMenuClient* active_client_{nullptr};
  DbusMenuModel* active_model_{nullptr};
  bool menu_visible_{false};
  QRegion applied_input_region_;
};

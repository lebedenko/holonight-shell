#pragma once

#include "SurfaceRequest.h"
#include "TransientSurfaceHost.h"

#include <QTimer>
#include <QtQml/qqmlregistration.h>

[[nodiscard]] Holonight::Wayland::LayerSurfaceSpec sessionOverlaySpec(QScreen* output);

class SessionOverlaySurface : public TransientSurfaceHost {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

 public:
  explicit SessionOverlaySurface(QObject* parent = nullptr);

  SurfaceRequest request;
  void setSessionLocked(bool locked);
  Q_INVOKABLE void open(const QString& monitor_name);
  Q_INVOKABLE void dismiss();
  Q_INVOKABLE void commit(int action);
  void retire();

 Q_SIGNALS:
  void actionCommitted(int action);

 protected:
  void onSurfaceConfigured() override;
  void onSurfaceTerminated() override;

 private:
  QTimer dismissal_;
  bool active_{false};
  bool locked_{false};
  quint64 generation_{0};
};

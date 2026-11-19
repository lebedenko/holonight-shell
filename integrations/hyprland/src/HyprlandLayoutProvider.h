#pragma once

#include "KeyboardLayoutProvider.h"
#include "ShellHyprlandIpcClient.h"

#include <QByteArray>
#include <QObject>
#include <QQmlEngine>
#include <QString>

#include <memory>

class HyprlandLayoutProvider : public NamedKeyboardLayoutProvider {
  Q_OBJECT
  Q_PROPERTY(QString layoutCode READ layoutCode NOTIFY layoutCodeChanged)
  Q_PROPERTY(QString layoutName READ layoutName NOTIFY layoutNameChanged)

 public:
  explicit HyprlandLayoutProvider(QObject* parent = nullptr);
  explicit HyprlandLayoutProvider(ShellHyprlandIpcTransportPtr ipc_client, QObject* parent = nullptr);
  ~HyprlandLayoutProvider() override = default;

  HyprlandLayoutProvider(const HyprlandLayoutProvider&) = delete;
  HyprlandLayoutProvider& operator=(const HyprlandLayoutProvider&) = delete;
  HyprlandLayoutProvider(HyprlandLayoutProvider&&) = delete;
  HyprlandLayoutProvider& operator=(HyprlandLayoutProvider&&) = delete;

  void start() override;

 private:
  void connectSocket();
  void queryCurrentLayout();
  void processEventLine(const QByteArray& line);
  void onEventSocketConnected();
  void onCommandFinished(const QByteArray& response, bool success);

  ShellHyprlandIpcTransportPtr ipc_client_;
  bool started_{false};
};

#pragma once

#include "KeyboardLayoutProvider.h"
#include "ShellHyprlandIpcClient.h"

#include <QByteArray>
#include <QObject>
#include <QQmlEngine>
#include <QString>

#include <memory>

class HyprlandLayoutProvider : public SwitchableKeyboardLayoutProvider {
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

  QStringList layouts() const override { return layouts_; }
  int activeIndex() const override { return active_index_; }
  bool canSwitch() const override { return !targets_.empty() && !querying_; }
  void refresh() override;
  void selectLayout(int index) override;

 private:
  void connectSocket();
  void sendNext();
  bool updateDevices(const QByteArray& response);
  void finishSelection(bool confirmed);

  void processEventLine(const QByteArray& line);
  void onEventSocketConnected();
  void onCommandFinished(const QByteArray& response, bool success);

  QStringList ids_;
  QStringList variants_;
  QStringList layouts_;
  QStringList targets_;
  QStringList requested_targets_;

  int active_index_{-1};
  int requested_index_{-1};
  int next_target_{0};
  bool failed_{false};
  bool querying_{false};
  bool refresh_again_{false};
  bool disconnected_{false};
  ShellHyprlandIpcTransportPtr ipc_client_;
  bool started_{false};
};

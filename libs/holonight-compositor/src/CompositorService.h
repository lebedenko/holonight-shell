#pragma once

#include "CompositorSnapshot.h"
#include "CompositorWorkspaceModel.h"
#include "ToplevelModel.h"
#include "WindowActivation.h"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqml.h>

#include <memory>
#include <utility>

class CompositorBackend;

class CompositorService final : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(QAbstractItemModel* toplevels READ toplevels CONSTANT)
  Q_PROPERTY(bool canListWindows READ canListWindows NOTIFY revisionChanged)
  Q_PROPERTY(bool connected READ connected NOTIFY revisionChanged)
  Q_PROPERTY(QString diagnostic READ diagnostic NOTIFY revisionChanged)
  Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
  Q_PROPERTY(QString focusedOutput READ focusedOutput NOTIFY revisionChanged)
  Q_PROPERTY(QAbstractItemModel* workspaces READ workspaces CONSTANT)
  Q_PROPERTY(bool canListWorkspaces READ canListWorkspaces NOTIFY revisionChanged)
  Q_PROPERTY(bool canActivateWorkspaces READ canActivateWorkspaces NOTIFY revisionChanged)
  Q_PROPERTY(bool canActivateWindows READ canActivateWindows NOTIFY revisionChanged)
  Q_PROPERTY(bool hasActiveWindowData READ hasActiveWindowData NOTIFY revisionChanged)
  Q_PROPERTY(bool hasFocusedOutput READ hasFocusedOutput NOTIFY revisionChanged)
  Q_PROPERTY(bool hasUrgency READ hasUrgency NOTIFY revisionChanged)
  Q_PROPERTY(bool hasOccupancy READ hasOccupancy NOTIFY revisionChanged)

 public:
  explicit CompositorService(QObject* parent = nullptr);
  explicit CompositorService(std::unique_ptr<CompositorBackend> backend, QObject* parent = nullptr);
  ~CompositorService() override;
  [[nodiscard]] const WindowCatalog& windowCatalog() const { return window_catalog_; }
  [[nodiscard]] const CompositorSnapshot& snapshot() const { return snapshot_; }
  [[nodiscard]] CompositorBackend* backend() const { return backend_.get(); }
  CompositorService(const CompositorService&) = delete;
  CompositorService& operator=(const CompositorService&) = delete;
  CompositorService(CompositorService&&) = delete;
  CompositorService& operator=(CompositorService&&) = delete;
  [[nodiscard]] bool connected() const { return snapshot_.connected; }
  [[nodiscard]] QString diagnostic() const { return snapshot_.diagnostic; }
  [[nodiscard]] int revision() const { return revision_; }
  [[nodiscard]] QString focusedOutput() const { return snapshot_.focused_output; }
  [[nodiscard]] QAbstractItemModel* workspaces() { return &workspace_model_; }
  Q_INVOKABLE [[nodiscard]] int focusedWorkspaceRow() const { return workspace_model_.focusedRow(); }
  [[nodiscard]] bool canListWorkspaces() const { return snapshot_.capabilities.workspace_listing; }
  [[nodiscard]] bool canActivateWorkspaces() const { return snapshot_.capabilities.workspace_activation; }
  [[nodiscard]] bool canActivateWindows() const { return snapshot_.capabilities.window_activation; }
  [[nodiscard]] bool hasActiveWindowData() const { return snapshot_.capabilities.active_window; }
  [[nodiscard]] bool hasFocusedOutput() const { return snapshot_.capabilities.focused_output; }
  [[nodiscard]] bool hasUrgency() const { return snapshot_.capabilities.urgency; }
  [[nodiscard]] bool hasOccupancy() const { return snapshot_.capabilities.occupancy; }
  Q_INVOKABLE [[nodiscard]] QString activeWindowTitle(const QString& output) const;
  Q_INVOKABLE [[nodiscard]] QString activeWindowAppId(const QString& output) const;
  Q_INVOKABLE [[nodiscard]] QString activeWindowCategory(const QString& output) const;
  Q_INVOKABLE [[nodiscard]] bool isOutputEmpty(const QString& output) const;
  Q_INVOKABLE void activateWorkspace(const QString& workspace_id);
  [[nodiscard]] bool tryActivateWorkspace(const QString& workspace_id);
  [[nodiscard]] WindowActivationResult requestWindowActivation(const WindowActivationRequest& request);
  QAbstractItemModel* toplevels() { return &toplevel_model_; }
  [[nodiscard]] bool canListWindows() const { return snapshot_.capabilities.window_listing; }
  [[nodiscard]] bool canMoveWindows() const;
  quint32 moveWindow(const QString& id, const QString& source, const QString& destination);
  Q_INVOKABLE int commandWindow(const QString& identifier, int command);
  bool bindAgent(const QString& session_id, const QString& provider, const QString& icon,
                 const WindowActivationRequest& request);
  void removeAgent(const QString& session_id);
  void clearAgents();
  Q_INVOKABLE [[nodiscard]] QVariantMap activeAgent(const QString& output) const;
  void start();
#ifdef HOLONIGHT_TESTS
  void publishSnapshotForTest(CompositorSnapshot snapshot) { publishSnapshot(std::move(snapshot)); }
#endif

 Q_SIGNALS:
  void revisionChanged();
  void moveRejected(quint32 serial);
  void workspaceActivationRequested(const QString& _t1);

 private:
  void publishSnapshot(CompositorSnapshot snapshot);
  struct AgentBinding {
    QString window_id;
    QString provider;
    QString icon;
    WindowActivationRequest request;
  };
  QHash<QString, AgentBinding> agents_;
  int revision_{0};
  CompositorSnapshot snapshot_;
  CompositorWorkspaceModel workspace_model_;
  ToplevelModel toplevel_model_;
  WindowCatalog window_catalog_;
  std::unique_ptr<CompositorBackend> backend_;
};

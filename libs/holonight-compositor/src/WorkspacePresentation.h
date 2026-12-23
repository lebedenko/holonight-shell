#pragma once
#include "CompositorService.h"
#include "NumberedWorkspaceProvider.h"

class WorkspacePresentation final : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
  Q_PROPERTY(QVariantMap overview READ overview NOTIFY revisionChanged)
  Q_PROPERTY(QVariantMap desktopLayout READ desktopLayout NOTIFY desktopLayoutChanged)
  Q_PROPERTY(bool sectionVisible READ sectionVisible NOTIFY revisionChanged)
  Q_PROPERTY(bool useNumericWorkspacePresentation READ useNumericWorkspacePresentation NOTIFY revisionChanged)
  Q_PROPERTY(int workspaceDisplayCount READ workspaceDisplayCount WRITE setWorkspaceDisplayCount NOTIFY
                 workspaceDisplayCountChanged)
 public:
  WorkspacePresentation(CompositorService* service, NumberedWorkspaceProvider* provider, QObject* parent = nullptr);
  [[nodiscard]] bool overviewAvailable() const;
  void setLayoutSubscribed(bool subscribed);
  [[nodiscard]] QVariantMap desktopLayout() const;
  [[nodiscard]] QVariantMap overview() const;
  Q_INVOKABLE bool activateOverviewWorkspace(const QString& workspace_id, int slot);
  Q_INVOKABLE quint32 placeOverviewWindow(const QString& id, const QString& source, const QString& destination,
                                          quint32 output, quint32 topology, QPoint position);
  Q_INVOKABLE quint32 moveOverviewWindow(const QString& id, const QString& source, const QString& destination);
  Q_INVOKABLE bool manageOverviewWindow(const QString& id, const QString& workspace, int command);
  Q_INVOKABLE bool activateOverviewWindow(const QString& window_id, const QString& workspace_id);
  [[nodiscard]] int revision() const { return service_->revision(); }
  [[nodiscard]] bool useNumericWorkspacePresentation() const { return eligible_; }
  [[nodiscard]] bool sectionVisible() const {
    return service_->connected() && service_->canListWorkspaces() &&
           (eligible_ || service_->workspaces()->rowCount() >= 2);
  }
  [[nodiscard]] int workspaceDisplayCount() const { return display_count_; }
  void setWorkspaceDisplayCount(int count);
  Q_INVOKABLE [[nodiscard]] int firstVisibleWorkspaceRow() const;
  Q_INVOKABLE [[nodiscard]] int viewportStart(const QString& output, int pan) const;
  Q_INVOKABLE [[nodiscard]] QVariantList numberedSlots(int start, int count) const;
  Q_INVOKABLE void activateNumberedSlot(int slot);
  Q_INVOKABLE [[nodiscard]] int activeNumericWorkspaceForOutput(const QString& output) const;
  Q_INVOKABLE [[nodiscard]] QString numericWorkspaceVisualState(int slot) const;
  Q_INVOKABLE [[nodiscard]] bool hasNavigableNumericWorkspaceAtOrBeyond(int slot) const;
  Q_INVOKABLE [[nodiscard]] bool hasUrgentNumericWorkspaceAtOrBeyond(int slot) const;
  Q_INVOKABLE [[nodiscard]] int firstUrgentNumericWorkspaceAtOrBeyond(int slot) const;
  Q_INVOKABLE [[nodiscard]] bool hasUrgentNumericWorkspaceBefore(int slot) const;
  Q_INVOKABLE [[nodiscard]] int lastUrgentNumericWorkspaceBefore(int slot) const;
 Q_SIGNALS:
  void revisionChanged();
  void desktopLayoutChanged();
  void placementFinished(quint32 serial, bool accepted);
  void moveRejected(quint32 serial);
  void workspaceDisplayCountChanged();

 private:
  void orderOverviewWorkspaces(QList<CompositorWorkspace>& workspaces, bool membership) const;
  [[nodiscard]] QVariantMap overviewCard(const CompositorWorkspace& workspace, const QRectF& frame,
                                         const QVariantList& windows, bool membership) const;

  CompositorService* service_;
  NumberedWorkspaceProvider* provider_;
  QHash<QString, int> slots_;
  bool eligible_{false};
  int display_count_{5};
};

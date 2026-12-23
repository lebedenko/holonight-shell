#include "WorkspacePresentation.h"

#include "CompositorBackend.h"
#include "WorkspaceLayoutProvider.h"
#include "WorkspaceWindowPlacer.h"

#include <QGuiApplication>
#include <QScreen>

#include <algorithm>
#include <limits>

WorkspacePresentation::WorkspacePresentation(CompositorService* service, NumberedWorkspaceProvider* provider,
                                             QObject* parent)
    : QObject(parent), service_(service), provider_(provider) {
  if (auto* provider = qobject_cast<WorkspaceLayoutProvider*>(service_->backend())) {
    connect(&provider->layoutEvents, &WorkspaceLayoutEvents::changed, this,
            &WorkspacePresentation::desktopLayoutChanged);
    connect(this, &WorkspacePresentation::revisionChanged, this, &WorkspacePresentation::desktopLayoutChanged);
  }
  if (auto* placer = qobject_cast<WorkspaceWindowPlacer*>(service_->backend())) {
    connect(&placer->placementEvents, &WorkspacePlacementEvents::finished, this,
            &WorkspacePresentation::placementFinished);
  }
  connect(service_, &CompositorService::moveRejected, this, &WorkspacePresentation::moveRejected);
  connect(service_, &CompositorService::revisionChanged, this, [this] {
    const auto state = provider_ && service_->connected() ? provider_->numberedWorkspaces() : NumberedWorkspaceState{};
    eligible_ = state.eligible;
    slots_ = state.assignments;
    emit revisionChanged();
  });
}
void WorkspacePresentation::setWorkspaceDisplayCount(int count) {
  count = std::clamp(count, 1, 20);
  if (display_count_ == count) {
    return;
  }
  display_count_ = count;
  emit workspaceDisplayCountChanged();
  emit revisionChanged();
}
int WorkspacePresentation::firstVisibleWorkspaceRow() const {
  return qobject_cast<CompositorWorkspaceModel*>(service_->workspaces())->firstVisibleRow(display_count_);
}
void WorkspacePresentation::activateNumberedSlot(int slot) {
  if (eligible_ && slot > 0 && (provider_ != nullptr)) {
    provider_->activateNumberedSlot(slot);
  }
}
int WorkspacePresentation::activeNumericWorkspaceForOutput(const QString& output) const {
  const auto found =
      std::ranges::find_if(service_->snapshot().workspaces, [this, &output](const CompositorWorkspace& workspace) {
        return slots_.contains(workspace.id) && workspace.active && workspace.outputs.contains(output);
      });
  return found == service_->snapshot().workspaces.end() ? 0 : slots_.value(found->id);
}
QString WorkspacePresentation::numericWorkspaceVisualState(int slot) const {
  const auto found = std::ranges::find_if(service_->snapshot().workspaces, [this, slot](const auto& workspace) {
    return slots_.value(workspace.id) == slot;
  });
  if (found == service_->snapshot().workspaces.end()) {
    return QStringLiteral("empty");
  }
  if (found->focused) {
    return QStringLiteral("focused-active");
  }
  if (found->active) {
    return QStringLiteral("focused-inactive");
  }
  if (found->urgent) {
    return QStringLiteral("urgent");
  }
  if (!found->occupied.has_value()) {
    return QStringLiteral("inactive");
  }
  return *found->occupied ? QStringLiteral("occupied") : QStringLiteral("empty");
}
bool WorkspacePresentation::hasNavigableNumericWorkspaceAtOrBeyond(int slot) const {
  return std::ranges::any_of(service_->snapshot().workspaces, [this, slot](const CompositorWorkspace& workspace) {
    return slots_.value(workspace.id) >= slot &&
           (workspace.active || workspace.urgent || workspace.occupied.value_or(false));
  });
}
bool WorkspacePresentation::hasUrgentNumericWorkspaceAtOrBeyond(int slot) const {
  return std::ranges::any_of(service_->snapshot().workspaces, [this, slot](const CompositorWorkspace& workspace) {
    return slots_.value(workspace.id) >= slot && workspace.urgent;
  });
}
int WorkspacePresentation::firstUrgentNumericWorkspaceAtOrBeyond(int slot) const {
  int first = std::numeric_limits<int>::max();
  for (const CompositorWorkspace& workspace : service_->snapshot().workspaces) {
    if (slots_.value(workspace.id) >= slot && workspace.urgent) {
      first = std::min(first, slots_.value(workspace.id));
    }
  }
  return first == std::numeric_limits<int>::max() ? 0 : first;
}
bool WorkspacePresentation::hasUrgentNumericWorkspaceBefore(int slot) const {
  return std::ranges::any_of(service_->snapshot().workspaces, [this, slot](const CompositorWorkspace& workspace) {
    const int numeric_slot = slots_.value(workspace.id);
    return numeric_slot > 0 && numeric_slot < slot && workspace.urgent;
  });
}
int WorkspacePresentation::lastUrgentNumericWorkspaceBefore(int slot) const {
  int last = 0;
  for (const CompositorWorkspace& workspace : service_->snapshot().workspaces) {
    const int numeric_slot = slots_.value(workspace.id);
    if (numeric_slot > 0 && numeric_slot < slot && workspace.urgent) {
      last = std::max(last, numeric_slot);
    }
  }
  return last;
}

int WorkspacePresentation::viewportStart(const QString& output, int pan) const {
  const qint64 center = std::max(1, activeNumericWorkspaceForOutput(output) - ((display_count_ - 1) / 2));
  return static_cast<int>(std::clamp<qint64>(center + pan, 1, std::numeric_limits<int>::max() - display_count_ - 2));
}
QVariantList WorkspacePresentation::numberedSlots(int start, int count) const {
  QVariantList entries;
  if (!eligible_) {
    return entries;
  }
  count = std::clamp(count, 0, 24);
  for (int index = 0; index < count; ++index) {
    const qint64 slot = static_cast<qint64>(start) + index;
    if (slot <= 0 || slot > std::numeric_limits<int>::max()) {
      continue;
    }
    const auto number = static_cast<int>(slot);
    entries.append(QVariantMap{
        {QStringLiteral("slot"), number},
        {QStringLiteral("workspaceId"), slots_.key(number)},
        {QStringLiteral("visualState"), numericWorkspaceVisualState(number)},
    });
  }
  return entries;
}

bool WorkspacePresentation::overviewAvailable() const {
  return service_->connected() && service_->canListWorkspaces() && service_->canActivateWorkspaces() &&
         service_->canListWindows();
}

void WorkspacePresentation::setLayoutSubscribed(bool subscribed) {
  if (auto* provider = qobject_cast<WorkspaceLayoutProvider*>(service_->backend())) {
    provider->setLayoutSubscribed(subscribed && overviewAvailable());
  }
}

QVariantMap WorkspacePresentation::desktopLayout() const {
  const auto* provider = qobject_cast<WorkspaceLayoutProvider*>(service_->backend());
  if (!provider || !overviewAvailable() || !service_->snapshot().capabilities.window_workspace_membership) {
    return {};
  }
  const auto layout = provider->workspaceLayout();
  QRectF bounds;
  for (const auto& output : layout.outputs) {
    if (output.isValid()) {
      bounds |= output;
    }
  }
  if (!bounds.isValid()) {
    return {};
  }
  const auto normalize = [bounds](const QRectF& rect) {
    return QRectF((rect.x() - bounds.x()) / bounds.width(), (rect.y() - bounds.y()) / bounds.height(),
                  rect.width() / bounds.width(), rect.height() / bounds.height());
  };
  const auto* placer = qobject_cast<WorkspaceWindowPlacer*>(service_->backend());
  const auto caps = placer ? placer->placementCapabilities() : PlacementCapabilities{};
  QVariantList outputs;
  for (const auto& output : caps.outputs) {
    outputs.append(QVariantMap{{QStringLiteral("id"), output.id}, {QStringLiteral("usable"), output.usable}});
  }
  QVariantList monitors;
  for (const auto& output : layout.outputs) {
    if (output.isValid()) {
      monitors.append(normalize(output));
    }
  }
  QVariantMap placements;
  for (const auto& placement : layout.windows) {
    const auto* window = service_->windowCatalog().find(placement.window_id);
    if (!window || window->minimized || window->workspace_id != placement.workspace_id || !placement.rect.isValid() ||
        !std::ranges::any_of(layout.outputs, [&](const QRectF& output) { return output.intersects(placement.rect); })) {
      continue;
    }
    QVariantMap tiles;
    for (const auto& [output, rect] : caps.tile_targets.value(window->id).asKeyValueRange()) {
      tiles.insert(QString::number(output), rect);
    }
    // Preserve the full source rectangle. Each monitor clips its own portion.
    placements.insert(window->id,
                      QVariantMap{{QStringLiteral("rect"), normalize(placement.rect)},
                                  {QStringLiteral("policy"), static_cast<int>(caps.policies.value(window->id))},
                                  {QStringLiteral("tiles"), tiles},
                                  {QStringLiteral("stack"), placements.size()}});
  }
  return {{QStringLiteral("aspect"), bounds.width() / bounds.height()},
          {QStringLiteral("monitors"), monitors},
          {QStringLiteral("bounds"), bounds},
          {QStringLiteral("outputs"), outputs},
          {QStringLiteral("topology"), caps.topology},
          {QStringLiteral("placements"), placements}};
}

QVariantMap WorkspacePresentation::overview() const {
  const auto& snapshot = service_->snapshot();
  const bool membership = snapshot.capabilities.window_workspace_membership;
  const bool movable = overviewAvailable() && service_->canMoveWindows() && snapshot.workspaces.size() > 1;
  QHash<QString, QRectF> output_rects;
  for (const auto* screen : QGuiApplication::screens()) {
    output_rects.insert(screen->name(), screen->geometry());
  }

  QHash<QString, QVariantList> by_workspace;
  QVariantList other_windows;
  QHash<QString, QRectF> workspace_rects;
  auto workspaces = snapshot.workspaces + snapshot.special_workspaces;
  for (const auto& workspace : workspaces) {
    workspace_rects.insert(
        workspace.id,
        output_rects.value(membership && workspace.outputs.size() > 1 ? QString{} : workspace.outputs.value(0)));
  }

  for (const auto& window : service_->windowCatalog().windows()) {
    if (!window.operations.contains(WindowCommand::Activate)) {
      continue;
    }
    const QString workspace_id = membership ? window.workspace_id.value_or(QString{}) : QString{};
    const auto frame = workspace_rects.value(workspace_id);
    const QRectF rect = frame.intersected(window.layout_rect.value_or(QRectF{}));
    QRectF normalized;
    if (rect.isValid()) {
      normalized = QRectF((rect.x() - frame.x()) / frame.width(), (rect.y() - frame.y()) / frame.height(),
                          rect.width() / frame.width(), rect.height() / frame.height());
    }
    const auto toggle = window.minimized ? WindowCommand::Restore : WindowCommand::Minimize;
    const QVariantMap entry{
        {QStringLiteral("minimized"), window.minimized},
        {QStringLiteral("toggleCommand"), window.operations.contains(toggle) ? static_cast<int>(toggle) : -1},
        {QStringLiteral("closeCommand"),
         window.operations.contains(WindowCommand::Close) ? static_cast<int>(WindowCommand::Close) : -1},
        {QStringLiteral("id"), window.id},
        {QStringLiteral("title"), window.title.isEmpty() ? window.app_id : window.title},
        {QStringLiteral("appId"), window.app_id},
        {QStringLiteral("rect"), normalized},
        {QStringLiteral("workspaceId"), workspace_id},
        {QStringLiteral("movable"), movable && !workspace_id.isEmpty() && workspace_rects.contains(workspace_id)},
    };
    if (workspace_rects.contains(workspace_id)) {
      by_workspace[workspace_id].append(entry);
    } else {
      other_windows.append(entry);
    }
  }

  orderOverviewWorkspaces(workspaces, membership);

  QVariantList cards;
  for (const auto& workspace : workspaces) {
    cards.append(
        overviewCard(workspace, workspace_rects.value(workspace.id), by_workspace.value(workspace.id), membership));
  }
  return {{QStringLiteral("workspaces"), cards},
          {QStringLiteral("otherWindows"), other_windows},
          {QStringLiteral("interactive"), service_->canMoveWindows()},
          {QStringLiteral("membership"), membership}};
}

void WorkspacePresentation::orderOverviewWorkspaces(QList<CompositorWorkspace>& workspaces, bool membership) const {
  if (eligible_) {
    for (int slot = 1; slot <= 10; ++slot) {
      if (slots_.key(slot).isEmpty()) {
        workspaces.append(CompositorWorkspace{.display_name = QString::number(slot),
                                              .stable_order = slot,
                                              .occupied = membership ? std::optional(false) : std::nullopt});
      }
    }
    std::ranges::stable_sort(workspaces, {}, [this](const CompositorWorkspace& workspace) {
      return workspace.id.isEmpty() ? workspace.stable_order
                                    : slots_.value(workspace.id, std::numeric_limits<int>::max());
    });
  } else {
    std::ranges::stable_sort(workspaces, {}, &CompositorWorkspace::stable_order);
  }
}

QVariantMap WorkspacePresentation::overviewCard(const CompositorWorkspace& workspace, const QRectF& frame,
                                                const QVariantList& windows, bool membership) const {
  const bool synthetic = workspace.id.isEmpty();
  const int assigned_slot = eligible_ && !synthetic ? slots_.value(workspace.id) : 0;
  const int number = synthetic ? workspace.stable_order : assigned_slot;
  return {
      {QStringLiteral("key"),
       number > 0 ? QStringLiteral("slot:") + QString::number(number) : QStringLiteral("workspace:") + workspace.id},
      {QStringLiteral("id"), workspace.id},
      {QStringLiteral("slot"), synthetic ? workspace.stable_order : 0},
      {QStringLiteral("name"), workspace.display_name},
      {QStringLiteral("output"), membership && workspace.outputs.size() > 1 ? QString{} : workspace.outputs.value(0)},
      {QStringLiteral("active"), workspace.active},
      {QStringLiteral("focused"), workspace.focused},
      {QStringLiteral("actionable"), workspace.can_activate},
      {QStringLiteral("empty"), workspace.occupied == false},
      {QStringLiteral("countKnown"),
       membership && workspace.occupied.has_value() && (!*workspace.occupied || !windows.isEmpty())},
      {QStringLiteral("aspect"), frame.isValid() ? frame.width() / frame.height() : 1.6},
      {QStringLiteral("windows"), windows},
  };
}

bool WorkspacePresentation::activateOverviewWorkspace(const QString& workspace_id, int slot) {
  if (!overviewAvailable()) {
    return false;
  }
  if (workspace_id.isEmpty() && eligible_ && provider_ != nullptr && slot >= 1 && slot <= 10) {
    const QString existing_id = slots_.key(slot);
    if (!existing_id.isEmpty()) {
      return service_->tryActivateWorkspace(existing_id);
    }
    activateNumberedSlot(slot);
    return true;
  }
  return service_->tryActivateWorkspace(workspace_id);
}

quint32 WorkspacePresentation::placeOverviewWindow(const QString& id, const QString& source, const QString& destination,
                                                   quint32 output, quint32 topology, QPoint position) {
  auto* placer = qobject_cast<WorkspaceWindowPlacer*>(service_->backend());
  const auto* window = service_->windowCatalog().find(id);
  if (!overviewAvailable() || !service_->canMoveWindows() || !placer || !window || window->minimized ||
      window->workspace_id != source) {
    return 0;
  }
  return placer->requestPlacement(id, source, destination, output, topology, position);
}

quint32 WorkspacePresentation::moveOverviewWindow(const QString& id, const QString& source,
                                                  const QString& destination) {
  return overviewAvailable() ? service_->moveWindow(id, source, destination) : 0;
}

bool WorkspacePresentation::manageOverviewWindow(const QString& id, const QString& workspace, int command) {
  const auto* window = service_->windowCatalog().find(id);
  if (!overviewAvailable() || !service_->canMoveWindows() || !window ||
      window->workspace_id.value_or(QString{}) != workspace ||
      (command != static_cast<int>(WindowCommand::Close) &&
       command != static_cast<int>(window->minimized ? WindowCommand::Restore : WindowCommand::Minimize))) {
    return false;
  }
  return service_->commandWindow(id, command) == static_cast<int>(WindowCommandResult::Accepted);
}

bool WorkspacePresentation::activateOverviewWindow(const QString& window_id, const QString& workspace_id) {
  if (!overviewAvailable()) {
    return false;
  }
  const auto* window = service_->windowCatalog().find(window_id);
  if (window == nullptr || window->workspace_id.value_or(QString{}) != workspace_id ||
      !window->operations.contains(WindowCommand::Activate)) {
    return false;
  }
  if (window->minimized && window->operations.contains(WindowCommand::Restore)) {
    service_->commandWindow(window_id, static_cast<int>(WindowCommand::Restore));
  }
  return service_->commandWindow(window_id, static_cast<int>(WindowCommand::Activate)) ==
         static_cast<int>(WindowCommandResult::Accepted);
}

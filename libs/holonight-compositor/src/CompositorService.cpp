#include "CompositorService.h"

#include "CompositorBackend.h"
#include "WorkspaceWindowMover.h"

#include <algorithm>

CompositorService::CompositorService(QObject* parent) : CompositorService({}, parent) {}
CompositorService::CompositorService(std::unique_ptr<CompositorBackend> backend, QObject* parent)
    : QObject(parent), workspace_model_(this), toplevel_model_(this), backend_(std::move(backend)) {
  if (backend_) {
    if (auto* mover = qobject_cast<WorkspaceWindowMover*>(backend_.get())) {
      connect(&mover->moveEvents, &WorkspaceMoveEvents::rejected, this, &CompositorService::moveRejected);
    }
    connect(backend_.get(), &CompositorBackend::snapshotReady, this, &CompositorService::publishSnapshot);
  }
}
CompositorService::~CompositorService() = default;
QString CompositorService::activeWindowTitle(const QString& output) const {
  return snapshot_.active_windows.value(output).title;
}
QString CompositorService::activeWindowAppId(const QString& output) const {
  return snapshot_.active_windows.value(output).app_id;
}
QString CompositorService::activeWindowCategory(const QString& output) const {
  return snapshot_.active_windows.value(output).category;
}
bool CompositorService::isOutputEmpty(const QString& output) const {
  if (!snapshot_.capabilities.occupancy) {
    return false;
  }
  if (snapshot_.occupied_outputs.contains(output)) {
    return !snapshot_.occupied_outputs.value(output);
  }
  return std::ranges::none_of(snapshot_.workspaces, [&output](const CompositorWorkspace& workspace) {
    return workspace.outputs.contains(output) && workspace.active && workspace.occupied.value_or(true);
  });
}
void CompositorService::activateWorkspace(const QString& workspace_id) { (void)tryActivateWorkspace(workspace_id); }
bool CompositorService::tryActivateWorkspace(const QString& workspace_id) {
  if (!snapshot_.connected || !snapshot_.capabilities.workspace_activation || workspace_id.isEmpty()) {
    return false;
  }
  const auto is_target = [&workspace_id](const CompositorWorkspace& workspace) {
    return workspace.id == workspace_id && workspace.can_activate;
  };
  if (!std::ranges::any_of(snapshot_.workspaces, is_target) &&
      !std::ranges::any_of(snapshot_.special_workspaces, is_target)) {
    return false;
  }
  emit workspaceActivationRequested(workspace_id);
  if (backend_ != nullptr) {
    backend_->activateWorkspace(workspace_id);
  }
  return true;
}
WindowActivationResult CompositorService::requestWindowActivation(const WindowActivationRequest& request) {
  if (!isValidWindowActivationRequest(request)) {
    return WindowActivationResult::InvalidRequest;
  }
  if (!snapshot_.connected) {
    return WindowActivationResult::Disconnected;
  }
  if (!snapshot_.capabilities.window_activation || backend_ == nullptr) {
    return WindowActivationResult::Unsupported;
  }
  for (const auto& binding : agents_) {
    if (binding.request == request) {
      const auto result = commandWindow(binding.window_id, static_cast<int>(WindowCommand::Activate));
      return result == static_cast<int>(WindowCommandResult::Accepted) ? WindowActivationResult::Accepted
                                                                       : WindowActivationResult::Failed;
    }
  }
  return backend_->requestWindowActivation(request);
}
bool CompositorService::canMoveWindows() const {
  const auto* mover = qobject_cast<WorkspaceWindowMover*>(backend_.get());
  return connected() && snapshot_.capabilities.window_workspace_membership && mover && mover->workspaceMovesAvailable();
}

quint32 CompositorService::moveWindow(const QString& id, const QString& source, const QString& destination) {
  const auto* window = window_catalog_.find(id);
  if (!canMoveWindows() || !window || window->workspace_id != source || source.isEmpty() || destination.isEmpty() ||
      source == destination || !std::ranges::contains(snapshot_.workspaces, source, &CompositorWorkspace::id) ||
      !std::ranges::contains(snapshot_.workspaces, destination, &CompositorWorkspace::id)) {
    return 0;
  }
  return qobject_cast<WorkspaceWindowMover*>(backend_.get())->requestWorkspaceMove(id, source, destination);
}

int CompositorService::commandWindow(const QString& identifier, int command) {
  if (command < static_cast<int>(WindowCommand::Activate) || command > static_cast<int>(WindowCommand::Close)) {
    return static_cast<int>(WindowCommandResult::Unsupported);
  }
  const auto operation = static_cast<WindowCommand>(command);
  const auto result = window_catalog_.validate(identifier, operation, snapshot_.connected);
  if (result != WindowCommandResult::Accepted) {
    return static_cast<int>(result);
  }
  return static_cast<int>(backend_ ? backend_->requestWindowCommand(identifier, operation)
                                   : WindowCommandResult::Unsupported);
}
void CompositorService::start() {
  if (backend_ != nullptr) {
    backend_->start();
  } else {
    publishSnapshot({.diagnostic = QStringLiteral("No compositor integration available")});
  }
}
void CompositorService::publishSnapshot(CompositorSnapshot snapshot) {
  if (!snapshot.connected) {
    snapshot.capabilities = {};
    snapshot.focused_output.clear();
    snapshot.workspaces.clear();
    snapshot.special_workspaces.clear();
    snapshot.windows.clear();
    snapshot.active_windows.clear();
    snapshot.occupied_outputs.clear();
  }
  if (!snapshot.capabilities.window_listing) {
    snapshot.windows.clear();
  }
  std::ranges::stable_sort(snapshot.workspaces, {}, &CompositorWorkspace::stable_order);
  QList<CompositorWorkspace> rows = snapshot.workspaces;
  workspace_model_.replaceTransactional(std::move(rows), [this, snapshot = std::move(snapshot)] mutable {
    snapshot_ = std::move(snapshot);
    agents_.removeIf([this](QHash<QString, AgentBinding>::iterator entry) {
      return std::ranges::none_of(snapshot_.windows, [&](const auto& window) {
        return window.id == entry->window_id && entry->request.process_lineage.contains(window.pid);
      });
    });
    window_catalog_.replace(snapshot_.windows);
    toplevel_model_.replace(snapshot_.windows);
  });
  ++revision_;
  emit revisionChanged();
}

bool CompositorService::bindAgent(const QString& session_id, const QString& provider, const QString& icon,
                                  const WindowActivationRequest& request) {
  QList<WindowActivationCandidate> candidates;
  for (const auto& window : snapshot_.windows) {
    candidates.append({.pid = window.pid, .title = window.title});
  }
  const auto match = resolveWindowActivation(request, candidates);
  if (!match.candidate_index || session_id.isEmpty() || icon.isEmpty()) {
    return false;
  }
  const auto& window = snapshot_.windows.at(*match.candidate_index);
  if (window.id.isEmpty()) {
    return false;
  }
  agents_.insert(session_id, {.window_id = window.id, .provider = provider, .icon = icon, .request = request});
  ++revision_;
  emit revisionChanged();
  return true;
}

void CompositorService::removeAgent(const QString& session_id) {
  if (agents_.remove(session_id)) {
    ++revision_;
    emit revisionChanged();
  }
}

void CompositorService::clearAgents() {
  if (!agents_.isEmpty()) {
    agents_.clear();
    ++revision_;
    emit revisionChanged();
  }
}

QVariantMap CompositorService::activeAgent(const QString& output) const {
  if (agents_.isEmpty() || !snapshot_.active_windows.contains(output)) {
    return {};
  }
  const auto active = snapshot_.active_windows.value(output);
  QString window_id;
  int matches = 0;
  for (const auto& window : snapshot_.windows) {
    if (!window.outputs.contains(output) || window.app_id != active.app_id || window.title != active.title) {
      continue;
    }
    if (window.activated) {
      matches = 1;
      window_id = window.id;
      break;
    }
    ++matches;
    window_id = window.id;
  }
  if (matches != 1) {
    return {};
  }
  QVariantMap result;
  for (const auto& binding : agents_) {
    if (binding.window_id != window_id) {
      continue;
    }
    if (!result.isEmpty()) {
      return {};
    }
    result = {{QStringLiteral("provider"), binding.provider}, {QStringLiteral("icon"), binding.icon}};
  }
  return result;
}

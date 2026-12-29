#include "NotificationService.h"

#include "CompositorService.h"
#include "ConfigService.h"
#include "NotificationFilter.h"
#include "NotificationPolicy.h"
#include "NotificationRuleModel.h"
#include "NotificationStore.h"

#include <QDateTime>
#include <QGuiApplication>
#include <QScreen>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <algorithm>
#include <limits>
#include <utility>

// Reconcile rows by ID so a changed preview or member count keeps its QML delegate.
class ToastListModel : public QAbstractListModel {
 public:
  ToastListModel(QHash<int, QByteArray> roles, QObject* parent)
      : QAbstractListModel(parent), roles_(std::move(roles)) {}

  [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override {
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
  }

  [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override {
    if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size()) {
      return {};
    }
    return rows_.at(index.row()).second.value(QString::fromLatin1(roles_.value(role)));
  }

  [[nodiscard]] QHash<int, QByteArray> roleNames() const override { return roles_; }

  using Row = QPair<uint32_t, QVariantMap>;

  void sync(const QList<Row>& rows) {
    QSet<uint32_t> ids;
    ids.reserve(rows.size());
    for (const auto& row : rows) {
      ids.insert(row.first);
    }
    for (int row = rowCount() - 1; row >= 0; --row) {
      if (!ids.contains(rows_.at(row).first)) {
        beginRemoveRows({}, row, row);
        rows_.removeAt(row);
        endRemoveRows();
      }
    }
    // Existing IDs keep their relative order. New groups append, while new
    // members are inserted in arrival order, including when queues merge.
    for (int row = 0; row < rows.size(); ++row) {
      const Row& entry = rows.at(row);
      if (row >= rows_.size() || rows_.at(row).first != entry.first) {
        beginInsertRows({}, row, row);
        rows_.insert(row, entry);
        endInsertRows();
      } else if (rows_.at(row).second != entry.second) {
        rows_.replace(row, entry);
        emit dataChanged(index(row), index(row));
      }
    }
  }

 private:
  QHash<int, QByteArray> roles_;
  QList<Row> rows_;
};

namespace {

constexpr QLatin1StringView kShellAppName{"HoloNight Shell"};

QString displayIcon(const QString& app_name, const QString& app_icon) {
  if (app_name == kShellAppName && (app_icon.isEmpty() || app_icon == QStringLiteral("holonight-shell"))) {
    return QStringLiteral("qrc:/HolonightShell/holonight-shell.svg");
  }
  return app_icon;
}

// Per-monitor visible filter: accepts a source row only when its monitor matches and its
// lifecycle is Visible. Overriding filterAcceptsRow lets us combine the two predicates that a
// stock single-role QSortFilterProxyModel cannot. No Q_OBJECT needed — only the virtual is
// overridden and no new meta members are introduced.
class NotificationVisibleFilterModel : public QSortFilterProxyModel {
 public:
  NotificationVisibleFilterModel(QString monitor_name, QObject* parent)
      : QSortFilterProxyModel(parent), monitor_name_(std::move(monitor_name)) {}

 protected:
  [[nodiscard]] bool filterAcceptsRow(int source_row, const QModelIndex& source_parent) const override {
    const QModelIndex idx = sourceModel()->index(source_row, 0, source_parent);
    if (!idx.isValid()) {
      return false;
    }
    const QString monitor = idx.data(NotificationService::MonitorRole).toString();
    const int lifecycle = idx.data(NotificationService::LifecycleRole).toInt();
    return monitor == monitor_name_ && lifecycle == static_cast<int>(NotifLifecycle::Visible);
  }

 private:
  QString monitor_name_;
};

QString toastIdentity(const NotificationData& data) {
  const QString desktop_entry =
      NotificationRuleModel::normalizedDesktopEntryId(data.hints.value(QStringLiteral("desktop-entry")).toString());
  if (!desktop_entry.isEmpty()) {
    return QStringLiteral("desktop:") + desktop_entry;
  }
  const QString app_name = data.app_name.trimmed();
  return app_name.isEmpty() ? QString{} : QStringLiteral("name:") + app_name;
}

QString accentKindString(NotifAccentKind accent) {
  switch (accent) {
    case NotifAccentKind::Critical:
      return QStringLiteral("critical");
    case NotifAccentKind::Blue:
      return QStringLiteral("blue");
    case NotifAccentKind::Violet:
      return QStringLiteral("violet");
    case NotifAccentKind::Cyan:
      break;
  }
  return QStringLiteral("cyan");
}

QVariantList actionsToVariant(const QList<NotifAction>& actions) {
  QVariantList list;
  list.reserve(actions.size());
  for (const NotifAction& action : actions) {
    QVariantMap entry;
    entry.insert(QStringLiteral("key"), action.key);
    entry.insert(QStringLiteral("label"), action.label);
    list.append(entry);
  }
  return list;
}

}  // namespace

NotificationService::NotificationService(  // NOLINT(readability-function-cognitive-complexity)
    ConfigService* config, CompositorService* compositor, NotificationRuleModel* rule_model, QObject* parent)
    : QAbstractListModel(parent), config_(config), compositor_(compositor), rule_model_(rule_model) {
  if (config_ != nullptr) {
    default_timeout_ms_ = config_->notifications().default_timeout_ms;
    max_visible_ = config_->notifications().max_visible;
    history_config_ = config_->notificationHistory();
    connect(config_, &ConfigService::notificationsChanged, this, &NotificationService::onConfigChanged);
    connect(config_, &ConfigService::notificationHistoryChanged, this, [this] {
      if (config_ != nullptr) {
        history_config_ = config_->notificationHistory();
        ensureHistoryStore();
        if (store_ != nullptr) {
          store_->updateConfig(history_config_);
        }
        if (runEviction()) {
          const int old_count = unread_count_;
          recomputeUnreadCount();
          if (unread_count_ != old_count) {
            emit unreadCountChanged();
          }
          if (store_ != nullptr) {
            store_->persist(history_);
          }
        }
        emit historyChanged();
      }
    });
  }

  ensureHistoryStore();
  if (store_ != nullptr) {
    // Age-evict stale entries loaded from disk; all survivors are pre-marked read.
    const bool evicted_on_load = runEviction();
    for (NotificationHistoryItem& item : history_) {
      item.read = true;
    }
    unread_count_ = 0;
    if (evicted_on_load) {
      store_->persist(history_);
    }
  }
}

void NotificationService::ensureHistoryStore() {
  if (!history_config_.enabled || store_ != nullptr) {
    return;
  }
  store_ = new NotificationStore(history_config_, this);
  history_ = store_->load();
  for (auto& item : history_) {
    item.history_id = QString::number(next_history_id_++);
  }
  connect(store_, &NotificationStore::writeCompleted, this, [this] {
    if (runEviction()) {
      const int old_count = unread_count_;
      recomputeUnreadCount();
      if (unread_count_ != old_count) {
        emit unreadCountChanged();
      }
      if (store_ != nullptr) {
        store_->persist(history_);
      }
      emit historyChanged();
    }
  });
}

int NotificationService::rowCount(const QModelIndex& parent) const {
  if (parent.isValid()) {
    return 0;
  }
  return static_cast<int>(row_order_.size());
}

QVariant NotificationService::data(const QModelIndex& index, int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= row_order_.size()) {
    return {};
  }
  const uint32_t notif_id = row_order_.at(index.row());
  const auto found = all_notifications_.constFind(notif_id);
  if (found == all_notifications_.constEnd()) {
    return {};
  }
  const NotificationData& notif = *found;

  switch (role) {
    case NotifIdRole:
      return notif.id;
    case SummaryRole:
      return notif.summary;
    case BodyRole:
      return notif.body;
    case AppIconRole:
      return displayIcon(notif.app_name, notif.app_icon);
    case ActionsRole:
      return actionsToVariant(notif.actions);
    case HasDefaultActionRole:
      return notif.has_default_action;
    case AccentKindRole:
      return accentKindString(notif.accent);
    case UrgencyRole:
      return static_cast<int>(notif.urgency);
    case IsResidentRole:
      return notif.is_resident;
    case MonitorRole:
      return notif.monitor_name;
    case LifecycleRole:
      return static_cast<int>(notif.lifecycle);
    case CreatedAtMsRole:
      return notif.created_at_ms;
    default:
      return {};
  }
}

QHash<int, QByteArray> NotificationService::roleNames() const {
  static const QHash<int, QByteArray> kRoles{
      {NotifIdRole, "notifId"},       {SummaryRole, "summary"},     {BodyRole, "body"},
      {AppIconRole, "appIcon"},       {ActionsRole, "actions"},     {HasDefaultActionRole, "hasDefaultAction"},
      {AccentKindRole, "accentKind"}, {UrgencyRole, "urgency"},     {IsResidentRole, "isResident"},
      {MonitorRole, "monitorName"},   {LifecycleRole, "lifecycle"}, {CreatedAtMsRole, "createdAtMs"},
  };
  return kRoles;
}

uint32_t NotificationService::addOrReplace(NotificationData data) {
  // Auto-populate rule model before filtering (REQ-F-NH06: even suppressed notifications register the app).
  if (rule_model_ != nullptr && !data.bypass_filter) {
    rule_model_->ensureApp(data);
  }

  // Apply DND + per-app filter. Critical urgency always passes (REQ-F-NH16 > REQ-F-NH10).
  if (!data.bypass_filter && rule_model_ != nullptr &&
      evaluateFilter(data, dnd_enabled_, rule_model_->rules()) == FilterDecision::Suppress) {
    return 0;
  }

  data.accent = accentForData(data, rule_model_ != nullptr && rule_model_->isChatApp(data));
  data.effective_timeout_ms = effectiveTimeoutMs(data, default_timeout_ms_);

  // Replace path: data.id carries the caller's replaces_id.
  if (data.id != 0) {
    const auto existing = all_notifications_.constFind(data.id);
    if (existing != all_notifications_.constEnd()) {
      // A replacement keeps its monitor, group, and arrival order.
      data.monitor_name = existing->monitor_name;
      data.lifecycle = existing->lifecycle;
      data.created_at_ms = existing->created_at_ms;
      all_notifications_.insert(data.id, data);
      // Replace resets the auto-dismiss timer for a still-visible notification (REQ-F-018).
      if (data.lifecycle == NotifLifecycle::Visible) {
        stopTimeout(data.id);
        armTimeout(data.id);
      }
      const int row = rowForId(data.id);
      if (row >= 0) {
        const QModelIndex idx = index(row);
        emit dataChanged(idx, idx);
      }
      syncToastGroups(data.monitor_name);
      emit notificationUpdated(data.id);
      return data.id;
    }
  }

  // New notification.
  const uint32_t notif_id = allocateNotificationId();
  if (notif_id == 0) {
    return 0;
  }
  data.id = notif_id;
  data.created_at_ms = QDateTime::currentMSecsSinceEpoch();
  if (data.monitor_name.isEmpty()) {
    data.monitor_name = resolveMonitorName();
  }

  const int new_row = static_cast<int>(row_order_.size());
  beginInsertRows({}, new_row, new_row);
  all_notifications_.insert(notif_id, data);
  row_order_.append(notif_id);
  endInsertRows();

  place(notif_id, data.monitor_name);
  emit notificationAdded(notif_id, data.monitor_name);
  return notif_id;
}

// The per-monitor maps and the id→data hash are addressed with operator[] for its
// get-or-default-insert semantics (a missing monitor key yields a fresh empty list); the ids
// are always known-present, so the bounds-access check does not apply.
// NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
uint32_t NotificationService::matchingGroup(const QList<uint32_t>& groups, const QString& identity) const {
  if (!identity.isEmpty()) {
    for (uint32_t group_id : groups) {
      if (toast_groups_.value(group_id).identity == identity) {
        return group_id;
      }
    }
  }
  return 0;
}

uint32_t NotificationService::previewId(uint32_t group_id) const {
  const auto& members = toast_groups_.constFind(group_id)->members;
  for (uint32_t member : members) {
    if (all_notifications_.constFind(member)->urgency == NotifUrgency::Critical) {
      return member;
    }
  }
  return members.front();
}

void NotificationService::setToastLifecycle(uint32_t notif_id, NotifLifecycle lifecycle) {
  all_notifications_[notif_id].lifecycle = lifecycle;
  if (lifecycle == NotifLifecycle::Visible) {
    armTimeout(notif_id);
  } else {
    stopTimeout(notif_id);
  }
  emitRowChangedForId(notif_id);
}

void NotificationService::place(uint32_t notif_id, const QString& monitor_name) {
  auto& visible = visible_by_monitor_[monitor_name];
  auto& queue = queue_by_monitor_[monitor_name];
  const auto& notif = *all_notifications_.constFind(notif_id);
  const auto urgency = notif.urgency;
  const QString identity = toastIdentity(notif);

  uint32_t group_id = matchingGroup(visible, identity);
  if (group_id != 0) {
    toast_groups_[group_id].members.prepend(notif_id);
    group_by_notification_.insert(notif_id, group_id);
    setToastLifecycle(notif_id, NotifLifecycle::Visible);
    syncToastGroups(monitor_name);
    return;
  }

  QHash<uint32_t, NotifUrgency> visible_urgencies;
  for (uint32_t visible_id : std::as_const(visible)) {
    visible_urgencies.insert(visible_id, all_notifications_.constFind(previewId(visible_id))->urgency);
  }
  // A critical arrival can take a slot even when this app has queued work.
  const bool can_preempt =
      urgency == NotifUrgency::Critical &&
      std::ranges::any_of(visible_urgencies, [](NotifUrgency visible) { return visible != NotifUrgency::Critical; });
  if (visible.size() >= max_visible_ && !can_preempt) {
    group_id = matchingGroup(queue, identity);
    if (group_id != 0) {
      toast_groups_[group_id].members.prepend(notif_id);
      group_by_notification_.insert(notif_id, group_id);
      setToastLifecycle(notif_id, NotifLifecycle::Queued);
      emit queueChanged(monitor_name);
      return;
    }
  }

  toast_groups_.insert(notif_id, {.monitor = monitor_name, .identity = identity, .members = {notif_id}});
  group_by_notification_.insert(notif_id, notif_id);
  const auto decision = placeNotification(visible, queue, notif_id, urgency, visible_urgencies, max_visible_);
  if (decision.bumped_id != 0) {
    auto& bumped = toast_groups_[decision.bumped_id];
    bumped.hovered = false;
    for (uint32_t member : std::as_const(bumped.members)) {
      setToastLifecycle(member, NotifLifecycle::Queued);
    }
  }
  setToastLifecycle(notif_id, decision.lifecycle);
  syncToastGroups(monitor_name);
  if (decision.queue_changed) {
    emit queueChanged(monitor_name);
  }
}

void NotificationService::promoteFromQueue(const QString& monitor_name) {
  auto& visible = visible_by_monitor_[monitor_name];
  auto& queue = queue_by_monitor_[monitor_name];
  while (!queue.isEmpty() && visible.size() < max_visible_) {
    const uint32_t group_id = queue.takeFirst();
    const auto& group = *toast_groups_.constFind(group_id);
    const auto members = group.members;
    const uint32_t match = matchingGroup(visible, group.identity);
    if (match == 0) {
      visible.append(group_id);
    } else {
      auto& dest = toast_groups_[match].members;
      dest.append(members);
      std::ranges::sort(dest, [this](uint32_t lhs, uint32_t rhs) { return rowForId(lhs) > rowForId(rhs); });
      for (uint32_t member : members) {
        group_by_notification_.insert(member, match);
      }
      removeToastGroup(group_id);
    }
    for (uint32_t member : members) {
      setToastLifecycle(member, NotifLifecycle::Visible);
    }
  }
}

void NotificationService::removeToastGroup(uint32_t group_id) {
  const ToastGroup group = toast_groups_.take(group_id);
  visible_by_monitor_[group.monitor].removeOne(group_id);
  queue_by_monitor_[group.monitor].removeOne(group_id);
  if (group.model != nullptr) {
    group.model->deleteLater();
  }
}

void NotificationService::closeNotification(uint32_t notif_id, NotifCloseReason reason, bool promote) {
  const auto found = all_notifications_.constFind(notif_id);
  if (found == all_notifications_.constEnd()) {
    return;  // unknown id: no-op, no signal (matches CloseNotification spec)
  }
  const QString monitor_name = found->monitor_name;

  // Build history item before erasing from the map (reference would dangle after remove).
  const bool write_history = history_config_.enabled && store_ != nullptr &&
                             !found->hints.value(QStringLiteral("transient")).toBool() &&
                             (reason == NotifCloseReason::Expired || reason == NotifCloseReason::Closed);
  NotificationHistoryItem hist_item;
  if (write_history) {
    hist_item.history_id = QString::number(next_history_id_++);
    hist_item.id = found->id;
    hist_item.app_name = found->app_name;
    hist_item.summary = found->summary;
    hist_item.body = found->body;
    hist_item.app_icon = found->app_icon;
    hist_item.app_class = found->hints.value(QStringLiteral("desktop-entry")).toString();
    hist_item.urgency = static_cast<int>(found->urgency);
    hist_item.timestamp_ms = QDateTime::currentMSecsSinceEpoch();
    hist_item.closed_reason = static_cast<int>(reason);
    hist_item.read = false;
    hist_item.actions = found->actions;
  }

  stopTimeout(notif_id);
  const uint32_t group_id = group_by_notification_.take(notif_id);
  if (group_id != 0 && toast_groups_[group_id].members.removeOne(notif_id) &&
      toast_groups_[group_id].members.isEmpty()) {
    removeToastGroup(group_id);
  }

  const int row = rowForId(notif_id);
  if (row >= 0) {
    beginRemoveRows({}, row, row);
    row_order_.removeAt(row);
    all_notifications_.remove(notif_id);
    endRemoveRows();
  } else {
    all_notifications_.remove(notif_id);
  }

  emit notificationClosed(notif_id, static_cast<uint>(reason));
  if (promote) {
    promoteFromQueue(monitor_name);
    syncToastGroups(monitor_name);
    emit queueChanged(monitor_name);
  }

  if (write_history) {
    history_.append(hist_item);
    runEviction();
    recomputeUnreadCount();
    emit unreadCountChanged();
    store_->persist(history_);
    emit historyChanged();
  }
}

void NotificationService::armTimeout(uint32_t notif_id) {
  NotificationData& notif = all_notifications_[notif_id];
  notif.remaining_timeout_ms = notif.effective_timeout_ms;
  if (notif.effective_timeout_ms <= 0) {
    return;  // 0 / -1 → never auto-expires (REQ-F-015, REQ-F-016)
  }
  QTimer* timer = timers_.value(notif_id, nullptr);
  if (timer == nullptr) {
    timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this,
            [this, notif_id] { closeNotification(notif_id, NotifCloseReason::Expired); });
    timers_.insert(notif_id, timer);
  }
  timer->setInterval(notif.effective_timeout_ms);
  if (!toast_groups_.value(group_by_notification_.value(notif_id)).hovered) {
    timer->start();
  }
}

void NotificationService::stopTimeout(uint32_t notif_id) {
  QTimer* timer = timers_.take(notif_id);
  if (timer != nullptr) {
    timer->stop();
    timer->deleteLater();
  }
}

void NotificationService::invokeAction(uint notif_id, const QString& action_key) {
  const auto found = all_notifications_.constFind(notif_id);
  if (found == all_notifications_.constEnd()) {
    return;
  }
  // Read residency before closing — closeNotification() erases the entry.
  const bool resident = found->is_resident;
  emit actionInvoked(notif_id, action_key);
  if (!resident) {
    closeNotification(notif_id, NotifCloseReason::Closed);
  }
}

void NotificationService::dismiss(uint notif_id) { closeNotification(notif_id, NotifCloseReason::Dismissed); }

void NotificationService::requestClose(uint32_t notif_id) { closeNotification(notif_id, NotifCloseReason::Closed); }

bool NotificationService::hasNotificationsForMonitor(const QString& monitor_name) const {
  return !visible_by_monitor_.value(monitor_name).isEmpty() || !queue_by_monitor_.value(monitor_name).isEmpty();
}

void NotificationService::hoverEntered(uint notif_id) {
  if (!all_notifications_.contains(notif_id)) {
    return;
  }
  QTimer* timer = timers_.value(notif_id, nullptr);
  if (timer != nullptr && timer->isActive()) {
    all_notifications_[notif_id].remaining_timeout_ms = std::max(1, timer->remainingTime());
    timer->stop();
  }
}

void NotificationService::hoverLeft(uint notif_id) {
  if (!all_notifications_.contains(notif_id)) {
    return;
  }
  QTimer* timer = timers_.value(notif_id, nullptr);
  const int remaining = all_notifications_[notif_id].remaining_timeout_ms;
  if (timer != nullptr && !timer->isActive() && remaining > 0) {
    timer->setInterval(remaining);
    timer->start();
  }
}

void NotificationService::emitRowChangedForId(uint32_t notif_id) {
  const int row = rowForId(notif_id);
  if (row >= 0) {
    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx);
  }
}

QAbstractItemModel* NotificationService::visibleModelForMonitor(const QString& monitor_name) {
  const auto cached = visible_models_.constFind(monitor_name);
  if (cached != visible_models_.constEnd()) {
    return *cached;
  }
  auto* proxy = new NotificationVisibleFilterModel(monitor_name, this);
  proxy->setSourceModel(this);
  visible_models_.insert(monitor_name, proxy);
  return proxy;
}

QAbstractItemModel* NotificationService::toastGroupsForMonitor(const QString& monitor_name) {
  if (auto* model = toast_models_.value(monitor_name)) {
    return model;
  }
  auto* model = new ToastListModel(
      {{GroupIdRole, "groupId"}, {PreviewRole, "preview"}, {MembersRole, "members"}, {MemberCountRole, "memberCount"}},
      this);
  toast_models_.insert(monitor_name, model);
  syncToastGroups(monitor_name);
  return model;
}

void NotificationService::syncToastGroups(const QString& monitor_name) {
  auto* model = toast_models_.value(monitor_name);
  if (model == nullptr) {
    return;
  }
  const auto roles = roleNames();
  QList<ToastListModel::Row> groups;
  for (uint32_t group_id : visible_by_monitor_.value(monitor_name)) {
    auto& group = toast_groups_[group_id];
    if (group.model == nullptr) {
      group.model = new ToastListModel(roles, this);
    }
    const uint32_t preview_id = previewId(group_id);
    QVariantMap preview;
    QList<ToastListModel::Row> members;
    for (uint32_t member : std::as_const(group.members)) {
      const QModelIndex row = index(rowForId(member));
      QVariantMap entry;
      for (auto role = roles.cbegin(); role != roles.cend(); ++role) {
        entry.insert(QString::fromLatin1(role.value()), row.data(role.key()));
      }
      if (member == preview_id) {
        preview = entry;
      }
      members.append({member, entry});
    }
    group.model->sync(members);
    groups.append({group_id,
                   {{QStringLiteral("groupId"), group_id},
                    {QStringLiteral("preview"), preview},
                    {QStringLiteral("members"), QVariant::fromValue<QAbstractItemModel*>(group.model)},
                    {QStringLiteral("memberCount"), static_cast<int>(members.size())}}});
  }
  model->sync(groups);
}

void NotificationService::dismissGroup(uint group_id) {
  const auto group = toast_groups_.value(group_id);
  for (uint32_t notif_id : group.members) {
    closeNotification(notif_id, NotifCloseReason::Dismissed, false);
  }
  if (!group.members.isEmpty()) {
    promoteFromQueue(group.monitor);
    syncToastGroups(group.monitor);
    emit queueChanged(group.monitor);
  }
}

void NotificationService::setGroupHovered(uint group_id, bool hovered) {
  auto group = toast_groups_.find(group_id);
  if (group == toast_groups_.end() || group->hovered == hovered ||
      !visible_by_monitor_.value(group->monitor).contains(group_id)) {
    return;
  }
  group->hovered = hovered;
  for (uint32_t member : std::as_const(group->members)) {
    if (hovered) {
      hoverEntered(member);
    } else {
      hoverLeft(member);
    }
  }
}

// NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)

int NotificationService::rowForId(uint32_t notif_id) const { return static_cast<int>(row_order_.indexOf(notif_id)); }

uint32_t NotificationService::allocateNotificationId() {
  for (uint64_t attempts = 0; attempts <= std::numeric_limits<uint32_t>::max(); ++attempts) {
    const uint32_t candidate = next_id_++;
    if (next_id_ == 0) {
      next_id_ = 1;
    }
    if (candidate != 0 && !all_notifications_.contains(candidate) && !toast_groups_.contains(candidate)) {
      return candidate;
    }
  }
  return 0;
}

QString NotificationService::resolveMonitorName() const {
  if (compositor_ != nullptr && compositor_->connected() && compositor_->hasFocusedOutput()) {
    const QString focused = compositor_->focusedOutput();
    if (!focused.isEmpty()) {
      return focused;
    }
  }
  if (qobject_cast<QGuiApplication*>(QCoreApplication::instance()) != nullptr) {
    if (QScreen* primary = QGuiApplication::primaryScreen()) {
      return primary->name();
    }
  }
  return {};
}

QString NotificationService::unreadAppNames() const {
  QStringList names;
  for (const NotificationHistoryItem& item : history_) {
    if (!item.read) {
      QString display = item.app_name;
      if (display.isEmpty()) {
        display = item.app_class;
      }
      if (display.isEmpty()) {
        display = item.summary;
      }
      if (!display.isEmpty() && !names.contains(display)) {
        names.append(display);
      }
    }
  }
  names.sort(Qt::CaseInsensitive);
  return names.join(QStringLiteral(", "));
}

QList<const NotificationHistoryItem*> NotificationService::newestFirst() const {
  QList<const NotificationHistoryItem*> sorted;
  sorted.reserve(history_.size());
  for (auto it = history_.crbegin(); it != history_.crend(); ++it) {
    sorted.append(&*it);
  }
  std::ranges::stable_sort(sorted, std::greater{}, &NotificationHistoryItem::timestamp_ms);
  return sorted;
}

QVariantList NotificationService::recentHistory(int maxItems) const {
  if (maxItems <= 0) {
    return {};
  }
  QVariantList result;
  for (const auto* item : newestFirst()) {
    result.append(QVariantMap{{"appName", item->app_name},
                              {"appIcon", displayIcon(item->app_name, item->app_icon)},
                              {"latestSummary", item->summary},
                              {"latestBody", item->body},
                              {"latestTimestampMs", item->timestamp_ms}});
    if (result.size() == maxItems) {
      break;
    }
  }
  return result;
}

QVariantList NotificationService::recentHistoryGrouped(int maxGroups) const {
  return groupedHistory(std::max(0, maxGroups), false);
}

QVariantList NotificationService::historyByDay() const { return groupedHistory(-1, true); }

void NotificationService::removeHistoryEntries(const QStringList& historyIds) {
  const QSet<QString> ids(historyIds.cbegin(), historyIds.cend());
  if (!history_.removeIf([&ids](const NotificationHistoryItem& item) { return ids.contains(item.history_id); })) {
    return;
  }
  const int old_count = unread_count_;
  recomputeUnreadCount();
  store_->persist(history_);
  if (old_count != unread_count_) {
    emit unreadCountChanged();
  }
  emit historyChanged();
}

void NotificationService::clearHistory() {
  if (history_.isEmpty()) {
    return;
  }
  history_.clear();
  if (store_ != nullptr) {
    store_->persist(history_);
  }
  if (unread_count_ != 0) {
    unread_count_ = 0;
    emit unreadCountChanged();
  }
  emit historyChanged();
}

QVariantList NotificationService::groupedHistory(int max_groups, bool split_by_day) const {
  const auto today = QDate::currentDate();
  struct Group {
    const NotificationHistoryItem* latest;
    QString app_icon;
    bool today;
    int total_count{0};
    int unread_count{0};
    QVariantList members{};
  };
  QHash<std::pair<bool, QString>, qsizetype> positions;
  QList<Group> groups;
  for (const auto* item : newestFirst()) {
    const bool is_today = QDateTime::fromMSecsSinceEpoch(item->timestamp_ms).date() == today;
    const auto key = std::make_pair(split_by_day && is_today, item->app_name);
    const auto found = positions.constFind(key);
    if (found == positions.constEnd()) {
      if (max_groups >= 0 && groups.size() >= max_groups) {
        continue;
      }
      positions.insert(key, groups.size());
      groups.append(Group{.latest = item, .app_icon = {}, .today = is_today});
    }
    auto& group = groups[positions.value(key)];
    const auto icon = displayIcon(item->app_name, item->app_icon);
    if (group.app_icon.isEmpty()) {
      group.app_icon = icon;
    }
    ++group.total_count;
    group.unread_count += item->read ? 0 : 1;
    if (split_by_day) {
      QVariantMap member{{"historyId", item->history_id},
                         {"latestSummary", item->summary},
                         {"latestBody", item->body},
                         {"latestTimestampMs", item->timestamp_ms}};
      if (item->app_name == kShellAppName || item->app_name == QStringLiteral("Bluetooth")) {
        member.insert(QStringLiteral("appIcon"), icon);
      }
      group.members.append(member);
    }
  }

  QVariantList result;
  result.reserve(groups.size());
  for (const auto& group : std::as_const(groups)) {
    result.append(QVariantMap{{"appName", group.latest->app_name},
                              {"appIcon", group.app_icon},
                              {"unreadCount", group.unread_count},
                              {"latestSummary", group.latest->summary},
                              {"latestBody", group.latest->body},
                              {"latestTimestampMs", group.latest->timestamp_ms},
                              {"totalCount", group.total_count},
                              {"today", group.today},
                              {"members", group.members}});
  }
  return result;
}

void NotificationService::setDndEnabled(bool enabled) {
  if (dnd_enabled_ == enabled) {
    return;
  }
  dnd_enabled_ = enabled;
  emit dndEnabledChanged();
}

void NotificationService::setDaemonConflict(const QString& owner) {
  daemon_conflict_ = true;
  daemon_conflict_owner_ = owner;
  emit daemonConflictChanged();
}

void NotificationService::onConfigChanged() {
  if (config_ == nullptr) {
    return;
  }
  // New values apply to future notifications only (REQ-F-040); live timers/sets are untouched.
  default_timeout_ms_ = config_->notifications().default_timeout_ms;
  max_visible_ = config_->notifications().max_visible;
}

void NotificationService::onSidebarOpened(const QString& /*monitor_name*/) {
  if (unread_count_ == 0) {
    return;
  }
  for (NotificationHistoryItem& item : history_) {
    item.read = true;
  }
  unread_count_ = 0;
  emit unreadCountChanged();
  emit historyChanged();
  if (store_ != nullptr) {
    store_->persist(history_);
  }
}

void NotificationService::recomputeUnreadCount() {
  unread_count_ =
      static_cast<int>(std::ranges::count_if(history_, [](const NotificationHistoryItem& item) { return !item.read; }));
}

bool NotificationService::runEviction() {
  if (history_.isEmpty()) {
    return false;
  }
  const qsizetype before = history_.size();
  const qint64 now_ms = QDateTime::currentMSecsSinceEpoch();
  const qint64 max_age_ms = static_cast<qint64>(history_config_.max_age_days) * 86400LL * 1000LL;
  history_.removeIf(
      [now_ms, max_age_ms](const NotificationHistoryItem& item) { return (now_ms - item.timestamp_ms) > max_age_ms; });
  if (history_.size() > history_config_.max_items) {
    history_.remove(0, history_.size() - history_config_.max_items);
  }
  return history_.size() != before;
}

#include "CalendarSyncManager.h"

#include "../BatteryService.h"
#include "ICalendarProvider.h"

#include <QDBusInterface>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <memory>

Q_LOGGING_CATEGORY(lcCalendarSync, "holonight.calendar.sync")

namespace {

QString calendarDbPath() {
  const QString cache_dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
  return cache_dir + QStringLiteral("/calendar/calendar.sqlite");
}

}  // namespace

CalendarSyncManager::CalendarSyncManager(std::vector<std::unique_ptr<ICalendarProvider>> caldav_providers,
                                         std::vector<std::unique_ptr<ICalendarProvider>> ics_providers,
                                         BatteryService* battery_service, QObject* parent)
    : QObject(parent), battery_service_(battery_service) {
  const QString db_path = calendarDbPath();
  if (!cache_.open(db_path)) {
    qCWarning(lcCalendarSync) << "Failed to open calendar cache at" << db_path;
  }

  boundary_timer_.setSingleShot(true);
  boundary_timer_.setTimerType(Qt::PreciseTimer);
  connect(&boundary_timer_, &QTimer::timeout, this, &CalendarSyncManager::refreshModel);
  connect(&caldav_timer_, &QTimer::timeout, this, &CalendarSyncManager::onCalDavTimer);
  connect(&ics_timer_, &QTimer::timeout, this, &CalendarSyncManager::onIcsTimer);
  connect(&notification_timer_, &QTimer::timeout, this, &CalendarSyncManager::onNotificationTimer);

  caldav_timer_.setInterval(kCalDavIntervalMs);
  ics_timer_.setInterval(kIcsIntervalMs);
  notification_timer_.setInterval(kNotificationIntervalMs);

  if (battery_service_ != nullptr) {
    connect(battery_service_, &BatteryService::percentChanged, this, &CalendarSyncManager::onBatteryChanged);
    connect(battery_service_, &BatteryService::chargingChanged, this, &CalendarSyncManager::onBatteryChanged);
  }

  for (auto* list : {&caldav_providers, &ics_providers}) {
    for (auto& provider : *list) addAccount(std::move(provider), {});
  }
}

CalendarSyncManager::~CalendarSyncManager() {
  caldav_timer_.stop();
  ics_timer_.stop();
  notification_timer_.stop();
  for (const auto& provider : providers_) provider->retire();
  // Wait for any in-flight sync workers so they finish before providers are destroyed.
  const auto watchers = findChildren<QFutureWatcherBase*>();
  for (auto* watcher : watchers) {
    watcher->waitForFinished();
  }
}

void CalendarSyncManager::notifySidebarOpened() {
  refreshModel();

  const QDateTime now = QDateTime::currentDateTimeUtc();
  for (const auto& key : providers_.keys()) {
    const auto state = cache_.loadSyncState(key.first, key.second);
    if (!state.next_sync_time.isValid() || state.next_sync_time <= now) runProviderSync(key);
  }
}

void CalendarSyncManager::pruneAccounts(const QStringList& active) {
  cache_.removeStaleAccounts(active);
  refreshModel();
}

void CalendarSyncManager::addAccount(std::unique_ptr<ICalendarProvider> provider, const QString& hash) {
  const SyncKey key{provider->providerType(), provider->accountName()};
  if (providers_.contains(key)) removeAccount(key.first, key.second);
  if (!hash.isEmpty() && cache_.upsertAccount(key.first, key.second, hash)) {
    cache_.forgetAccount(key.first, key.second);
    cache_.upsertAccount(key.first, key.second, hash);
  }
  providers_.insert(key, std::shared_ptr<ICalendarProvider>(std::move(provider)));
  if (!idle_paused_ && !lid_paused_ && !timers_paused_) {
    if (!caldav_timer_.isActive()) caldav_timer_.start();
    if (!ics_timer_.isActive()) ics_timer_.start();
    if (!notification_timer_.isActive()) notification_timer_.start();
  }
  refreshModel();
  emit SourcesChanged();
  QTimer::singleShot(0, this, [this, key, added = providers_.value(key)] {
    if (providers_.value(key) == added) runProviderSync(key);
  });
}

QVariantMap CalendarSyncManager::statuses() const {
  QVariantMap result;
  for (const auto& key : providers_.keys()) {
    const auto state = cache_.loadSyncState(key.first, key.second);
    result.insert(key.first + ":" + key.second, QVariantMap{{"collections", cache_.collections(key.first, key.second)},
                                                            {"offline", offline_.contains(key)},
                                                            {"busy", in_progress_.value(key)},
                                                            {"last", state.last_sync_time.toString(Qt::ISODate)},
                                                            {"error", errors_.value(key)}});
  }
  return result;
}

QString CalendarSyncManager::Sources() const {
  return QString::fromUtf8(QJsonDocument::fromVariant(statuses()).toJson(QJsonDocument::Compact));
}

bool CalendarSyncManager::SyncNow(const QString& type, const QString& account) {
  const SyncKey key{type, account};
  if (!providers_.contains(key) || in_progress_.value(key)) return false;
  backoff_.remove(key);
  runProviderSync(key);
  return in_progress_.value(key);
}

void CalendarSyncManager::runProviderSync(const SyncKey& key) {
  if (isBatteryLow() || idle_paused_ || lid_paused_ || timers_paused_ || !providers_.contains(key)) return;
  const auto provider = providers_.value(key);
  if (in_progress_.value(key, false)) {
    return;
  }

  const auto& backoff_state = backoff_.value(key);
  if (backoff_state.backoff_ms > 0 && QDateTime::currentDateTimeUtc() < backoff_state.backoff_until) {
    return;
  }

  in_progress_.insert(key, true);
  emit SourcesChanged();

  const QDateTime now = QDateTime::currentDateTimeUtc();
  const DateRange range{
      .start_utc = now.addDays(-CalendarCache::kRetainPastDays),
      .end_utc = now.addDays(CalendarCache::kRetainFutureDays),
  };

  auto shared_result = std::make_shared<std::expected<QList<CalendarEvent>, SyncError>>();
  auto* watcher = new QFutureWatcher<void>(this);
  // Workers own the retired provider until completion. Identity also protects remove/re-add.
  connect(watcher, &QFutureWatcher<void>::finished, this, [this, watcher, key, provider, shared_result] {
    watcher->deleteLater();
    if (providers_.value(key) != provider) return;
    onSyncFinished(key.first, key.second, std::move(*shared_result));
    emit SourcesChanged();
  });
  watcher->setFuture(
      QtConcurrent::run([provider, range, shared_result] { *shared_result = provider->fetchEvents(range); }));
}

void CalendarSyncManager::onSyncFinished(const QString& provider_type, const QString& account,
                                         std::expected<QList<CalendarEvent>, SyncError> result) {
  const SyncKey key = syncKey(provider_type, account);
  in_progress_.insert(key, false);

  const QDateTime now = QDateTime::currentDateTimeUtc();

  const auto handle_error = [this, &provider_type, &account, &key, &now](const SyncError& err) {
    QString message;
    switch (err.kind) {
      case SyncError::Kind::AuthenticationError:
        message = tr("Authentication failed");
        break;
      case SyncError::Kind::CredentialError:
        message = provider_type == "ics" ? tr("Unlock the keyring or replace the subscription URL")
                                         : tr("Check the keyring or enter a password");
        break;
      case SyncError::Kind::NetworkError:
        message = tr("No connection");
        break;
      case SyncError::Kind::StorageError:
        message = tr("Cannot save calendar cache");
        break;
      case SyncError::Kind::ParseError:
        message = tr("Invalid calendar response");
        break;
      case SyncError::Kind::ConnectError:
        message = tr("Check the calendar address");
        break;
    }
    offline_.remove(key);
    if (err.kind == SyncError::Kind::NetworkError) offline_.insert(key);
    errors_[key] = message;

    auto& state = backoff_[key];
    if (state.backoff_ms == 0) {
      state.backoff_ms = kBackoffInitialMs;
    } else {
      const int max_ms = (provider_type == QLatin1String("caldav")) ? kBackoffCalDavMaxMs : kBackoffIcsMaxMs;
      state.backoff_ms = std::min(state.backoff_ms * 2, max_ms);
    }
    state.backoff_until = now.addMSecs(state.backoff_ms);

    cache_.storeSyncState(provider_type, account, cache_.loadSyncState(provider_type, account).last_sync_time, message,
                          state.backoff_until);
    emit syncError(err.kind, err.message);
  };

  if (!result) {
    handle_error(result.error());
    return;
  }

  if (!cache_.replaceCollections(provider_type, account, providers_.value(key)->collections()) ||
      !cache_.upsertEvents(*result) || !cache_.reconcileAccountEvents(provider_type, account, *result)) {
    handle_error(SyncError{
        .kind = SyncError::Kind::StorageError,
        .message = QStringLiteral("Failed to persist calendar sync results"),
    });
    return;
  }

  offline_.remove(key);
  errors_.remove(key);
  backoff_.remove(key);
  cache_.pruneExpired();

  const int interval_ms = (provider_type == QLatin1String("caldav")) ? kCalDavIntervalMs : kIcsIntervalMs;
  cache_.storeSyncState(provider_type, account, now, {}, now.addMSecs(interval_ms));

  refreshModel();
  Q_EMIT eventsUpdated();
}

void CalendarSyncManager::removeAccount(const QString& provider_type, const QString& account_name) {
  cache_.forgetAccount(provider_type, account_name);
  const SyncKey key = syncKey(provider_type, account_name);
  if (auto provider = providers_.take(key)) provider->retire();
  offline_.remove(key);
  errors_.remove(key);
  fired_notifications_.remove(key);
  if (providers_.isEmpty()) {
    caldav_timer_.stop();
    ics_timer_.stop();
    notification_timer_.stop();
  }
  in_progress_.remove(key);
  emit SourcesChanged();
  backoff_.remove(key);
  refreshModel();
  Q_EMIT cachedEventsChanged();
}

void CalendarSyncManager::refreshModel() {
  const QDateTime now = QDateTime::currentDateTimeUtc();
  boundary_timer_.stop();
  active_.setEvents(cache_.queryActive(now));
  model_.setEvents(cache_.queryUpcoming(now));
  if (providers_.isEmpty() || idle_paused_ || lid_paused_) return;
  // Local membership changes are independent of network availability and backoff.
  auto next = now.toLocalTime().date().addDays(1).startOfDay().toUTC();
  if (!active_.events().isEmpty()) next = std::min(next, active_.events().first().end_time);
  for (const auto& event : model_.events()) {
    if (!event.is_all_day) {
      next = std::min(next, event.start_time);
      break;
    }
  }
  boundary_timer_.start(static_cast<int>(std::max<qint64>(1, QDateTime::currentDateTimeUtc().msecsTo(next))));
}

void CalendarSyncManager::onCalDavTimer() {
  for (const auto& key : providers_.keys())
    if (key.first == "caldav") runProviderSync(key);
}

void CalendarSyncManager::onIcsTimer() {
  for (const auto& key : providers_.keys())
    if (key.first == "ics") runProviderSync(key);
}

void CalendarSyncManager::onNotificationTimer() { dispatchNotifications(); }

void CalendarSyncManager::dispatchNotifications() {
  const QDateTime now = QDateTime::currentDateTimeUtc();
  // The range is half open and the cache stores whole seconds.
  const auto events = cache_.queryRange(now.addSecs(-60), now.addSecs(kNotifyWindowSecs + 1));
  for (const auto& event : events) {
    if (const auto reminder = takeReminder(event, now))
      sendNotification(QStringLiteral("Calendar reminder"), reminder->body, reminder->expiration_ms);
  }
}

std::optional<CalendarSyncManager::Reminder> CalendarSyncManager::takeReminder(const CalendarEvent& event,
                                                                               const QDateTime& now) {
  const qint64 remaining = now.msecsTo(event.start_time);
  if (event.is_all_day || !event.start_time.isValid() || remaining < -60000 || remaining > kNotifyWindowSecs * 1000)
    return std::nullopt;
  const bool advance = remaining > 0;
  const auto key =
      QJsonDocument(QJsonArray{event.collection_id, event.uid, event.start_time.toMSecsSinceEpoch(), advance})
          .toJson(QJsonDocument::Compact);
  auto& fired = fired_notifications_[{event.provider_type, event.account_name}];
  if (fired.contains(key)) return std::nullopt;
  fired.insert(key);

  if (!advance) return Reminder{tr("%1 starts now").arg(event.title), 0};
  if (remaining < 60000) return Reminder{tr("%1 starts in less than a minute").arg(event.title), 5000};
  const auto minutes = (remaining + 59999) / 60000;
  return Reminder{tr("%1 starts in %2 min").arg(event.title, QString::number(minutes)), 5000};
}

void CalendarSyncManager::sendNotification(const QString& summary, const QString& body, int expire_timeout_ms) {
  QDBusInterface notif(QStringLiteral("org.freedesktop.Notifications"),
                       QStringLiteral("/org/freedesktop/Notifications"),
                       QStringLiteral("org.freedesktop.Notifications"));
  if (!notif.isValid()) {
    qCWarning(lcCalendarSync) << "org.freedesktop.Notifications not available";
    return;
  }
  notif.call(QStringLiteral("Notify"), QStringLiteral("Calendar reminder"), static_cast<uint>(0),
             QStringLiteral("calendar"), summary, body, QStringList{}, QVariantMap{}, expire_timeout_ms);
}

void CalendarSyncManager::onBatteryChanged() {
  if (battery_service_ == nullptr) {
    return;
  }

  const bool charging = battery_service_->charging();
  const int pct = battery_service_->percent();

  const bool should_pause = !charging && pct < kLowBatteryThreshold;
  const bool should_resume = charging || pct >= kBatteryResumeThreshold;

  if (!timers_paused_ && should_pause) {
    timers_paused_ = true;
    caldav_timer_.stop();
    ics_timer_.stop();
    notification_timer_.stop();
    qCInfo(lcCalendarSync) << "Calendar sync paused: battery" << pct << "% discharging";
  } else if (timers_paused_ && should_resume) {
    timers_paused_ = false;
    refreshModel();
    if (!providers_.isEmpty() && !idle_paused_ && !lid_paused_) {
      caldav_timer_.start();
      ics_timer_.start();
      notification_timer_.start();
    }
    qCInfo(lcCalendarSync) << "Calendar sync resumed: battery" << pct << "%";
  }
}

void CalendarSyncManager::setIdlePaused(bool paused) {
  if (paused == idle_paused_) {
    return;
  }
  idle_paused_ = paused;
  if (!paused) refreshModel();
  if (paused) {
    boundary_timer_.stop();
    caldav_timer_.stop();
    ics_timer_.stop();
    notification_timer_.stop();
    qCInfo(lcCalendarSync) << "Calendar sync paused: idle";
  } else if (!providers_.isEmpty() && !timers_paused_ && !lid_paused_) {
    onCalDavTimer();
    onIcsTimer();
    caldav_timer_.start();
    ics_timer_.start();
    notification_timer_.start();
    qCInfo(lcCalendarSync) << "Calendar sync resumed: idle";
  }
}

void CalendarSyncManager::pauseActivity() {
  if (lid_paused_) {
    return;
  }
  lid_paused_ = true;
  boundary_timer_.stop();
  caldav_timer_.stop();
  ics_timer_.stop();
  notification_timer_.stop();
  qCInfo(lcCalendarSync) << "Calendar sync paused: lid";
}

void CalendarSyncManager::resumeActivity() {
  if (!lid_paused_) {
    return;
  }
  lid_paused_ = false;
  refreshModel();
  if (!providers_.isEmpty() && !timers_paused_ && !idle_paused_) {
    onCalDavTimer();
    onIcsTimer();
    caldav_timer_.start();
    ics_timer_.start();
    notification_timer_.start();
    qCInfo(lcCalendarSync) << "Calendar sync resumed: lid";
  }
}

bool CalendarSyncManager::isBatteryLow() const {
  if (battery_service_ == nullptr) {
    return false;
  }
  return !battery_service_->charging() && battery_service_->percent() < kLowBatteryThreshold;
}

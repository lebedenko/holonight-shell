#include "CalendarService.h"

#include "BatteryService.h"
#include "ConfigService.h"
#include "calendar/CalDavProvider.h"
#include "calendar/CalendarSyncManager.h"
#include "calendar/CalendarTypes.h"
#include "calendar/ICalendarProvider.h"
#include "calendar/IcsProvider.h"
#include "calendar/LibsecretCredentialStorage.h"

#include <QDBusConnection>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLoggingCategory>
#include <QQmlEngine>
#include <QStandardPaths>

#include <memory>

Q_LOGGING_CATEGORY(lcCalendarService, "holonight.calendar.service")

CalendarService::~CalendarService() = default;

CalendarService::CalendarService(QObject* parent) : QObject(parent) {
  if (auto* config = ConfigService::instance()) {
    initSyncManager();
    onCalendarConfigChanged();
    connect(config, &ConfigService::calendarConfigChanged, this, &CalendarService::onCalendarConfigChanged);
  }
}

QString CalendarService::weekStartDay() const { return week_start_day_; }

QAbstractListModel* CalendarService::activeEvents() const {
  return sync_manager_ ? sync_manager_->activeModel() : nullptr;
}

QAbstractListModel* CalendarService::upcomingEvents() const {
  if (sync_manager_ == nullptr) {
    return nullptr;
  }
  return sync_manager_->eventModel();
}

QString CalendarService::indicatorColor(const QString& value, const QString& background) const {
  return CalendarColors::contrast(value, background);
}

void CalendarService::notifySidebarOpened() {
  if (sync_manager_ != nullptr) {
    sync_manager_->notifySidebarOpened();
  }
}

void CalendarService::onIdleChanged(bool idle) {
  if (sync_manager_ != nullptr) {
    sync_manager_->setIdlePaused(idle);
  }
}

void CalendarService::pauseActivity() {
  if (sync_manager_ != nullptr) {
    sync_manager_->pauseActivity();
  }
}

void CalendarService::resumeActivity() {
  if (sync_manager_ != nullptr) {
    sync_manager_->resumeActivity();
  }
}

void CalendarService::initSyncManager() {
  auto* engine = qmlEngine(this);
  auto* battery = (engine != nullptr) ? qobject_cast<BatteryService*>(engine->singletonInstance<BatteryService*>(
                                            QStringLiteral("HolonightShell"), QStringLiteral("BatteryService")))
                                      : nullptr;

  using Providers = std::vector<std::unique_ptr<ICalendarProvider>>;
  sync_manager_ = std::make_unique<CalendarSyncManager>(Providers{}, Providers{}, battery, this);
  connect(sync_manager_.get(), &CalendarSyncManager::cachedEventsChanged, this, &CalendarService::cachedEventsChanged);
  connect(sync_manager_.get(), &CalendarSyncManager::eventsUpdated, this, &CalendarService::cachedEventsChanged);
  connect(sync_manager_.get(), &CalendarSyncManager::SourcesChanged, this, &CalendarService::updateStatus);
  QDBusConnection::sessionBus().registerObject(
      "/org/holonight/Shell/Calendar1", sync_manager_.get(),
      QDBusConnection::ExportScriptableInvokables | QDBusConnection::ExportScriptableSignals);
}

void CalendarService::onCalendarConfigChanged() {
  const auto* config = ConfigService::instance();
  if (config == nullptr) {
    return;
  }

  const QString new_day = (config->calendarConfig().week_start_day == HoloNight::ShellConfig::WeekStartDay::Sunday)
                              ? QStringLiteral("Sun")
                              : QStringLiteral("Mon");
  if (new_day != week_start_day_) {
    week_start_day_ = new_day;
    emit weekStartDayChanged();
  }

  const auto& cal_cfg = config->calendarConfig();
  QHash<QString, QString> next;
  auto reconcile = [&](const QString& key, const QJsonArray& fields, auto create) {
    const auto hash =
        CalendarCache::configHash(QString::fromUtf8(QJsonDocument(fields).toJson(QJsonDocument::Compact)));
    next.insert(key, hash);
    if (hashes_.value(key) != hash) sync_manager_->addAccount(create(), hash);
  };
  for (const auto& acct : cal_cfg.caldav_accounts) {
    if (!credentials_) credentials_ = std::make_shared<LibsecretCredentialStorage>();
    sync_manager_->setColors("caldav:" + acct.account_name, acct.colors);
    reconcile("caldav:" + acct.account_name,
              {acct.url, acct.username, acct.password_keyring_key, QJsonArray::fromStringList(acct.include),
               QJsonArray::fromStringList(acct.exclude)},
              [&] {
                // The installed provider API borrows its credential store. Keep both alive
                // through the last in-flight fetch, even after account or service removal.
                struct Account {
                  std::shared_ptr<LibsecretCredentialStorage> credentials;
                  CalDavProvider provider;
                  Account(const HoloNight::ShellConfig::CalendarCaldavAccountConfig& config,
                          std::shared_ptr<LibsecretCredentialStorage> storage)
                      : credentials(std::move(storage)), provider(config, credentials.get()) {}
                };
                auto account = std::make_shared<Account>(acct, credentials_);
                return std::shared_ptr<ICalendarProvider>(account, &account->provider);
              });
  }
  for (const auto& acct : cal_cfg.ics_accounts) {
    sync_manager_->setColors("ics:" + acct.account_name, acct.colors);
    reconcile("ics:" + acct.account_name,
              acct.url_keyring_key.isEmpty() ? QJsonArray{acct.url} : QJsonArray{acct.hostname, acct.url_keyring_key},
              [&] { return std::make_unique<IcsProvider>(acct); });
  }
  for (const auto& key : hashes_.keys()) {
    if (!next.contains(key)) sync_manager_->removeAccount(key.section(':', 0, 0), key.section(':', 1));
  }
  const bool had_accounts = hasCalendars();
  hashes_ = next;
  sync_manager_->pruneAccounts(next.keys());
  if (had_accounts != hasCalendars()) emit hasCalendarsChanged();
  emit cachedEventsChanged();
  updateStatus();
}

QVariantList CalendarService::eventsForDates(const QString& first_date, const QString& end_date) const {
  QVariantList result;
  if (sync_manager_ == nullptr) {
    return result;
  }
  const auto events = sync_manager_->eventsForDates(QDate::fromString(first_date, Qt::ISODate),
                                                    QDate::fromString(end_date, Qt::ISODate));
  for (const auto& event : events) {
    const auto start = event.is_all_day ? event.start_time : event.start_time.toLocalTime();
    const auto end = event.is_all_day ? event.end_time : event.end_time.toLocalTime();
    const auto last = end > start ? end.addMSecs(-1).date() : start.date();
    result.append(QVariantMap{{"firstDate", start.date().toString(Qt::ISODate)},
                              {"lastDate", last.toString(Qt::ISODate)},
                              {"calendarId", event.calendarId()},
                              {"calendarColor", event.calendar_color},
                              {"startTime", start},
                              {"title", event.title},
                              {"location", event.location},
                              {"isAllDay", event.is_all_day}});
  }
  return result;
}

void CalendarService::updateStatus() {
  auto state = UpcomingState::Ready;
  QString message;
  const auto sources = sync_manager_->statuses();
  for (const auto& source : sources) {
    const auto status = source.toMap();
    const auto error = status.value("error").toString();
    if (!error.isEmpty()) {
      if (!status.value("offline").toBool()) {
        state = UpcomingState::ConnectError;
        message = error;
        break;
      }
      state = UpcomingState::Offline;
    } else if (status.value("busy").toBool() && state == UpcomingState::Ready) {
      state = UpcomingState::Loading;
    }
  }
  if (last_error_ != message) {
    last_error_ = message;
    emit lastErrorChanged();
  }
  if (upcoming_state_ != state) {
    upcoming_state_ = state;
    emit upcomingStateChanged();
  }
}

#pragma once

#include "HttpSyncClient.h"
#include "ICalendarProvider.h"
#include "LibsecretCredentialStorage.h"

#include <QStringList>

#include <holonight_shell_config/config_structs.h>

class CalDavProvider final : public ICalendarProvider {
 public:
  explicit CalDavProvider(HoloNight::ShellConfig::CalendarCaldavAccountConfig config,
                          const LibsecretCredentialStorage* credentials);
  ~CalDavProvider() override = default;

  CalDavProvider(const CalDavProvider&) = delete;
  CalDavProvider& operator=(const CalDavProvider&) = delete;
  CalDavProvider(CalDavProvider&&) = delete;
  CalDavProvider& operator=(CalDavProvider&&) = delete;

  void retire() override { http_client_.cancel(); }
  [[nodiscard]] QString accountName() const override { return config_.account_name; }
  [[nodiscard]] QString providerType() const override { return QStringLiteral("caldav"); }

  [[nodiscard]] std::expected<void, SyncError> testConnection() override;
  [[nodiscard]] std::expected<QList<CalendarEvent>, SyncError> fetchEvents(const DateRange& range) override;

  struct Collection {
    QString url;
    QString name;
    QString id;
    QString remote_color;
  };
  [[nodiscard]] std::expected<QList<Collection>, SyncError> discover(const QString& password) const;

 private:
  // Fetches events from one calendar via CALDAV:calendar-query REPORT.
  [[nodiscard]] std::expected<QList<CalendarEvent>, SyncError> fetchCalendarEvents(const QString& calendar_url,
                                                                                   const QString& password,
                                                                                   const DateRange& range) const;

  // Builds the Authorization: Basic header value for this account.
  [[nodiscard]] static QString basicAuthHeader(const QString& username, const QString& password);

  HoloNight::ShellConfig::CalendarCaldavAccountConfig config_;
  const LibsecretCredentialStorage* credentials_;
  HttpSyncClient http_client_;
};

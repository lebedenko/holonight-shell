#include "WeatherService.h"

#include "ConfigService.h"
#include "WeatherIconMapper.h"
#include "WeatherProvider.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include <algorithm>
#include <utility>

namespace {

// ---- Cache (de)serialization -------------------------------------------------------------

QJsonObject currentToJson(const CurrentWeather& cur) {
  QJsonObject obj;
  obj.insert("availableFields", QJsonArray::fromStringList(cur.available_fields));
  obj.insert(QStringLiteral("temp"), cur.temperature);
  obj.insert(QStringLiteral("feels"), cur.feels_like);
  obj.insert(QStringLiteral("cond"), cur.condition);
  obj.insert(QStringLiteral("cond_id"), cur.condition_id);
  obj.insert("provider", cur.provider);
  obj.insert("isDay", cur.is_day);
  obj.insert(QStringLiteral("humidity"), cur.humidity);
  obj.insert(QStringLiteral("wind"), cur.wind_speed);
  obj.insert(QStringLiteral("wind_deg"), cur.wind_direction);
  obj.insert(QStringLiteral("vis"), cur.visibility);
  obj.insert(QStringLiteral("pressure"), cur.pressure);
  obj.insert(QStringLiteral("icon"), cur.icon_code);
  obj.insert(QStringLiteral("updated"), cur.time_updated);
  obj.insert(QStringLiteral("sunrise"), static_cast<double>(cur.sunrise));
  obj.insert(QStringLiteral("sunset"), static_cast<double>(cur.sunset));
  obj.insert(QStringLiteral("uvi"), cur.uvi);
  obj.insert(QStringLiteral("dew_point"), cur.dew_point);
  obj.insert(QStringLiteral("clouds"), cur.clouds);
  obj.insert(QStringLiteral("wind_gust"), cur.wind_gust);
  obj.insert(QStringLiteral("aqi"), cur.aqi);
  obj.insert(QStringLiteral("pm2_5"), cur.pm2_5);
  obj.insert(QStringLiteral("pm10"), cur.pm10);
  obj.insert(QStringLiteral("co"), cur.co);
  obj.insert(QStringLiteral("no2"), cur.no2);
  obj.insert(QStringLiteral("o3"), cur.o3);
  obj.insert(QStringLiteral("so2"), cur.so2);
  return obj;
}

CurrentWeather currentFromJson(const QJsonObject& obj) {
  CurrentWeather cur;
  for (const auto& field : obj.value("availableFields").toArray()) {
    cur.available_fields.append(field.toString());
  }
  cur.temperature = obj.value(QStringLiteral("temp")).toDouble(0.0);
  cur.feels_like = obj.value(QStringLiteral("feels")).toDouble(0.0);
  cur.condition = obj.value(QStringLiteral("cond")).toString();
  cur.condition_id = obj.value(QStringLiteral("cond_id")).toInt(0);
  cur.provider = obj.value("provider").toString();
  cur.is_day = obj.value("isDay").toBool();
  cur.humidity = obj.value(QStringLiteral("humidity")).toInt(0);
  cur.wind_speed = obj.value(QStringLiteral("wind")).toInt(0);
  cur.wind_direction = obj.value(QStringLiteral("wind_deg")).toInt(0);
  cur.visibility = obj.value(QStringLiteral("vis")).toDouble(0.0);
  cur.pressure = obj.value(QStringLiteral("pressure")).toInt(0);
  cur.icon_code = obj.value(QStringLiteral("icon")).toString();
  cur.time_updated = obj.value(QStringLiteral("updated")).toString();
  cur.sunrise = static_cast<qint64>(obj.value(QStringLiteral("sunrise")).toDouble(0.0));
  cur.sunset = static_cast<qint64>(obj.value(QStringLiteral("sunset")).toDouble(0.0));
  cur.uvi = obj.value(QStringLiteral("uvi")).toDouble(0.0);
  cur.dew_point = obj.value(QStringLiteral("dew_point")).toDouble(0.0);
  cur.clouds = obj.value(QStringLiteral("clouds")).toInt(0);
  cur.wind_gust = obj.value(QStringLiteral("wind_gust")).toInt(0);
  cur.aqi = obj.value(QStringLiteral("aqi")).toInt(0);
  cur.pm2_5 = obj.value(QStringLiteral("pm2_5")).toDouble(0.0);
  cur.pm10 = obj.value(QStringLiteral("pm10")).toDouble(0.0);
  cur.co = obj.value(QStringLiteral("co")).toDouble(0.0);
  cur.no2 = obj.value(QStringLiteral("no2")).toDouble(0.0);
  cur.o3 = obj.value(QStringLiteral("o3")).toDouble(0.0);
  cur.so2 = obj.value(QStringLiteral("so2")).toDouble(0.0);
  if (cur.provider == "openmeteo" && cur.available_fields.contains("conditionId")) {
    cur.condition = WeatherIconMapper::description(cur.provider, cur.condition_id);
  }
  return cur;
}

QJsonArray hourlyToJson(const QList<HourlyEntry>& hourly) {
  QJsonArray arr;
  for (const HourlyEntry& entry : hourly) {
    QJsonObject obj;
    obj.insert("availableFields", QJsonArray::fromStringList(entry.available_fields));
    obj.insert(QStringLiteral("dt"), static_cast<double>(entry.timestamp));
    obj.insert(QStringLiteral("temp"), entry.temperature);
    obj.insert(QStringLiteral("cond_id"), entry.condition_id);
    obj.insert("provider", entry.provider);
    obj.insert("isDay", entry.is_day);
    obj.insert(QStringLiteral("precip"), entry.precipitation);
    obj.insert(QStringLiteral("icon"), entry.icon_code);
    obj.insert(QStringLiteral("cond"), entry.condition);
    obj.insert(QStringLiteral("pop"), entry.pop);
    obj.insert(QStringLiteral("uvi"), entry.uvi);
    obj.insert(QStringLiteral("clouds"), entry.clouds);
    arr.append(obj);
  }
  return arr;
}

QList<HourlyEntry> hourlyFromJson(const QJsonArray& arr) {
  QList<HourlyEntry> out;
  out.reserve(arr.size());
  for (const auto& value : arr) {
    const QJsonObject obj = value.toObject();
    HourlyEntry entry;
    for (const auto& field : obj.value("availableFields").toArray()) {
      entry.available_fields.append(field.toString());
    }
    entry.timestamp = static_cast<qint64>(obj.value(QStringLiteral("dt")).toDouble(0.0));
    entry.temperature = obj.value(QStringLiteral("temp")).toDouble(0.0);
    entry.condition_id = obj.value(QStringLiteral("cond_id")).toInt(0);
    entry.provider = obj.value("provider").toString();
    entry.is_day = obj.value("isDay").toBool();
    entry.precipitation = obj.value(QStringLiteral("precip")).toDouble(0.0);
    entry.icon_code = obj.value(QStringLiteral("icon")).toString();
    entry.condition = obj.value(QStringLiteral("cond")).toString();
    entry.pop = obj.value(QStringLiteral("pop")).toDouble(0.0);
    entry.uvi = obj.value(QStringLiteral("uvi")).toDouble(0.0);
    entry.clouds = obj.value(QStringLiteral("clouds")).toInt(0);
    if (entry.provider == "openmeteo" && entry.available_fields.contains("conditionId")) {
      entry.condition = WeatherIconMapper::description(entry.provider, entry.condition_id);
    }
    out.append(entry);
  }
  return out;
}

QJsonArray dailyToJson(const QList<DailyEntry>& daily) {
  QJsonArray arr;
  for (const DailyEntry& entry : daily) {
    QJsonObject obj;
    obj.insert("availableFields", QJsonArray::fromStringList(entry.available_fields));
    obj.insert(QStringLiteral("date"), static_cast<double>(entry.date));
    obj.insert(QStringLiteral("t_min"), entry.temp_min);
    obj.insert(QStringLiteral("t_max"), entry.temp_max);
    obj.insert(QStringLiteral("cond_id"), entry.condition_id);
    obj.insert("provider", entry.provider);
    obj.insert("isDay", entry.is_day);
    obj.insert(QStringLiteral("cond"), entry.condition);
    obj.insert(QStringLiteral("icon"), entry.icon_code);
    obj.insert(QStringLiteral("pop"), entry.pop);
    obj.insert(QStringLiteral("uvi"), entry.uvi);
    obj.insert(QStringLiteral("moon_phase"), entry.moon_phase);
    obj.insert(QStringLiteral("summary"), entry.summary);
    obj.insert(QStringLiteral("sunrise"), static_cast<double>(entry.sunrise));
    obj.insert(QStringLiteral("sunset"), static_cast<double>(entry.sunset));
    arr.append(obj);
  }
  return arr;
}

QList<DailyEntry> dailyFromJson(const QJsonArray& arr) {
  QList<DailyEntry> out;
  out.reserve(arr.size());
  for (const auto& value : arr) {
    const QJsonObject obj = value.toObject();
    DailyEntry entry;
    for (const auto& field : obj.value("availableFields").toArray()) {
      entry.available_fields.append(field.toString());
    }
    entry.date = static_cast<qint64>(obj.value(QStringLiteral("date")).toDouble(0.0));
    entry.temp_min = obj.value(QStringLiteral("t_min")).toDouble(0.0);
    entry.temp_max = obj.value(QStringLiteral("t_max")).toDouble(0.0);
    entry.condition_id = obj.value(QStringLiteral("cond_id")).toInt(0);
    entry.provider = obj.value("provider").toString();
    entry.is_day = obj.value("isDay").toBool();
    entry.condition = obj.value(QStringLiteral("cond")).toString();
    entry.icon_code = obj.value(QStringLiteral("icon")).toString();
    entry.pop = obj.value(QStringLiteral("pop")).toDouble(0.0);
    entry.uvi = obj.value(QStringLiteral("uvi")).toDouble(0.0);
    entry.moon_phase = obj.value(QStringLiteral("moon_phase")).toDouble(0.0);
    entry.summary = obj.value(QStringLiteral("summary")).toString();
    entry.sunrise = static_cast<qint64>(obj.value(QStringLiteral("sunrise")).toDouble(0.0));
    entry.sunset = static_cast<qint64>(obj.value(QStringLiteral("sunset")).toDouble(0.0));
    if (entry.provider == "openmeteo" && entry.available_fields.contains("conditionId")) {
      entry.condition = WeatherIconMapper::description(entry.provider, entry.condition_id);
    }
    out.append(entry);
  }
  return out;
}

// ---- Icon mapping ------------------------------------------------------------------------

int legacyConditionFromWmo(int code) {
  switch (code) {
    case 0:
      return 800;
    case 1:
      return 801;
    case 2:
      return 802;
    case 3:
      return 804;
    case 45:
    case 48:
      return 741;
    case 51:
      return 300;
    case 53:
      return 301;
    case 55:
      return 302;
    case 56:
    case 57:
      return 511;
    case 61:
      return 500;
    case 63:
      return 501;
    case 65:
      return 502;
    case 66:
    case 67:
      return 511;
    case 71:
    case 77:
      return 600;
    case 73:
      return 601;
    case 75:
      return 602;
    case 80:
      return 520;
    case 81:
      return 521;
    case 82:
      return 522;
    case 85:
      return 620;
    case 86:
      return 622;
    case 95:
      return 200;
    case 96:
    case 99:
      return 201;
    default:
      return 0;
  }
}

QString iconCode(int condition_id) {
  if (condition_id >= 200 && condition_id <= 299) {
    return QStringLiteral("11");
  }
  if ((condition_id >= 300 && condition_id <= 399) || (condition_id >= 520 && condition_id <= 531)) {
    return QStringLiteral("09");
  }
  if (condition_id >= 500 && condition_id <= 504) {
    return QStringLiteral("10");
  }
  if (condition_id == 511 || (condition_id >= 600 && condition_id <= 699)) {
    return QStringLiteral("13");
  }
  if (condition_id >= 700 && condition_id <= 799) {
    return QStringLiteral("50");
  }
  if (condition_id == 800) {
    return QStringLiteral("01");
  }
  if (condition_id == 801) {
    return QStringLiteral("02");
  }
  if (condition_id == 802) {
    return QStringLiteral("03");
  }
  if (condition_id == 803 || condition_id == 804) {
    return QStringLiteral("04");
  }
  return QStringLiteral("03");
}

}  // namespace

WeatherService::WeatherService(ConfigService* config, QObject* parent)
    : WeatherService(config, std::make_unique<WeatherProvider>(), parent) {}

WeatherService::WeatherService(ConfigService* config, std::unique_ptr<WeatherProvider> provider, QObject* parent)
    : QObject(parent), config_(config), provider_(std::move(provider)) {
  refresh_timer_.setSingleShot(true);
  stale_timer_.setSingleShot(true);
  connect(&refresh_timer_, &QTimer::timeout, this, &WeatherService::onRefreshTimer);
  connect(&stale_timer_, &QTimer::timeout, this, &WeatherService::onStaleTimer);
  connectProvider();
  if (config_ != nullptr) {
    connect(config_, &ConfigService::weatherChanged, this, &WeatherService::onConfigChanged);
  }
}

WeatherService::~WeatherService() = default;

void WeatherService::connectProvider() {
  connect(provider_.get(), &WeatherProvider::weatherFetched, this, &WeatherService::onWeatherFetched);
  connect(provider_.get(), &WeatherProvider::geoFetched, this, &WeatherService::onGeoFetched);
  connect(provider_.get(), &WeatherProvider::locationFetched, this, &WeatherService::onLocationFetched);
  connect(provider_.get(), &WeatherProvider::fetchError, this, &WeatherService::onFetchError);
  connect(provider_.get(), &WeatherProvider::geoError, this, &WeatherService::onGeoError);
  connect(provider_.get(), &WeatherProvider::locationError, this, &WeatherService::onLocationError);
}

void WeatherService::start() {
  if (started_) {
    return;
  }
  started_ = true;
  applyConfig();
  if (configured_) {
    loadCache();
  }
  evaluateStaleOnLoad();
  if (!configured_) {
    qCInfo(lcWeather) << "weather not configured (missing api_key or location source); widget hidden";
    return;
  }
  resolveLocation();
}

void WeatherService::applyConfig() {
  if (config_ == nullptr) {
    setConfigured(false);
    return;
  }
  const HoloNight::ShellConfig::WeatherConfig& cfg = config_->weather();
  preferences_ = cfg;
  provider_->setProvider(cfg.provider);
  api_key_ = cfg.api_key;
  geo_api_key_ = cfg.geo_api_key;
  configured_city_ = cfg.city;
  configured_country_ = cfg.country;
  lang_ = cfg.lang;
  refresh_interval_ = cfg.refresh_interval;
  setConfigured(computeConfigured());
  if (!configured_) {
    setStatus(QStringLiteral(
        "Choose a provider and location; OpenWeatherMap and automatic location require their API keys."));
  }
  emit preferencesChanged();
  emit currentChanged();
  emit forecastChanged();
}

bool WeatherService::computeConfigured() const {
  if (config_ == nullptr) {
    return false;
  }
  const auto& cfg = preferences_;
  if (cfg.provider != QLatin1String("open-meteo") &&
      (cfg.provider != QLatin1String("openweathermap") || api_key_.isEmpty())) {
    return false;
  }
  if (cfg.location_source == QLatin1String("auto")) {
    return !geo_api_key_.isEmpty();
  }
  return (cfg.latitude.has_value() && cfg.longitude.has_value()) || !cfg.city.trimmed().isEmpty();
}

void WeatherService::onConfigChanged() {
  const auto previous = preferences_;
  applyConfig();
  const auto& next = preferences_;
  const bool request_changed = previous.provider != next.provider || previous.api_key != next.api_key ||
                               previous.geo_api_key != next.geo_api_key ||
                               previous.location_source != next.location_source || previous.latitude != next.latitude ||
                               previous.longitude != next.longitude || previous.city != next.city ||
                               previous.country != next.country || previous.lang != next.lang;
  if (!request_changed) {
    if (previous.refresh_interval != next.refresh_interval && started_ && configured_ && !idle_paused_ &&
        !lid_paused_) {
      resetBackoff();
      refresh_timer_.start(refresh_interval_ * 1000);
    }
    return;
  }
  if (configured_) {
    setStatus({});
  }
  provider_->cancelPending();
  refresh_timer_.stop();
  stale_timer_.stop();
  geo_pending_ = fetch_pending_ = false;
  location_resolved_ = false;
  setHasData(false);
  current_ = {};
  hourly_.clear();
  daily_.clear();
  rebuildForecastVariants();
  setResolvedLocation({});
  fetched_at_ = 0;
  setStale(true);
  emit currentChanged();
  emit forecastChanged();
  if (!started_ || !configured_) {
    return;
  }
  loadCache();
  evaluateStaleOnLoad();
  resetBackoff();
  resolveLocation();
}

void WeatherService::resolveLocation() {
  if (config_ == nullptr || !configured_ || idle_paused_ || lid_paused_) {
    return;
  }
  const HoloNight::ShellConfig::WeatherConfig& cfg = config_->weather();
  if (cfg.location_source == QLatin1String("auto")) {
    geo_pending_ = true;
    provider_->fetchGeolocation(geo_api_key_);
    return;
  }
  if (cfg.latitude.has_value() && cfg.longitude.has_value()) {
    lat_ = *cfg.latitude;
    lon_ = *cfg.longitude;
    location_resolved_ = true;
    setResolvedLocation(mergeConfiguredLocation(location_));
    if (cfg.provider == QLatin1String("openweathermap") &&
        (configured_city_.trimmed().isEmpty() || configured_country_.trimmed().isEmpty())) {
      provider_->reverseGeocode(lat_, lon_, api_key_);
    }
    fetch();
    return;
  }
  if (!configured_city_.trimmed().isEmpty()) {
    geo_pending_ = true;
    provider_->geocodeCity(configured_city_ + (configured_country_.isEmpty() ? QString() : ", " + configured_country_),
                           lang_);
  }
}

void WeatherService::onGeoFetched(double lat, double lon, const WeatherLocation& location) {
  if (!geo_pending_ || idle_paused_ || lid_paused_) {
    return;
  }
  geo_pending_ = false;
  if (has_data_ && (lat_ != lat || lon_ != lon)) {
    setHasData(false);
    current_ = {};
    hourly_.clear();
    daily_.clear();
    rebuildForecastVariants();
    emit currentChanged();
    emit forecastChanged();
  }
  lat_ = lat;
  lon_ = lon;
  location_resolved_ = true;
  setResolvedLocation(preferences_.location_source == QLatin1String("auto") ? location
                                                                            : mergeConfiguredLocation(location));
  qCInfo(lcWeather) << "location resolved via geolocation:" << location_label_ << lat << lon;
  fetch();
}

void WeatherService::onGeoError(const QString& message) {
  if (!geo_pending_ || idle_paused_ || lid_paused_) {
    return;
  }
  geo_pending_ = false;
  setStatus(message);
  qCWarning(lcWeather) << "geolocation failed:" << message;
  setStale(true);
  stepBackoff();
  refresh_timer_.start(nextBackoffMs());
}

void WeatherService::onLocationFetched(const WeatherLocation& location) {
  setResolvedLocation(mergeConfiguredLocation(location));
  if (has_data_) {
    saveCache();
  }
}

void WeatherService::onLocationError(const QString& message) {
  qCWarning(lcWeather) << "location name unavailable; weather fetch continues:" << message;
}

void WeatherService::onRefreshTimer() {
  if (!configured_) {
    return;
  }
  if (!location_resolved_) {
    resolveLocation();
    return;
  }
  fetch();
}

void WeatherService::fetch() {
  if (!configured_ || idle_paused_ || lid_paused_) {
    return;
  }
  if (!location_resolved_) {
    resolveLocation();
    return;
  }
  fetch_failed_ = false;
  fetch_pending_ = true;
  provider_->fetchWeather(lat_, lon_, api_key_, QStringLiteral("metric"), lang_);
}

void WeatherService::onWeatherFetched(const CurrentWeather& weather, const QList<HourlyEntry>& hourly,
                                      const QList<DailyEntry>& daily) {
  if (!fetch_pending_ || idle_paused_ || lid_paused_) {
    return;
  }
  setStatus({});
  current_ = weather;
  hourly_ = hourly;
  daily_ = daily;
  rebuildForecastVariants();
  fetch_pending_ = false;
  emit currentChanged();
  emit forecastChanged();
  maybeComplete();
}

void WeatherService::onFetchError(WeatherProvider::FetchErrorKind kind, const QString& message) {
  if (!fetch_pending_ || idle_paused_ || lid_paused_ || fetch_failed_) {
    return;  // the other half of this cycle already reported failure
  }
  fetch_failed_ = true;
  setStatus(message);
  qCWarning(lcWeather) << "fetch failed:" << message;
  setStale(true);
  if (kind == WeatherProvider::FetchErrorKind::Authentication) {
    refresh_timer_.stop();
    emit authenticationFailed(message);
    return;
  }
  stepBackoff();
  refresh_timer_.start(nextBackoffMs());
}

void WeatherService::maybeComplete() {
  if (fetch_failed_ || fetch_pending_) {
    return;
  }
  fetched_at_ = QDateTime::currentSecsSinceEpoch();
  setHasData(true);
  setStale(false);
  saveCache();
  startStaleTimer();
  resetBackoff();
  refresh_timer_.start(refresh_interval_ * 1000);
  qCInfo(lcWeather) << "weather updated;" << hourly_.size() << "hourly," << daily_.size() << "daily";
}

void WeatherService::resetBackoff() { backoff_step_ = 0; }

void WeatherService::stepBackoff() { ++backoff_step_; }

int WeatherService::nextBackoffMs() const {
  if (backoff_step_ <= 0) {
    return refresh_interval_ * 1000;
  }
  const int shift = backoff_step_ - 1;
  qint64 secs = refresh_interval_;
  if (shift < 30) {
    secs = std::min<qint64>(static_cast<qint64>(kBackoffBaseSecs) << shift, refresh_interval_);
  }
  return static_cast<int>(secs * 1000);
}

void WeatherService::evaluateStaleOnLoad() {
  const bool fresh = fetched_at_ > 0 && (QDateTime::currentSecsSinceEpoch() - fetched_at_) <= kStaleThresholdSecs;
  setStale(!fresh);
}

void WeatherService::startStaleTimer() { stale_timer_.start(kStaleThresholdSecs * 1000); }

void WeatherService::onStaleTimer() { setStale(true); }

void WeatherService::onIdleChanged(bool idle) {
  idle_paused_ = idle;
  if (idle) {
    refresh_timer_.stop();
    provider_->cancelPending();
    geo_pending_ = false;
    fetch_pending_ = false;
  } else if (!lid_paused_ && configured_) {
    fetch();
    refresh_timer_.start(refresh_interval_ * 1000);
  }
}

void WeatherService::pauseActivity() {
  if (lid_paused_) {
    return;
  }
  lid_paused_ = true;
  refresh_timer_.stop();
  provider_->cancelPending();
  geo_pending_ = false;
  fetch_pending_ = false;
}

void WeatherService::resumeActivity() {
  if (!lid_paused_) {
    return;
  }
  lid_paused_ = false;
  if (!idle_paused_ && configured_) {
    fetch();
    refresh_timer_.start(refresh_interval_ * 1000);
  }
}

void WeatherService::setConfigured(bool value) {
  if (configured_ == value) {
    return;
  }
  configured_ = value;
  emit configuredChanged();
}

void WeatherService::setHasData(bool value) {
  if (has_data_ == value) {
    return;
  }
  has_data_ = value;
  emit hasDataChanged();
}

void WeatherService::setStale(bool value) {
  if (stale_ == value) {
    return;
  }
  stale_ = value;
  emit staleChanged();
}

QString WeatherService::formatLocationLabel(const WeatherLocation& location) {
  QString city = location.city.trimmed();
  QString country = location.country.trimmed();
  if (city.isEmpty()) {
    return country;
  }
  if (country.isEmpty()) {
    return city;
  }
  return city + QStringLiteral(", ") + country;
}

WeatherLocation WeatherService::mergeConfiguredLocation(const WeatherLocation& location) const {
  return {
      .city = configured_city_.trimmed().isEmpty() ? location.city : configured_city_,
      .country = configured_country_.trimmed().isEmpty() ? location.country : configured_country_,
  };
}

void WeatherService::setResolvedLocation(const WeatherLocation& location) {
  const WeatherLocation normalized{.city = location.city.trimmed(), .country = location.country.trimmed()};
  const QString label = formatLocationLabel(normalized);
  if (location_ == normalized && location_label_ == label) {
    return;
  }
  location_ = normalized;
  location_label_ = label;
  emit locationChanged();
}

QVariant WeatherService::currentVariant() const { return QVariant::fromValue(current_); }

QVariantList WeatherService::hourlyVariant() const { return hourly_variant_; }

QVariantList WeatherService::dailyVariant() const { return daily_variant_; }

void WeatherService::rebuildForecastVariants() {
  hourly_variant_.clear();
  hourly_variant_.reserve(hourly_.size());
  for (const HourlyEntry& entry : hourly_) {
    hourly_variant_.append(QVariant::fromValue(entry));
  }

  daily_variant_.clear();
  daily_variant_.reserve(daily_.size());
  for (const DailyEntry& entry : daily_) {
    daily_variant_.append(QVariant::fromValue(entry));
  }
}

QString WeatherService::iconPath(int condition_id, bool is_day) const {
  if (current_.provider == "openmeteo") {
    condition_id = legacyConditionFromWmo(condition_id);
  }
  return QStringLiteral("qrc:/HolonightShell/weather/") + iconCode(condition_id) +
         (is_day ? QLatin1String("d.svg") : QLatin1String("n.svg"));
}

QString WeatherService::cachePath() {
  QString cache = qEnvironmentVariable("XDG_CACHE_HOME");
  if (cache.isEmpty()) {
    cache = QDir::homePath() + QLatin1String("/.cache");
  }
  return cache + QLatin1String("/holonight/weather.json");
}

void WeatherService::loadCache() {
  QFile file(cachePath());
  if (!file.open(QIODevice::ReadOnly)) {
    return;  // no cache yet — not an error
  }
  QJsonParseError parse_error;
  const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parse_error);
  if (parse_error.error != QJsonParseError::NoError || !doc.isObject()) {
    qCWarning(lcWeather) << "ignoring malformed weather cache:" << parse_error.errorString();
    return;
  }
  const QJsonObject root = doc.object();
  if (root.value("version").toInt() != 4 || root.value("identity").toString() != cacheIdentity()) {
    return;
  }
  lat_ = root.value("latitude").toDouble();
  lon_ = root.value("longitude").toDouble();
  current_ = currentFromJson(root.value(QStringLiteral("current")).toObject());
  hourly_ = hourlyFromJson(root.value(QStringLiteral("hourly")).toArray());
  daily_ = dailyFromJson(root.value(QStringLiteral("daily")).toArray());
  const QJsonObject location = root.value(QStringLiteral("location")).toObject();
  setResolvedLocation({
      .city = location.value(QStringLiteral("city")).toString(),
      .country = location.value(QStringLiteral("country")).toString(),
  });
  rebuildForecastVariants();
  fetched_at_ = static_cast<qint64>(root.value(QStringLiteral("fetched_at")).toDouble(0.0));
  setHasData(true);
  emit currentChanged();
  emit forecastChanged();
}

void WeatherService::saveCache() const {
  const QString path = cachePath();
  const QDir dir = QFileInfo(path).dir();
  if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
    qCWarning(lcWeather) << "failed to create cache directory:" << dir.absolutePath();
    return;
  }
  QJsonObject root;
  root.insert(QStringLiteral("fetched_at"), static_cast<double>(fetched_at_));
  root.insert("latitude", lat_);
  root.insert("longitude", lon_);
  root.insert("version", 4);
  root.insert("identity", cacheIdentity());
  root.insert(QStringLiteral("current"), currentToJson(current_));
  root.insert(QStringLiteral("hourly"), hourlyToJson(hourly_));
  root.insert(QStringLiteral("daily"), dailyToJson(daily_));
  QJsonObject location;
  location.insert(QStringLiteral("city"), location_.city);
  location.insert(QStringLiteral("country"), location_.country);
  root.insert(QStringLiteral("location"), location);

  QSaveFile out(path);
  if (!out.open(QIODevice::WriteOnly)) {
    qCWarning(lcWeather) << "failed to write weather cache:" << path;
    return;
  }
  out.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
  if (!out.commit()) {
    qCWarning(lcWeather) << "failed to commit weather cache:" << path;
  }
}

void WeatherService::setStatus(const QString& status) {
  if (status_ == status) {
    return;
  }
  status_ = status;
  emit statusChanged();
}
QString WeatherService::cacheIdentity() const {
  QJsonObject identity{
      {"provider", preferences_.provider},
      {"source", preferences_.location_source},
      {"city", configured_city_},
      {"country", configured_country_},
      {"lang", lang_},
  };
  if (preferences_.latitude) {
    identity.insert("latitude", *preferences_.latitude);
  }
  if (preferences_.longitude) {
    identity.insert("longitude", *preferences_.longitude);
  }
  return QString::fromLatin1(
      QCryptographicHash::hash(QJsonDocument(identity).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256)
          .toHex());
}
QString WeatherService::temperatureUnit() const {
  if (preferences_.temp_unit == QLatin1String("fahrenheit")) {
    return QStringLiteral("°F");
  }
  return preferences_.temp_unit == QLatin1String("kelvin") ? QStringLiteral("K") : QStringLiteral("°C");
}
QString WeatherService::windUnit() const {
  if (preferences_.wind_unit == QLatin1String("ms")) {
    return QStringLiteral("m/s");
  }
  if (preferences_.wind_unit == QLatin1String("mph")) {
    return QStringLiteral("mph");
  }
  return preferences_.wind_unit == QLatin1String("knots") ? QStringLiteral("knots") : QStringLiteral("km/h");
}
QString WeatherService::pressureUnit() const {
  if (preferences_.pressure_unit == QLatin1String("mmhg")) {
    return QStringLiteral("mmHg");
  }
  if (preferences_.pressure_unit == QLatin1String("inhg")) {
    return QStringLiteral("inHg");
  }
  return preferences_.pressure_unit == QLatin1String("bar") ? QStringLiteral("bar") : QStringLiteral("hPa");
}
QString WeatherService::attribution() const {
  return preferences_.provider == QLatin1String("open-meteo") ? QStringLiteral("Open-Meteo (CC BY 4.0)")
                                                              : QStringLiteral("OpenWeatherMap");
}
double WeatherService::displayTemperature(double celsius, const QString& unit) const {
  const auto selected = unit.isEmpty() ? temperatureUnit() : unit;
  if (selected == QStringLiteral("°F")) {
    return (celsius * 1.8) + 32;
  }
  return selected == QLatin1String("K") ? celsius + 273.15 : celsius;
}
double WeatherService::displayWind(double kmh, const QString& unit) const {
  const auto selected = unit.isEmpty() ? windUnit() : unit;
  if (selected == QLatin1String("m/s")) {
    return kmh / 3.6;
  }
  if (selected == QLatin1String("mph")) {
    return kmh / 1.609344;
  }
  return selected == QLatin1String("knots") ? kmh / 1.852 : kmh;
}
double WeatherService::displayPressure(double hpa, const QString& unit) const {
  const auto selected = unit.isEmpty() ? pressureUnit() : unit;
  if (selected == QLatin1String("mmHg")) {
    return hpa * 0.750061683;
  }
  if (selected == QLatin1String("inHg")) {
    return hpa / 33.863886667;
  }
  return selected == QLatin1String("bar") ? hpa / 1000 : hpa;
}
QString WeatherService::formatTemperature(double celsius, const QString& unit) const {
  const auto selected = unit.isEmpty() ? temperatureUnit() : unit;
  return QString::number(qRound(displayTemperature(celsius, selected))) + selected;
}

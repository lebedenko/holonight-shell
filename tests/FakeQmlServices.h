#pragma once

#include "ApplicationLaunchService.h"
#include "AudioService.h"
#include "BarLayoutPresentation.h"
#include "BatteryService.h"
#include "BatteryState.h"
#include "BluetoothService.h"
#include "CompositorBackend.h"
#include "CompositorService.h"
#include "ConfigService.h"
#include "DbusPropertyClient.h"
#include "GeneratedQmlFiles.h"
#include "IntegrationLoader.h"
#include "MprisDbus.h"
#include "MprisService.h"
#include "OverviewThumbnails.h"
#include "PackageUpdatesService.h"
#include "ResourceMonitorService.h"
#include "ShellRuntime.h"
#include "StorageService.h"
#include "SuspendInhibitorService.h"
#include "TrayModel.h"
#include "WeatherIconBridge.h"
#include "WifiNetworkModel.h"
#include "WindowPresentation.h"
#include "WorkspaceLayoutProvider.h"
#include "WorkspacePresentation.h"
#include "WorkspaceWindowMover.h"
#include "WorkspaceWindowPlacer.h"
#include "calendar/CalendarEventModel.h"

#include <QColor>
#include <QCoreApplication>
#include <QDBusObjectPath>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QPointF>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QScreen>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QStringListModel>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QtQml/qqml.h>

#include <memory>
#include <optional>

class NullDbusPropertyClient final : public DbusPropertyClient {
 public:
  [[nodiscard]] bool systemBusConnected() const override { return false; }
  [[nodiscard]] bool serviceRegistered(const QString& /*service*/) const override { return false; }

  [[nodiscard]] std::optional<QVariant> property(const QString& /*service*/, const QString& /*path*/,
                                                 const QString& /*interface*/, const QString& /*name*/) const override {
    return std::nullopt;
  }

  [[nodiscard]] std::optional<QVariantMap> allProperties(const QString& /*service*/, const QString& /*path*/,
                                                         const QString& /*interface*/) const override {
    return std::nullopt;
  }

  [[nodiscard]] std::optional<QList<QDBusObjectPath>> upowerDevices() const override { return std::nullopt; }

  bool connectSignal(const QString& /*service*/, const QString& /*path*/, const QString& /*interface*/,
                     const QString& /*signal*/, QObject* /*receiver*/, const char* /*slot*/) const override {
    return false;
  }

  bool disconnectSignal(const QString& /*service*/, const QString& /*path*/, const QString& /*interface*/,
                        const QString& /*signal*/, QObject* /*receiver*/, const char* /*slot*/) const override {
    return true;
  }
};

// NOLINTBEGIN(readability-convert-member-functions-to-static, modernize-return-braced-init-list)
class FakeKeyboardLayoutService : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString layoutCode READ layoutCode NOTIFY layoutCodeChanged)

  Q_PROPERTY(QString layoutName MEMBER layout_name NOTIFY layoutsChanged)
  Q_PROPERTY(int activeIndex MEMBER active_index NOTIFY layoutsChanged)
  Q_PROPERTY(QVariantList layouts MEMBER layouts NOTIFY layoutsChanged)
  Q_PROPERTY(bool canSwitch MEMBER can_switch NOTIFY layoutsChanged)
  Q_PROPERTY(bool pending MEMBER pending NOTIFY operationChanged)
  Q_PROPERTY(QString error MEMBER error NOTIFY operationChanged)
  Q_PROPERTY(int requested MEMBER requested NOTIFY operationChanged)
 Q_SIGNALS:
  void layoutsChanged();
  void operationChanged();
  void selectionSucceeded();

 public:
  QString layout_name{"English (US)"};
  QVariantList layouts{QVariantMap{{"name", "English (US)"}, {"code", "EN"}},
                       QVariantMap{{"name", "German"}, {"code", "DE"}}};
  int active_index{0};
  bool can_switch{true};
  bool pending{false};
  QString error;
  int requested{-1};
  Q_INVOKABLE void refresh() {}
  Q_INVOKABLE void selectLayout(int index) {
    requested = index;
    pending = true;
    error.clear();
    emit operationChanged();
  }

  [[nodiscard]] QString layoutCode() const { return layout_code_; }

  void setLayoutCode(const QString& value) {
    if (layout_code_ == value) {
      return;
    }
    layout_code_ = value;
    emit layoutCodeChanged();
  }

 Q_SIGNALS:
  void layoutCodeChanged();

 private:
  QString layout_code_{QStringLiteral("EN")};
};

class FakeNetworkService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool available READ available NOTIFY availableChanged)
  Q_PROPERTY(bool online READ online CONSTANT)
  Q_PROPERTY(int type MEMBER type_ NOTIFY typeChanged)
  Q_PROPERTY(bool vpnActive READ vpnActive CONSTANT)
  Q_PROPERTY(int strength READ strength CONSTANT)
  Q_PROPERTY(QString ssid READ ssid CONSTANT)
  Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY wifiEnabledChanged)
  Q_PROPERTY(bool wifiHardwareEnabled READ wifiHardwareEnabled CONSTANT)
  Q_PROPERTY(bool scanning MEMBER scanning_ NOTIFY scanChanged)
  Q_PROPERTY(QString activeConnectionName READ activeConnectionName CONSTANT)
  Q_PROPERTY(QString activeIp4Address READ activeIp4Address CONSTANT)
  Q_PROPERTY(uint activeFrequencyMhz READ activeFrequencyMhz CONSTANT)
  Q_PROPERTY(uint activeLinkSpeedMbps READ activeLinkSpeedMbps CONSTANT)
  Q_PROPERTY(QString downloadSpeedText READ downloadSpeedText CONSTANT)
  Q_PROPERTY(QString uploadSpeedText READ uploadSpeedText CONSTANT)
  Q_PROPERTY(QString connectionStatus READ connectionStatus CONSTANT)
  Q_PROPERTY(QString lastError MEMBER last_error_ NOTIFY scanChanged)
  Q_PROPERTY(QAbstractItemModel* wifiNetworks READ wifiNetworks CONSTANT)

 public:
  FakeNetworkService() {
    networks_.setNetworks({
        WifiNetwork{
            .ssid = QStringLiteral("Test Wi-Fi"),
            .strength = 82,
            .secured = true,
            .known = true,
            .connected = true,
            .active = true,
            .access_point_path = QStringLiteral("/ap/1"),
            .device_path = QStringLiteral("/dev/wlan0"),
            .connection_path = QStringLiteral("/settings/1"),
            .frequency = 5200,
            .status_text = QStringLiteral("Connected"),
        },
    });
  }

  [[nodiscard]] bool available() const { return available_; }
  [[nodiscard]] bool online() const { return true; }
  [[nodiscard]] bool vpnActive() const { return true; }
  [[nodiscard]] int strength() const { return 82; }
  [[nodiscard]] QString ssid() const { return QStringLiteral("Test Wi-Fi"); }
  [[nodiscard]] bool wifiEnabled() const { return wifi_enabled_; }
  [[nodiscard]] bool wifiHardwareEnabled() const { return true; }
  [[nodiscard]] QString activeConnectionName() const { return QStringLiteral("Test Wi-Fi"); }
  [[nodiscard]] QString activeIp4Address() const { return QStringLiteral("192.0.2.10"); }
  [[nodiscard]] uint activeFrequencyMhz() const { return 5200; }
  [[nodiscard]] uint activeLinkSpeedMbps() const { return 866; }
  [[nodiscard]] QString downloadSpeedText() const { return QStringLiteral("12 Mbps"); }
  [[nodiscard]] QString uploadSpeedText() const { return QStringLiteral("2 Mbps"); }
  [[nodiscard]] QString connectionStatus() const { return QStringLiteral("Connected"); }
  [[nodiscard]] QAbstractItemModel* wifiNetworks() { return &networks_; }

  Q_INVOKABLE void setNetworkCount(int count) {
    QList<WifiNetwork> rows;
    for (int i = 0; i < count; ++i) {
      WifiNetwork network;
      network.ssid = QStringLiteral("Test Wi-Fi %1").arg(i);
      network.strength = 82;
      network.secured = true;
      network.known = true;
      network.connected = i == 0;
      rows.append(network);
    }
    networks_.setNetworks(rows);
  }

  Q_INVOKABLE void rescanWifi() {
    if (!available_ || !wifi_enabled_ || scanning_) {
      return;
    }
    last_error_.clear();
    scanning_ = true;
    emit scanChanged();
  }
  Q_INVOKABLE void finishScan(const QString& error) {
    scanning_ = false;
    last_error_ = error;
    emit scanChanged();
  }
  Q_INVOKABLE void setWifiEnabled(bool enabled) {
    wifi_enabled_ = enabled;
    if (!enabled) {
      finishScan({});
    }
    emit wifiEnabledChanged();
  }
  Q_INVOKABLE void connectNetwork(int /*row*/) {}
  Q_INVOKABLE void connectNetworkWithPassword(const QVariantMap& /*target*/, const QString& /*password*/) {}
  Q_INVOKABLE void disconnectActive() {}
  Q_INVOKABLE void openNetworkSettings() {}
  Q_INVOKABLE void clearLastError() {}

  void setAvailable(bool value) {
    if (available_ == value) {
      return;
    }
    available_ = value;
    emit availableChanged();
  }

 Q_SIGNALS:
  void typeChanged();
  void scanChanged();
  void availableChanged();
  void wifiEnabledChanged();

 private:
  int type_{1};
  bool scanning_{false};
  QString last_error_;
  bool available_{true};
  bool wifi_enabled_{true};
  WifiNetworkModel networks_;
};

class FakeWeatherService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool showInBar MEMBER show_in_bar_ NOTIFY preferencesChanged)
  Q_PROPERTY(bool compactMode MEMBER compact_mode_ NOTIFY preferencesChanged)
  Q_PROPERTY(bool showFeelsLike MEMBER show_feels_like_ NOTIFY preferencesChanged)
  Q_PROPERTY(bool showLocation MEMBER show_location_ NOTIFY preferencesChanged)
  Q_PROPERTY(QString temperatureUnit MEMBER temperature_unit_ NOTIFY preferencesChanged)
  Q_PROPERTY(QString windUnit MEMBER wind_unit_ NOTIFY preferencesChanged)
  Q_PROPERTY(QString pressureUnit MEMBER pressure_unit_ NOTIFY preferencesChanged)
  Q_PROPERTY(QString attribution MEMBER attribution_ NOTIFY preferencesChanged)
  Q_PROPERTY(QString status MEMBER status_ NOTIFY preferencesChanged)
  Q_PROPERTY(bool hasData READ hasData NOTIFY hasDataChanged)
  Q_PROPERTY(bool stale READ stale NOTIFY staleChanged)
  Q_PROPERTY(QString locationLabel READ locationLabel NOTIFY locationChanged)
  Q_PROPERTY(QVariant current READ current NOTIFY currentChanged)
  Q_PROPERTY(QVariantList hourly READ hourly NOTIFY forecastChanged)
  Q_PROPERTY(QVariantList daily READ daily NOTIFY forecastChanged)

 public:
  Q_INVOKABLE [[nodiscard]] double displayTemperature(double value, const QString& /*unused*/ = {}) const {
    if (temperature_unit_ == "°F") {
      return (value * 1.8) + 32;
    }
    return temperature_unit_ == "K" ? value + 273.15 : value;
  }
  Q_INVOKABLE [[nodiscard]] double displayWind(double value, const QString& /*unused*/ = {}) const {
    return wind_unit_ == "mph" ? value / 1.609344 : value;
  }
  Q_INVOKABLE [[nodiscard]] double displayPressure(double value, const QString& /*unused*/ = {}) const {
    return pressure_unit_ == "bar" ? value / 1000 : value;
  }
  Q_INVOKABLE [[nodiscard]] QString formatTemperature(double value, const QString& /*unused*/ = {}) const {
    return QString::number(qRound(displayTemperature(value))) + temperature_unit_;
  }

  [[nodiscard]] bool hasData() const { return has_data_; }
  [[nodiscard]] bool stale() const { return false; }
  [[nodiscard]] QString locationLabel() const { return location_label_; }
  [[nodiscard]] QVariant current() const { return current_; }
  [[nodiscard]] QVariantList hourly() const {
    if (empty_forecasts_) {
      return {};
    }
    if (hourly_override_.has_value()) {
      return *hourly_override_;
    }
    QVariantList rows;
    for (int i = 0; i < 6; ++i) {
      rows.append(QVariantMap{
          {
              "availableFields",
              QStringList{"timestamp", "temperature", "conditionId", "condition", "pop", "precipitation"},
          },
          {"timestamp", 1791118800 + (i * 3600)},
          {"temperature", 18 - i},
          {"conditionId", 801},
          {"provider", "openweather"},
          {"isDay", true},
          {"condition", "few clouds"},
          {"pop", 0.0},
          {"precipitation", 0.0},
      });
    }
    return rows;
  }
  [[nodiscard]] QVariantList daily() const {
    if (empty_forecasts_) {
      return {};
    }
    QVariantList rows;
    for (int i = 0; i < 5; ++i) {
      rows.append(QVariantMap{
          {
              "availableFields",
              QStringList{"date", "tempMin", "tempMax", "conditionId", "condition", "pop", "moonPhase"},
          },
          {"date", 1791118800 + (i * 86400)},
          {"tempMax", 18 + i},
          {"tempMin", 7 + i},
          {"conditionId", 801},
          {"provider", "openweather"},
          {"isDay", true},
          {"condition", "few clouds"},
          {"pop", 0.0},
          {"moonPhase", 0.75},
      });
    }
    return rows;
  }

  Q_INVOKABLE [[nodiscard]] QString iconPath(int /*condition_id*/, bool /*is_day*/) const {
    return QStringLiteral("qrc:/HolonightShell/weather/wsymbol_0001_sunny.svg");
  }

  void setHasData(bool value) {
    if (has_data_ == value) {
      return;
    }
    has_data_ = value;
    emit hasDataChanged();
  }

  Q_INVOKABLE void setLocationLabel(const QString& value) {
    if (location_label_ == value) {
      return;
    }
    location_label_ = value;
    emit locationChanged();
  }

  Q_INVOKABLE void setSunTimes(qint64 sunrise, qint64 sunset) {
    auto map = current_.toMap();
    map["sunrise"] = sunrise;
    map["sunset"] = sunset;
    current_ = map;
    emit currentChanged();
  }
  Q_INVOKABLE void setConditionDescription(const QString& description) {
    auto map = current_.toMap();
    map["condition"] = description;
    current_ = map;
    emit currentChanged();
  }
  Q_INVOKABLE void setCondition(int code) {
    auto map = current_.toMap();
    map["conditionId"] = code;
    current_ = map;
    emit currentChanged();
  }
  Q_INVOKABLE void setCurrentTemperature(double value) {
    QVariantMap map = current_.toMap();
    map[QStringLiteral("temperature")] = value;
    current_ = map;
    emit currentChanged();
  }

  Q_INVOKABLE void setAvailableFields(const QStringList& fields) {
    auto map = current_.toMap();
    map["availableFields"] = fields;
    current_ = map;
    emit currentChanged();
  }
  Q_INVOKABLE void setHourlyData(const QVariantList& values) {
    hourly_override_ = values;
    emit forecastChanged();
  }
  Q_INVOKABLE void resetHourlyData() {
    hourly_override_.reset();
    emit forecastChanged();
  }
  Q_INVOKABLE void setEmptyForecasts(bool empty) {
    empty_forecasts_ = empty;
    emit forecastChanged();
  }
 Q_SIGNALS:
  void forecastChanged();
  void preferencesChanged();
  void hasDataChanged();
  void staleChanged();
  void locationChanged();
  void currentChanged();

 private:
  std::optional<QVariantList> hourly_override_;
  bool empty_forecasts_{false};
  bool show_in_bar_{true};
  bool compact_mode_{false};
  bool show_feels_like_{true};
  bool show_location_{true};
  QString temperature_unit_{QStringLiteral("°C")};
  QString wind_unit_{QStringLiteral("km/h")};
  QString pressure_unit_{QStringLiteral("hPa")};
  QString attribution_{QStringLiteral("OpenWeatherMap")};
  QString status_;
  bool has_data_{true};
  QString location_label_{QStringLiteral("Lviv, Ukraine")};
  QVariant current_{QVariantMap{
      {
          "availableFields",
          QStringList{
              "temperature",
              "humidity",
              "visibility",
              "pressure",
              "uvi",
              "windSpeed",
              "windGust",
              "windDirection",
              "aqi",
              "timeUpdated",
              "feelsLike",
              "condition",
              "conditionId",
              "sunrise",
              "sunset",
          },
      },
      {QStringLiteral("temperature"), 18.0},
      {QStringLiteral("humidity"), 73},
      {QStringLiteral("visibility"), 10.0},
      {QStringLiteral("pressure"), 1026},
      {QStringLiteral("uvi"), 0.0},
      {QStringLiteral("windSpeed"), 10},
      {QStringLiteral("windGust"), 18},
      {QStringLiteral("windDirection"), 270},
      {QStringLiteral("aqi"), 2},
      {QStringLiteral("timeUpdated"), QStringLiteral("2026-10-04T12:00:00Z")},
      {QStringLiteral("feelsLike"), 17.0},
      {QStringLiteral("condition"), QStringLiteral("clear sky")},
      {QStringLiteral("conditionId"), 800},
      {"provider", "openweather"},
      {"isDay", true},
      {QStringLiteral("sunrise"), 0},
      {QStringLiteral("sunset"), QVariant::fromValue<qint64>(4102444800)},
  }};
};

class FakeBrightnessService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool hasBacklight READ hasBacklight CONSTANT)
  Q_PROPERTY(int brightnessPercent READ brightnessPercent NOTIFY brightnessPercentChanged)
  Q_PROPERTY(int writeCount READ writeCount NOTIFY writesChanged)
  Q_PROPERTY(int lastWritten READ lastWritten NOTIFY writesChanged)

 public:
  [[nodiscard]] bool hasBacklight() const { return true; }
  [[nodiscard]] int brightnessPercent() const { return brightness_percent_; }
  [[nodiscard]] int writeCount() const { return write_count_; }
  [[nodiscard]] int lastWritten() const { return last_written_; }

  Q_INVOKABLE void setBrightnessPercent(int value) {
    brightness_percent_ = value;
    last_written_ = value;
    ++write_count_;
    emit brightnessPercentChanged(value);
    emit writesChanged();
  }

  Q_INVOKABLE void resetWrites() {
    write_count_ = 0;
    last_written_ = 0;
    emit writesChanged();
  }

 Q_SIGNALS:
  void brightnessPercentChanged(int percent);
  void writesChanged();

 private:
  int brightness_percent_{50};
  int write_count_{0};
  int last_written_{0};
};

class FakeSessionService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool lockerAvailable MEMBER locker_available NOTIFY capabilitiesChanged)
  Q_PROPERTY(bool logoutSupported MEMBER logout_supported NOTIFY capabilitiesChanged)
 public:
  bool locker_available{true};
  bool logout_supported{true};
  Q_INVOKABLE void lockScreen() { emit dispatched("lock"); }
  Q_INVOKABLE void logout() { emit dispatched("logout"); }
  Q_INVOKABLE void sleep() { emit dispatched("sleep"); }
  Q_INVOKABLE void reboot() { emit dispatched("reboot"); }
  Q_INVOKABLE void shutdown() { emit dispatched("shutdown"); }
 Q_SIGNALS:
  void dispatched(const QString& action);
  void capabilitiesChanged();
};

class FakeSessionOverlaySurface : public QObject {
  Q_OBJECT

 public:
  explicit FakeSessionOverlaySurface(FakeSessionService& session) : session_(session) {}

  Q_INVOKABLE void open(const QString& monitor) { emit opened(monitor); }
  Q_INVOKABLE void dismiss() { emit dismissed(); }
  Q_INVOKABLE void commit(int action) {
    using Command = void (FakeSessionService::*)();
    static constexpr Command commands[] = {&FakeSessionService::lockScreen, &FakeSessionService::logout,
                                           &FakeSessionService::sleep, &FakeSessionService::reboot,
                                           &FakeSessionService::shutdown};
    (session_.*commands[action])();
  }

 Q_SIGNALS:
  void opened(const QString& monitor);
  void dismissed();

 private:
  FakeSessionService& session_;
};

class FakeSystemInfoService : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString name READ name CONSTANT)
  Q_PROPERTY(QString displayName READ displayName CONSTANT)
  Q_PROPERTY(QString logoIconName READ logoIconName CONSTANT)
  Q_PROPERTY(QString logoSource READ logoSource NOTIFY logoChanged)
  Q_PROPERTY(bool logoTinted READ logoTinted NOTIFY logoChanged)

  Q_PROPERTY(QUrl avatarSource READ avatarSource NOTIFY profileChanged)
  Q_PROPERTY(QString userName READ userName CONSTANT)
  Q_PROPERTY(QString realName READ realName CONSTANT)

 public:
  [[nodiscard]] QUrl avatarSource() const { return {}; }
  [[nodiscard]] QString userName() const { return {}; }
  [[nodiscard]] QString realName() const { return {}; }

  [[nodiscard]] QString name() const { return QStringLiteral("Holonight Test"); }
  [[nodiscard]] QString displayName() const { return QStringLiteral("Test"); }
  [[nodiscard]] QString logoIconName() const { return QStringLiteral("computer-symbolic"); }
  [[nodiscard]] QString logoSource() const { return logo_source_; }
  [[nodiscard]] bool logoTinted() const { return logo_tinted_; }

  Q_INVOKABLE void setLogo(const QString& source, bool tinted) {
    logo_source_ = source;
    logo_tinted_ = tinted;
    emit logoChanged();
  }

 Q_SIGNALS:
  void logoChanged();
  void profileChanged();

 private:
  QString logo_source_{QStringLiteral("qrc:/HolonightShell/linux-logo/archlinux.svg")};
  bool logo_tinted_{true};
};

class FakeAppearanceService : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString scheme READ scheme CONSTANT)
  Q_PROPERTY(QString accent READ accent CONSTANT)
  Q_PROPERTY(QString colorMode READ colorMode CONSTANT)
  Q_PROPERTY(QString uiFont READ uiFont CONSTANT)
  Q_PROPERTY(QString monospaceFont READ monospaceFont CONSTANT)
  Q_PROPERTY(QString titleFont READ titleFont CONSTANT)
  Q_PROPERTY(QString displayFont READ displayFont CONSTANT)
  Q_PROPERTY(int uiFontSize READ uiFontSize CONSTANT)
  Q_PROPERTY(int monospaceFontSize READ monospaceFontSize CONSTANT)
  Q_PROPERTY(int titleFontSize READ titleFontSize CONSTANT)
  Q_PROPERTY(int displayFontSize READ displayFontSize CONSTANT)
  Q_PROPERTY(QString iconTheme READ iconTheme CONSTANT)
  Q_PROPERTY(QString fallbackIconTheme READ fallbackIconTheme CONSTANT)
  Q_PROPERTY(QString cursorTheme READ cursorTheme CONSTANT)
  Q_PROPERTY(qreal layoutScale READ layoutScale CONSTANT)
  Q_PROPERTY(QString shapeStyle READ shapeStyle CONSTANT)
  Q_PROPERTY(qreal shapeScale READ shapeScale CONSTANT)
  Q_PROPERTY(bool hasBaseRadius READ hasBaseRadius CONSTANT)
  Q_PROPERTY(qreal baseRadius READ baseRadius CONSTANT)
  Q_PROPERTY(bool hasBaseChamfer READ hasBaseChamfer CONSTANT)
  Q_PROPERTY(qreal baseChamfer READ baseChamfer CONSTANT)
  Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)
  Q_PROPERTY(bool debugOverlays READ debugOverlays CONSTANT)

 public:
  [[nodiscard]] QString scheme() const { return QStringLiteral("holonight-dark"); }
  [[nodiscard]] QString accent() const { return QStringLiteral("blue"); }
  [[nodiscard]] QString colorMode() const { return QStringLiteral("dark"); }
  [[nodiscard]] QString uiFont() const { return QStringLiteral("Sans"); }
  [[nodiscard]] QString monospaceFont() const { return QStringLiteral("Monospace"); }
  [[nodiscard]] QString titleFont() const { return QStringLiteral("Sans"); }
  [[nodiscard]] QString displayFont() const { return QStringLiteral("Sans"); }
  [[nodiscard]] int uiFontSize() const { return 12; }
  [[nodiscard]] int monospaceFontSize() const { return 12; }
  [[nodiscard]] int titleFontSize() const { return 8; }
  [[nodiscard]] int displayFontSize() const { return 20; }
  [[nodiscard]] QString iconTheme() const { return QStringLiteral("HoloNight"); }
  [[nodiscard]] QString fallbackIconTheme() const { return QStringLiteral("hicolor"); }
  [[nodiscard]] QString cursorTheme() const { return QStringLiteral("default"); }
  [[nodiscard]] qreal layoutScale() const { return 1.0; }
  [[nodiscard]] QString shapeStyle() const { return QStringLiteral("inherit"); }
  [[nodiscard]] qreal shapeScale() const { return 1.0; }
  [[nodiscard]] bool hasBaseRadius() const { return false; }
  [[nodiscard]] qreal baseRadius() const { return 0.0; }
  [[nodiscard]] bool hasBaseChamfer() const { return false; }
  [[nodiscard]] qreal baseChamfer() const { return 0.0; }
  [[nodiscard]] int revision() const { return 0; }
  [[nodiscard]] bool debugOverlays() const { return false; }

 Q_SIGNALS:
  void revisionChanged();
};

class FakePopupSurface : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool popupVisible READ popupVisible NOTIFY popupVisibleChanged)

 public:
  [[nodiscard]] bool popupVisible() const { return false; }
  Q_INVOKABLE void show(const QString& /*monitor_name*/) {}
  Q_INVOKABLE void hide() {}

 Q_SIGNALS:
  void popupVisibleChanged();
};

class FakeHeadsetService : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList devices MEMBER devices NOTIFY devicesChanged)
  Q_PROPERTY(QVariantMap selected READ selected NOTIFY devicesChanged)
  Q_PROPERTY(bool writing MEMBER writing NOTIFY writingChanged)
  Q_PROPERTY(bool busy MEMBER busy NOTIFY busyChanged)
  Q_PROPERTY(QString error READ error NOTIFY devicesChanged)
  Q_PROPERTY(int writes MEMBER writes NOTIFY writesChanged)
  Q_PROPERTY(int queries MEMBER queries NOTIFY queriesChanged)

 public:
  QVariantList devices;
  int writes = 0;
  int queries = 0;
  QVariantMap selected() const { return devices.value(0).toMap(); }
  bool busy = false;
  bool writing = false;
  QString error() const { return {}; }
  Q_INVOKABLE void refresh() {
    ++queries;
    emit queriesChanged();
  }
  Q_INVOKABLE void setSidetone(int) { recordWrite(); }
  Q_INVOKABLE void setPreset(int) { recordWrite(); }
  Q_INVOKABLE void setAutoOff(int) { recordWrite(); }
  Q_INVOKABLE void setEqualizer(const QVariantList&) { recordWrite(); }

 Q_SIGNALS:
  void devicesChanged();
  void busyChanged();
  void writingChanged();
  void writesChanged();
  void queriesChanged();

 private:
  void recordWrite() {
    ++writes;
    emit writesChanged();
  }
};

class FakeStatusPopupSurface : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool popupVisible READ popupVisible NOTIFY popupVisibleChanged)
  Q_PROPERTY(QString activePopupId READ activePopupId NOTIFY popupVisibleChanged)
  Q_PROPERTY(int hideCount READ hideCount NOTIFY hideCountChanged)

 public:
  [[nodiscard]] bool popupVisible() const { return !active_popup_id_.isEmpty(); }
  [[nodiscard]] QString activePopupId() const { return active_popup_id_; }
  Q_PROPERTY(QString monitor MEMBER monitor NOTIFY popupVisibleChanged)
  Q_PROPERTY(int anchorX MEMBER anchor_x NOTIFY popupVisibleChanged)
  Q_PROPERTY(int anchorWidth MEMBER anchor_width NOTIFY popupVisibleChanged)
  QString monitor;
  int anchor_x{};
  int anchor_width{};
  Q_INVOKABLE void toggle(const QString& id, const QString& output, int x, int width) {
    monitor = output;
    anchor_x = x;
    anchor_width = width;
    setActivePopupId(id == active_popup_id_ ? QString{} : id);
  }
  Q_INVOKABLE void setActivePopupId(const QString& popup_id) {
    active_popup_id_ = popup_id;
    Q_EMIT popupVisibleChanged();
  }
  [[nodiscard]] int hideCount() const { return hide_count_; }
  Q_INVOKABLE void hide() {
    ++hide_count_;
    setActivePopupId({});
    Q_EMIT hideCountChanged();
  }

 Q_SIGNALS:
  void hideCountChanged();
  void popupVisibleChanged();

 private:
  int hide_count_{0};
  QString active_popup_id_;
};

class FakeTrayMenuSurface : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool menuVisible READ menuVisible NOTIFY menuVisibleChanged)

 public:
  [[nodiscard]] bool menuVisible() const { return false; }

 Q_SIGNALS:
  void menuVisibleChanged();
};

class FakeSettingsNavigationService : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString lastOpenedPage READ lastOpenedPage NOTIFY lastOpenedPageChanged)
  Q_PROPERTY(QString lastConnector READ lastConnector NOTIFY lastOpenedPageChanged)

 public:
  [[nodiscard]] QString lastOpenedPage() const { return last_opened_page_; }
  [[nodiscard]] QString lastConnector() const { return last_connector_; }
  Q_INVOKABLE void activate() { openPage({}); }
  Q_INVOKABLE void openWallpaper(const QString& connector) {
    last_connector_ = connector;
    openPage(QStringLiteral("wallpaper"));
  }
  Q_INVOKABLE void openPage(const QString& page_key) {
    last_opened_page_ = page_key;
    Q_EMIT lastOpenedPageChanged();
  }

 Q_SIGNALS:
  void lastOpenedPageChanged();

 private:
  QString last_opened_page_;
  QString last_connector_;
};

class FakeTooltipSurface : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool suppressed READ suppressed WRITE setSuppressed NOTIFY suppressedChanged)
  Q_PROPERTY(int anchorX READ anchorX NOTIFY tooltipVisibleChanged)
  Q_PROPERTY(int anchorWidth READ anchorWidth NOTIFY tooltipVisibleChanged)
  Q_PROPERTY(bool tooltipVisible READ tooltipVisible NOTIFY tooltipVisibleChanged)
  Q_PROPERTY(QString iconName READ iconName NOTIFY tooltipChanged)
  Q_PROPERTY(QString title READ title NOTIFY tooltipChanged)
  Q_PROPERTY(QString description READ description NOTIFY tooltipChanged)
  Q_PROPERTY(int batteryPercent READ batteryPercent NOTIFY tooltipChanged)
  Q_PROPERTY(bool charging READ charging NOTIFY tooltipChanged)
  Q_PROPERTY(int signalStrength READ signalStrength NOTIFY tooltipChanged)

 public:
  [[nodiscard]] bool tooltipVisible() const { return tooltip_visible_; }
  [[nodiscard]] QString iconName() const { return icon_name_; }
  [[nodiscard]] QString title() const { return title_; }
  [[nodiscard]] QString description() const { return description_; }
  [[nodiscard]] int batteryPercent() const { return battery_percent_; }
  [[nodiscard]] bool charging() const { return charging_; }
  [[nodiscard]] int signalStrength() const { return signal_strength_; }
  [[nodiscard]] bool suppressed() const { return suppressed_; }
  [[nodiscard]] int anchorX() const { return anchor_x_; }
  [[nodiscard]] int anchorWidth() const { return anchor_width_; }

  void setSuppressed(bool suppressed) {
    suppressed_ = suppressed;
    if (suppressed_) {
      cancelHovers();
    }
    Q_EMIT suppressedChanged();
  }

  Q_INVOKABLE void cancelHovers(const QString& output = {}) {
    if (output.isEmpty() || output == output_) {
      clearOwner();
    }
    Q_EMIT hoversCancelled(output);
  }

  Q_INVOKABLE void showFor(QObject* owner, const QString& output, int x, int width, const QString& title,
                           const QString& description, const QString& icon_name, int battery_percent, bool charging,
                           int signal_strength) {
    if (suppressed_) {
      return;
    }
    disconnect(owner_destroyed_);
    owner_ = owner;
    owner_destroyed_ = connect(owner, &QObject::destroyed, this, &FakeTooltipSurface::clearOwner);
    output_ = output;
    anchor_x_ = x;
    anchor_width_ = width;
    updateFor(owner, title, description, icon_name, battery_percent, charging, signal_strength);
    tooltip_visible_ = true;
    Q_EMIT tooltipVisibleChanged();
  }

  Q_INVOKABLE void updateFor(QObject* owner, const QString& title, const QString& description, const QString& icon_name,
                             int battery_percent, bool charging, int signal_strength) {
    if (!owner || owner != owner_) {
      return;
    }
    if (title_ != title || description_ != description || icon_name_ != icon_name ||
        battery_percent_ != battery_percent || charging_ != charging || signal_strength_ != signal_strength) {
      title_ = title;
      description_ = description;
      icon_name_ = icon_name;
      battery_percent_ = battery_percent;
      charging_ = charging;
      signal_strength_ = signal_strength;
      Q_EMIT tooltipChanged();
    }
  }

  Q_INVOKABLE void hideFor(QObject* owner) {
    if (owner && owner == owner_) {
      clearOwner();
    }
  }

 Q_SIGNALS:
  void tooltipVisibleChanged();
  void tooltipChanged();
  void suppressedChanged();
  void hoversCancelled(const QString& output);

 private:
  void clearOwner() {
    disconnect(owner_destroyed_);
    owner_.clear();
    if (tooltip_visible_) {
      tooltip_visible_ = false;
      Q_EMIT tooltipVisibleChanged();
    }
  }

  QMetaObject::Connection owner_destroyed_;
  QPointer<QObject> owner_;
  QString output_;
  bool suppressed_ = false;
  int anchor_x_ = 0;
  int anchor_width_ = 0;
  bool tooltip_visible_ = false;
  QString icon_name_;
  QString title_;
  QString description_;
  int battery_percent_ = 100;
  bool charging_ = false;
  int signal_strength_ = 100;
};

class FakeNotificationModel : public QAbstractListModel {
  Q_OBJECT
 public:
  explicit FakeNotificationModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}

  // NOLINTNEXTLINE(cppcoreguidelines-use-enum-class,performance-enum-size): Qt role API.
  enum Roles {
    NotifIdRole = Qt::UserRole + 1,
    SummaryRole,
    BodyRole,
    AppIconRole,
    ActionsRole,
    HasDefaultActionRole,
    AccentKindRole,
    UrgencyRole,
    IsResidentRole,
    MonitorRole,
    LifecycleRole,
    CreatedAtMsRole,
    GroupIdRole,
    PreviewRole,
    MembersRole,
    MemberCountRole,
  };

  [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override {
    Q_UNUSED(parent);
    return static_cast<int>(list_.size());
  }

  [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override {
    if (!index.isValid() || index.row() < 0 || index.row() >= list_.size()) {
      return {};
    }
    const auto& item = list_.at(index.row());
    switch (role) {
      case NotifIdRole:
        return item.value(QStringLiteral("notifId"));
      case SummaryRole:
        return item.value(QStringLiteral("summary"));
      case BodyRole:
        return item.value(QStringLiteral("body"));
      case AppIconRole:
        return item.value(QStringLiteral("appIcon"));
      case ActionsRole:
        return item.value(QStringLiteral("actions"));
      case HasDefaultActionRole:
        return item.value(QStringLiteral("hasDefaultAction"));
      case AccentKindRole:
        return item.value(QStringLiteral("accentKind"));
      case UrgencyRole:
        return item.value(QStringLiteral("urgency"));
      case IsResidentRole:
        return item.value(QStringLiteral("isResident"));
      case MonitorRole:
        return item.value(QStringLiteral("monitor"));
      case LifecycleRole:
        return item.value(QStringLiteral("lifecycle"));
      case CreatedAtMsRole:
        return item.value(QStringLiteral("createdAtMs"));
      case GroupIdRole:
        return item.value(QStringLiteral("groupId"));
      case PreviewRole:
        return item.value(QStringLiteral("preview"));
      case MembersRole:
        return item.value(QStringLiteral("members"));
      case MemberCountRole:
        return item.value(QStringLiteral("memberCount"));
      default:
        return {};
    }
  }

  [[nodiscard]] QHash<int, QByteArray> roleNames() const override {
    return {
        {NotifIdRole, "notifId"},         {SummaryRole, "summary"},     {BodyRole, "body"},
        {AppIconRole, "appIcon"},         {ActionsRole, "actions"},     {HasDefaultActionRole, "hasDefaultAction"},
        {AccentKindRole, "accentKind"},   {UrgencyRole, "urgency"},     {IsResidentRole, "isResident"},
        {MonitorRole, "monitor"},         {LifecycleRole, "lifecycle"}, {CreatedAtMsRole, "createdAtMs"},
        {GroupIdRole, "groupId"},         {PreviewRole, "preview"},     {MembersRole, "members"},
        {MemberCountRole, "memberCount"},
    };
  }

  void setGroup(const QVariantMap& group) {
    if (list_.isEmpty()) {
      setNotifications({group});
    } else {
      list_.replace(0, group);
      emit dataChanged(index(0), index(0));
    }
  }

  void setNotifications(const QVariantList& list) {
    beginResetModel();
    list_.clear();
    for (const auto& var : list) {
      list_.append(var.toMap());
    }
    endResetModel();
  }

 private:
  QList<QVariantMap> list_;
};

class FakeNotificationService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool dndEnabled MEMBER dnd_enabled_ NOTIFY dndEnabledChanged)
  Q_PROPERTY(bool daemonConflict READ daemonConflict CONSTANT)
  Q_PROPERTY(QString daemonConflictOwner READ daemonConflictOwner CONSTANT)
  Q_PROPERTY(int unreadCount READ unreadCount NOTIFY unreadCountChanged)
  Q_PROPERTY(QString unreadAppNames READ unreadAppNames NOTIFY unreadCountChanged)

 public:
  [[nodiscard]] bool daemonConflict() const { return false; }
  [[nodiscard]] QString daemonConflictOwner() const { return {}; }
  FakeNotificationService() : groups_(this), members_(this) {
    setToastGroup({
        QVariantMap{
            {QStringLiteral("notifId"), 42},
            {QStringLiteral("summary"), QStringLiteral("Test Notification")},
            {QStringLiteral("body"), QStringLiteral("This is a smoke test notification")},
            {QStringLiteral("appIcon"), QStringLiteral("dialog-information")},
            {QStringLiteral("actions"), QVariantList{}},
            {QStringLiteral("hasDefaultAction"), true},
            {QStringLiteral("accentKind"), QStringLiteral("cyan")},
            {QStringLiteral("createdAtMs"), 1718000000000LL},
        },
    });
  }

  [[nodiscard]] int unreadCount() const { return unread_count_; }
  [[nodiscard]] QString unreadAppNames() const { return unread_app_names_; }
  [[nodiscard]] Q_INVOKABLE uint32_t lastActionId() const { return last_action_id_; }
  [[nodiscard]] Q_INVOKABLE QString lastActionKey() const { return last_action_key_; }
  [[nodiscard]] Q_INVOKABLE uint32_t lastDismissId() const { return last_dismiss_id_; }

  Q_INVOKABLE void setUnreadState(int count, const QString& app_names) {
    unread_count_ = count;
    unread_app_names_ = app_names;
    emit unreadCountChanged();
  }

  Q_INVOKABLE void setHistoryGroups(QVariantList groups) {
    history_groups_ = std::move(groups);
    Q_EMIT historyChanged();
  }
  Q_INVOKABLE QVariantList historyByDay() const { return history_groups_; }
  Q_INVOKABLE void setRecentHistory(QVariantList entries) {
    recent_history_ = std::move(entries);
    Q_EMIT historyChanged();
  }
  [[nodiscard]] Q_INVOKABLE QVariantList recentHistory(int max_items) const {
    return max_items > 0 ? recent_history_.mid(0, max_items) : QVariantList{};
  }
  Q_INVOKABLE void removeHistoryEntries(const QStringList& ids) {
    const auto selected = [&ids](const QVariant& entry) {
      return ids.contains(entry.toMap().value("historyId").toString());
    };
    QVariantList remaining;
    for (const auto& entry : std::as_const(history_groups_)) {
      auto group = entry.toMap();
      auto members = group.value("members").toList();
      if (members.removeIf(selected)) {
        if (members.isEmpty()) {
          continue;
        }
        group.insert(members.front().toMap());
        group["members"] = members;
        group["totalCount"] = members.size();
      }
      remaining.append(group);
    }
    if (remaining != history_groups_) {
      recent_history_.removeIf(selected);
      setHistoryGroups(remaining);
    }
  }
  Q_INVOKABLE void clearHistory() {
    recent_history_.clear();
    setHistoryGroups({});
  }

  [[nodiscard]] Q_INVOKABLE QVariantList recentHistoryGrouped(int max_groups) const {
    if (max_groups >= history_groups_.size()) {
      return history_groups_;
    }
    return history_groups_.mid(0, max_groups);
  }

  [[nodiscard]] Q_INVOKABLE QAbstractItemModel* toastGroupsForMonitor(const QString& /*monitor_name*/) {
    return &groups_;
  }

  Q_INVOKABLE void setToastGroup(const QVariantList& entries) {
    members_.setNotifications(entries);
    if (entries.isEmpty()) {
      groups_.setNotifications({});
      return;
    }
    groups_.setGroup({{QStringLiteral("groupId"), 42},
                      {QStringLiteral("preview"), entries.front()},
                      {QStringLiteral("members"), QVariant::fromValue<QAbstractItemModel*>(&members_)},
                      {QStringLiteral("memberCount"), static_cast<int>(entries.size())}});
  }

  Q_INVOKABLE void invokeAction(uint32_t notif_id, const QString& action_key) {
    last_action_id_ = notif_id;
    last_action_key_ = action_key;
  }

  Q_INVOKABLE void dismiss(uint32_t notif_id) { last_dismiss_id_ = notif_id; }
  Q_INVOKABLE void dismissGroup(uint32_t group_id) { last_dismiss_id_ = group_id; }
  Q_INVOKABLE void setGroupHovered(uint32_t /*group_id*/, bool /*hovered*/) {}

 Q_SIGNALS:
  void unreadCountChanged();
  void historyChanged();
  void notificationClosed(uint identifier, uint reason);
  void dndEnabledChanged();

 private:
  bool dnd_enabled_{false};
  int unread_count_{0};
  QString unread_app_names_;
  QVariantList history_groups_;
  QVariantList recent_history_;
  uint32_t last_action_id_{0};
  QString last_action_key_;
  uint32_t last_dismiss_id_{0};
  FakeNotificationModel groups_;
  FakeNotificationModel members_;
};

class FakeCalendarService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool hasCalendars MEMBER configured_ NOTIFY cachedEventsChanged)
  Q_PROPERTY(QString weekStartDay READ weekStartDay CONSTANT)
  Q_PROPERTY(QVariantList calendarEvents MEMBER calendar_events_ NOTIFY cachedEventsChanged)
  Q_PROPERTY(QAbstractItemModel* activeEvents READ activeEvents CONSTANT)
  Q_PROPERTY(QAbstractItemModel* upcomingEvents READ upcomingEvents CONSTANT)
  Q_PROPERTY(int upcomingState MEMBER state_ NOTIFY cachedEventsChanged)
  Q_PROPERTY(QString lastError READ lastError CONSTANT)
 public:
  // NOLINTNEXTLINE(cppcoreguidelines-use-enum-class,performance-enum-size): Qt role API.
  enum State { Ready, Loading, ConnectError, Offline };
  Q_ENUM(State)
  [[nodiscard]] QString weekStartDay() const { return QStringLiteral("Mon"); }
  [[nodiscard]] QAbstractItemModel* activeEvents() { return &active_; }
  Q_INVOKABLE void setCards(int active, int upcoming) {
    auto cards = [](int count, int offset) {
      QList<CalendarEvent> result;
      for (int i = 0; i < count; ++i) {
        CalendarEvent event;
        event.title = QStringLiteral("Meeting %1").arg(i);
        event.start_time = QDateTime::currentDateTimeUtc().addSecs(offset);
        event.end_time = event.start_time.addSecs(3600);
        event.calendar_color = "#654321";
        result.append(event);
      }
      return result;
    };
    active_.setEvents(cards(active, -1800));
    events_.setEvents(cards(upcoming, 1800));
  }
  [[nodiscard]] QAbstractItemModel* upcomingEvents() { return &events_; }
  bool configured_{false};
  int state_{Ready};
  [[nodiscard]] QString lastError() const { return {}; }
  Q_INVOKABLE QString indicatorColor(const QString& value, const QString& background) const {
    return CalendarColors::contrast(value, background);
  }
  Q_INVOKABLE void notifySidebarOpened() {}
  Q_INVOKABLE QVariantList eventsForDates(const QString&, const QString&) const { return calendar_events_; }

 Q_SIGNALS:
  void cachedEventsChanged();

 private:
  CalendarEventModel events_, active_;
  QVariantList calendar_events_;
};

class FakeSessionIntegrationService : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList diagnostics READ diagnostics CONSTANT)
  Q_PROPERTY(QString overallStatus READ overallStatus CONSTANT)
  Q_PROPERTY(bool refreshInProgress READ busy CONSTANT)
  Q_PROPERTY(bool rebuildInProgress READ busy CONSTANT)
 public:
  [[nodiscard]] QVariantList diagnostics() const { return {}; }
  [[nodiscard]] QString overallStatus() const { return QStringLiteral("ok"); }
  [[nodiscard]] bool busy() const { return false; }
  Q_INVOKABLE void refresh() {}
  Q_INVOKABLE void rebuildCaches() {}
};

class FakeMimeService : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString defaultBrowser READ defaultApp CONSTANT)
  Q_PROPERTY(QString defaultTerminal READ defaultApp CONSTANT)
  Q_PROPERTY(QString defaultFileManager READ defaultApp CONSTANT)
  Q_PROPERTY(QString defaultImageViewer READ defaultApp CONSTANT)
  Q_PROPERTY(QString defaultTextEditor READ defaultApp CONSTANT)
  Q_PROPERTY(QString defaultVideoPlayer READ defaultApp CONSTANT)
 public:
  [[nodiscard]] QString defaultApp() const { return {}; }
};

class FakeIdleService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool idleInhibited MEMBER inhibited_ NOTIFY idleInhibitedChanged)
 Q_SIGNALS:
  void idleInhibitedChanged();

 private:
  bool inhibited_{false};
};

class FakeNotificationRuleModel : public QAbstractListModel {
  Q_OBJECT

 public:
  // NOLINTNEXTLINE(cppcoreguidelines-use-enum-class,performance-enum-size): Qt role API.
  enum Role {
    AppNameRole = Qt::UserRole + 1,
    DisplayNameRole,
    DisplayIconRole,
    RuleEnabledRole,
    UrgencyFilterRole,
  };
  Q_ENUM(Role)

  [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 10; }

  [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
      return {};
    }
    switch (role) {
      case AppNameRole:
        return QStringLiteral("Test App %1").arg(index.row() + 1);
      case DisplayNameRole:
        return QStringLiteral("Test Application %1").arg(index.row() + 1);
      case DisplayIconRole:
        return QStringLiteral("application-x-executable");
      case RuleEnabledRole:
        return true;
      case UrgencyFilterRole:
        return 0;
      default:
        return {};
    }
  }

  Q_INVOKABLE void setEnabled(int /*row*/, bool /*enabled*/) {}
  Q_INVOKABLE void setUrgencyFilter(int /*row*/, int /*filter*/) {}

 protected:
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override {
    return {
        {AppNameRole, "appName"},         {DisplayNameRole, "displayName"},     {DisplayIconRole, "displayIcon"},
        {RuleEnabledRole, "ruleEnabled"}, {UrgencyFilterRole, "urgencyFilter"},
    };
  }
};

class FakeSidebarManager : public QObject {
  Q_OBJECT

 public:
  [[nodiscard]] QString lastToggledMonitor() const { return last_toggled_monitor_; }

  Q_INVOKABLE void toggle(const QString& monitor_name, const QString& /*trigger*/ = {}) {
    last_toggled_monitor_ = monitor_name;
  }
  Q_INVOKABLE void close(const QString& /*monitor_name*/ = {}) {}
  Q_INVOKABLE void onCurrentTabChanged(const QString& /*monitor_name*/, int /*tab_index*/) {}
  Q_INVOKABLE bool screenshotAvailable() const { return false; }
  Q_INVOKABLE void captureArea(const QString& /*monitor_name*/) {}
  Q_INVOKABLE void onClosingAnimationFinished(const QString& /*monitor_name*/) {}

 private:
  QString last_toggled_monitor_;
};

class FakeLauncherResults : public QStandardItemModel {
  Q_OBJECT

 Q_SIGNALS:
  void resultsChanging(bool catalogChanged);
};

class FakeLauncherService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool launchPending READ launchPending CONSTANT)
  Q_PROPERTY(QString launchError READ launchError CONSTANT)
  Q_PROPERTY(int lastLaunchedIndex READ lastLaunchedIndex NOTIFY launchRecorded)
  Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
  Q_PROPERTY(int selectedIndex READ selectedIndex WRITE setSelectedIndex NOTIFY selectedIndexChanged)
  Q_PROPERTY(int resultCount READ resultCount NOTIFY resultCountChanged)
  Q_PROPERTY(QAbstractItemModel* results READ results CONSTANT)
  Q_PROPERTY(QString activeCategory READ activeCategory NOTIFY activeCategoryChanged)
  Q_PROPERTY(int appResultCount READ appResultCount CONSTANT)
  Q_PROPERTY(int actionResultCount READ actionResultCount CONSTANT)
  Q_PROPERTY(QString selectedEntryName READ selectedEntryName CONSTANT)
  Q_PROPERTY(QString selectedEntryIcon READ selectedEntryIcon CONSTANT)
  Q_PROPERTY(QString selectedEntryDesktopFile READ selectedEntryDesktopFile CONSTANT)
  Q_PROPERTY(QVariantList selectedEntryActions READ selectedEntryActions CONSTANT)

 public:
  [[nodiscard]] bool launchPending() const { return false; }
  [[nodiscard]] QString launchError() const { return {}; }
  Q_INVOKABLE [[nodiscard]] QString iconForAppId(const QString& app) const { return icons_.value(app); }
  Q_INVOKABLE void setAppIcon(const QString& app, const QString& icon) {
    icons_.insert(app, icon);
    emit entriesUpdated();
  }

 private:
  QHash<QString, QString> icons_;

 public:
  Q_SIGNAL void entriesUpdated();
  FakeLauncherService() {
    results_.setItemRoleNames({
        {Qt::UserRole, "name"},
        {Qt::UserRole + 1, "subtitle"},
        {Qt::UserRole + 2, "iconName"},
        {Qt::UserRole + 3, "desktopFile"},
        {Qt::UserRole + 4, "isAction"},
        {Qt::UserRole + 5, "actionParent"},
        {Qt::UserRole + 6, "actionExec"},
        {Qt::UserRole + 7, "actionIndex"},
        {Qt::UserRole + 8, "isActionSection"},
    });
    seedResults({QVariantMap{{"name", "App 1"}}, QVariantMap{{"name", "App 2"}}});
  }
  [[nodiscard]] int lastLaunchedIndex() const { return last_launched_index_; }
  Q_INVOKABLE void resetLaunchRecord() {
    last_launched_index_ = -1;
    emit launchRecorded();
  }
  Q_INVOKABLE void seedResults(const QVariantList& rows) {
    emit results_.resultsChanging(true);
    results_.removeRows(0, results_.rowCount());
    const auto roles = results_.roleNames();
    for (const auto& row : rows) {
      const auto values = row.toMap();
      auto* item = new QStandardItem;
      for (auto it = roles.cbegin(); it != roles.cend(); ++it) {
        QVariant fallback = QString();
        if (it.value() == "isAction") {
          fallback = false;
        }
        if (it.value() == "actionIndex") {
          fallback = -1;
        }
        item->setData(values.value(QString::fromUtf8(it.value()), fallback), it.key());
      }
      results_.appendRow(item);
    }
    setSelectedIndex(rows.isEmpty() ? -1 : 0);
    emit resultCountChanged();
  }

  [[nodiscard]] QString query() const { return query_; }
  [[nodiscard]] int selectedIndex() const { return selected_index_; }
  [[nodiscard]] int resultCount() const { return results_.rowCount(); }
  [[nodiscard]] QAbstractItemModel* results() { return &results_; }
  [[nodiscard]] QString activeCategory() const { return active_category_; }
  [[nodiscard]] int appResultCount() const { return 2; }
  [[nodiscard]] int actionResultCount() const { return 1; }
  [[nodiscard]] QString selectedEntryName() const { return QStringLiteral("Firefox Web Browser"); }
  [[nodiscard]] QString selectedEntryIcon() const { return QStringLiteral("firefox"); }
  [[nodiscard]] QString selectedEntryDesktopFile() const { return QStringLiteral("firefox.desktop"); }
  [[nodiscard]] QVariantList selectedEntryActions() const {
    return QVariantList{QVariantMap{{QStringLiteral("name"), QStringLiteral("New Private Window")}}};
  }

  Q_INVOKABLE void setQuery(const QString& query) {
    if (query_ == query) {
      return;
    }
    query_ = query;
    emit results_.resultsChanging(false);
    setSelectedIndex(resultCount() > 0 ? 0 : -1);
    emit queryChanged();
  }
  Q_INVOKABLE void setSelectedIndex(int index) {
    if (selected_index_ == index) {
      return;
    }
    selected_index_ = index;
    emit selectedIndexChanged();
  }
  Q_INVOKABLE void moveSelection(int delta) {
    setSelectedIndex((resultCount() != 0) ? (selected_index_ + delta + resultCount()) % resultCount() : -1);
  }
  Q_INVOKABLE bool launchSelected() { return launch(selected_index_); }
  Q_INVOKABLE bool launch(int index) {
    last_launched_index_ = index;
    emit launchRecorded();
    return index >= 0 && index < resultCount();
  }
  Q_INVOKABLE void reload() {}
  Q_INVOKABLE void setActiveCategory(const QString& category) {
    if (active_category_ == category) {
      return;
    }
    active_category_ = category;
    emit activeCategoryChanged();
  }
  Q_INVOKABLE [[nodiscard]] QVariant entryInfoForDesktopFile(const QString& desktopFile) const {
    return QVariantMap{
        {QStringLiteral("name"), QStringLiteral("Firefox")},
        {QStringLiteral("iconName"), QStringLiteral("firefox")},
        {QStringLiteral("desktopFile"), desktopFile},
    };
  }
  Q_INVOKABLE bool launchDesktopFile(const QString& /*desktopFile*/) { return true; }
  Q_INVOKABLE [[nodiscard]] QStringList availableCategories() const {
    return QStringList{QStringLiteral("Internet"), QStringLiteral("Development")};
  }
  Q_INVOKABLE [[nodiscard]] int countForCategory(const QString& /*category*/) const { return 5; }
  Q_INVOKABLE void launchAction(int index, int /*actionIndex*/) { launch(index); }
  Q_INVOKABLE [[nodiscard]] QVariantList defaultAppEntriesForMimeTypes(const QStringList& /*mime_types*/) const {
    return defaultAppEntries();
  }
  Q_INVOKABLE [[nodiscard]] QVariantList defaultAppEntriesForMimeTypesAndCategories(
      const QStringList& /*mime_types*/, const QStringList& /*categories*/) const {
    return defaultAppEntries();
  }
  Q_INVOKABLE [[nodiscard]] QVariantList defaultAppEntriesForCategory(const QString& /*category*/) const {
    return defaultAppEntries();
  }

 Q_SIGNALS:
  void queryChanged();
  void selectedIndexChanged();
  void resultCountChanged();
  void activeCategoryChanged();
  void launched();
  void launchRecorded();

 private:
  [[nodiscard]] static QVariantList defaultAppEntries() {
    return {
        QVariantMap{
            {QStringLiteral("name"), QStringLiteral("First Candidate")},
            {QStringLiteral("icon"), QStringLiteral("first-candidate-icon")},
            {QStringLiteral("desktopFile"), QStringLiteral("first.desktop")},
            {QStringLiteral("mimeTypes"), QStringList{QStringLiteral("text/plain")}},
        },
        QVariantMap{
            {QStringLiteral("name"), QStringLiteral("Selected Candidate")},
            {QStringLiteral("icon"), QStringLiteral("selected-candidate-icon")},
            {QStringLiteral("desktopFile"), QStringLiteral("selected.desktop")},
            {QStringLiteral("mimeTypes"), QStringList{QStringLiteral("text/plain")}},
        },
    };
  }

  QString query_;
  int selected_index_{-1};
  QString active_category_;
  FakeLauncherResults results_;
  int last_launched_index_ = -1;
};

class FakeRecentAppsTracker : public QObject {
  Q_OBJECT
 public:
  Q_INVOKABLE [[nodiscard]] QVariantList recentEntries(int /*count*/) const {
    if (empty_) {
      return {};
    }
    return QVariantList{QVariantMap{{QStringLiteral("desktopFile"), QStringLiteral("firefox.desktop")}}};
  }
  Q_INVOKABLE [[nodiscard]] QDateTime lastUsedFor(const QString& /*desktopFile*/) const {
    return QDateTime::currentDateTime();
  }
  Q_INVOKABLE void setEmpty(bool empty) {
    if (empty_ == empty) {
      return;
    }
    empty_ = empty;
    emit recentChanged();
  }

 Q_SIGNALS:
  void recentChanged();

 private:
  bool empty_{false};
};

class FakeLauncherSurface : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool clipboardMode MEMBER clipboard_mode_ NOTIFY clipboardModeChanged)
  Q_PROPERTY(bool visible READ visible NOTIFY visibleChanged)

 public:
  [[nodiscard]] bool visible() const { return false; }
  Q_INVOKABLE void toggle(const QString& monitor_name = {}) { Q_EMIT toggled(monitor_name); }
  Q_INVOKABLE void show(const QString& monitor_name = {}) { Q_EMIT shown(monitor_name); }
  Q_INVOKABLE void hide() {}
  Q_INVOKABLE void notifyHideReady() {}

 Q_SIGNALS:
  void shown(const QString& monitor_name);
  void toggled(const QString& monitor_name);
  void visibleChanged();
  void clipboardModeChanged();

 private:
  bool clipboard_mode_ = false;
};

class FakeClipboardHistory : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool available MEMBER available_ NOTIFY changed)
  Q_PROPERTY(int count READ count NOTIFY changed)
  Q_PROPERTY(QVariantList results READ results NOTIFY changed)
  Q_PROPERTY(QString query MEMBER query_ NOTIFY changed)
  Q_PROPERTY(QString recalled MEMBER recalled_ NOTIFY changed)

 public:
  [[nodiscard]] int count() const { return static_cast<int>(entries_.size()); }

  [[nodiscard]] QVariantList results() const {
    QVariantList filtered;
    for (const auto& entry : entries_) {
      if (entry.toMap().value(QStringLiteral("title")).toString().contains(query_, Qt::CaseInsensitive)) {
        filtered.append(entry);
      }
    }
    return filtered;
  }

  Q_INVOKABLE void seed(const QVariantList& entries) {
    entries_ = entries;
    recalled_.clear();
    Q_EMIT changed();
  }

  Q_INVOKABLE bool recall(const QString& entry_id) {
    recalled_ = entry_id;
    Q_EMIT changed();
    return true;
  }

 Q_SIGNALS:
  void changed();

 private:
  bool available_ = true;
  QVariantList entries_;
  QString query_;
  QString recalled_;
};

// Test-only seam for QML harness tests: MprisService's D-Bus-facing slots stay private in
// production. This wrapper drives the injected FakeMprisDBus directly so tst_*.qml files can put
// MprisService into arbitrary discovered/playing/paused states without loosening its API.
class MprisTestSeed : public QObject {
  Q_OBJECT
 public:
  explicit MprisTestSeed(FakeMprisDBus& dbus) : dbus_(dbus) {}

  Q_INVOKABLE void seedPlayer(const QString& service, const QVariantMap& properties) {
    dbus_.seedPlayer(service, properties);
    dbus_.emitNameOwnerChanged(service, QString(), QStringLiteral("owner"));
  }

  Q_INVOKABLE void setPlaybackStatus(const QString& service, const QString& status) {
    dbus_.emitPlayerPropertiesChanged(service, {{QStringLiteral("PlaybackStatus"), status}});
  }

  Q_INVOKABLE void setCanGoNext(const QString& service, bool can_go_next) {
    dbus_.emitPlayerPropertiesChanged(service, {{QStringLiteral("CanGoNext"), can_go_next}});
  }

  // Drives the same disappearance path a real player exiting takes, so tst_*.qml files can
  // reset MprisService to an empty registry between tests (QtQuickTest runs test functions in
  // alphabetical, not declaration, order, and MprisService is one process-wide singleton).
  Q_INVOKABLE void removePlayer(const QString& service) {
    dbus_.emitNameOwnerChanged(service, QStringLiteral("owner"), QString());
    dbus_.removePlayer(service);
  }

 private:
  FakeMprisDBus& dbus_;
};

// NOLINTEND(readability-convert-member-functions-to-static, modernize-return-braced-init-list)

inline bool writeFile(const QString& path, const QByteArray& content) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
    return false;
  }
  file.write(content);
  return true;
}

inline void installProfileIcons(const QTemporaryDir& modules) {
  const QString theme = QStringLiteral("ProfileTest");
  const QDir root(modules.filePath(theme));
  const QByteArray index = "[Icon Theme]\nName=ProfileTest\nInherits=" + QIcon::themeName().toUtf8() +
                           "\nDirectories=status\n[status]\nSize=24\nType=Scalable\nContext=Status\n";
  if (!modules.isValid() || !root.mkpath("status") || !writeFile(root.filePath("index.theme"), index)) {
    qFatal("Failed to create power profile icon theme");
  }
  for (const auto* profile : {"power-saver", "balanced", "performance"}) {
    const QString path = root.filePath(QStringLiteral("status/power-profile-%1-symbolic.svg").arg(profile));
    if (!writeFile(path,
                   "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24'>"
                   "<rect width='20' height='20'/></svg>")) {
      qFatal("Failed to create %s", qPrintable(path));
    }
  }
  QIcon::setThemeSearchPaths(QStringList{modules.path()} + QIcon::themeSearchPaths());
  QIcon::setThemeName(theme);
}

inline QByteArray shellQmldir(const QString& source_root) {
  const QStringList entries = holonightQmlModuleEntries(source_root);
  return QStringLiteral("module HolonightShell\n%1\n").arg(entries.join(QLatin1Char('\n'))).toUtf8();
}

inline QStringList discoveredQmlFiles(const QString& source_root) {
  QStringList files;
  QDirIterator qml_it(source_root + QStringLiteral("/apps/shell/qml"), {QStringLiteral("*.qml")}, QDir::Files,
                      QDirIterator::Subdirectories);
  while (qml_it.hasNext()) {
    files.append(QDir(source_root).relativeFilePath(qml_it.next()));
  }
  files.sort();
  return files;
}

inline QStringList qmlFilesFromModuleEntries(const QStringList& entries) {
  QStringList files;
  for (const QString& entry : entries) {
    const qsizetype file_url_start = entry.indexOf(QStringLiteral("file://"));
    if (file_url_start < 0) {
      continue;
    }
    files.append(QDir(QStringLiteral(TEST_SOURCE_DIR)).relativeFilePath(QUrl(entry.mid(file_url_start)).toLocalFile()));
  }
  files.sort();
  return files;
}

struct XdgTempIsolation {
  QTemporaryDir dir;
  XdgTempIsolation() {
    const QString manifest = qEnvironmentVariable("HOLONIGHT_TEST_SIDEBAR_MANIFEST");
    if (!manifest.isEmpty() && (!QDir(dir.path()).mkpath("holonight") ||
                                !QFile::copy(manifest, dir.filePath("holonight/sidebar-extensions.json")))) {
      qFatal("Cannot install the sidebar extension test manifest");
    }
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
  }
  ~XdgTempIsolation() { qunsetenv("XDG_CONFIG_HOME"); }

  XdgTempIsolation(const XdgTempIsolation&) = delete;
  XdgTempIsolation& operator=(const XdgTempIsolation&) = delete;
  XdgTempIsolation(XdgTempIsolation&&) = delete;
  XdgTempIsolation& operator=(XdgTempIsolation&&) = delete;
};

class FakeTopbarTestSeed : public QObject {
  Q_OBJECT

 public:
  FakeTopbarTestSeed(FakeWeatherService& weather, AudioService& audio, BatteryService& battery,
                     FakeKeyboardLayoutService& keyboard_layout, FakeNetworkService& network, TrayModel& tray)
      : weather_(weather),
        audio_(audio),
        battery_(battery),
        keyboard_layout_(keyboard_layout),
        network_(network),
        tray_(tray) {}

  Q_INVOKABLE void reset() {
    weather_.setHasData(true);
    audio_.setAvailable(true);
    setBatteryPresent(true);
    keyboard_layout_.setLayoutCode(QStringLiteral("EN"));
    network_.setAvailable(true);
  }

  Q_INVOKABLE void setWeatherHasData(bool value) { weather_.setHasData(value); }
  Q_INVOKABLE void setWeatherTemperature(double value) { weather_.setCurrentTemperature(value); }
  Q_INVOKABLE void setAudioState(int volume, bool muted) {
    audio_.applyVolume(volume);
    audio_.applyMuted(muted);
  }
  Q_INVOKABLE void setAudioAvailable(bool value) { audio_.setAvailable(value); }
  Q_INVOKABLE void setBatteryPresent(bool value) {
    BatteryStateUpdate update;
    update.present = value;
    battery_.applyStateUpdate(update);
  }
  Q_INVOKABLE void setKeyboardLayoutCode(const QString& value) { keyboard_layout_.setLayoutCode(value); }
  Q_INVOKABLE void setNetworkAvailable(bool value) { network_.setAvailable(value); }

  Q_INVOKABLE void setTrayItem(const QString& key, const QString& status, bool unread = false) {
    TrayItem item;
    item.title = key;
    item.status = status;
    item.has_unread = unread;
    if (tray_.itemForKey(key) != nullptr) {
      tray_.updateItem(key, item);
    } else {
      tray_.addItem(item, key);
    }
  }

  Q_INVOKABLE void clearTray() {
    while (tray_.rowCount() > 0) {
      tray_.removeItem(tray_.data(tray_.index(0), TrayModel::ItemKeyRole).toString());
    }
  }

 private:
  FakeWeatherService& weather_;
  AudioService& audio_;
  BatteryService& battery_;
  FakeKeyboardLayoutService& keyboard_layout_;
  FakeNetworkService& network_;
  TrayModel& tray_;
};

class TestBluetoothBackend : public HoloNight::System::BluetoothBackend {
  Q_OBJECT
 public:
  void start() override {}
  void stop() override {}
  void execute(const QString& requestId, HoloNight::System::BluetoothOperation operation, const QString& target,
               const QVariant& /*value*/) override {
    last_ = {.requestId = requestId, .targetId = target, .operation = operation, .errorName = {}, .errorMessage = {}};
  }
  void respond(const QString& requestId, bool /*accept*/, const QString& /*input*/) override {
    emit agentCanceled(requestId);
  }
  void requestDefaultAgent() override {}
  Q_INVOKABLE void seed() {
    using namespace HoloNight::System;
    emit snapshotChanged(
        {
            {.id = "adapter", .address = "AA", .alias = "Computer", .powered = true},
            {.id = "other", .address = "BB", .alias = "Other"},
        },
        {
            {
                .id = "headphones",
                .adapterId = "adapter",
                .alias = "Headphones",
                .paired = true,
                .connected = true,
                .battery = 72,
            },
            {.id = "keyboard", .adapterId = "adapter", .alias = "Keyboard", .paired = true},
            {.id = "phone", .adapterId = "adapter", .alias = "Phone", .rssi = -50},
        },
        true);
  }
  Q_INVOKABLE void preview() {
    using namespace HoloNight::System;
    emit snapshotChanged(
        {{.id = "adapter", .address = "AA", .alias = "Computer", .powered = true}},
        {
            {
                .id = "headphones",
                .adapterId = "adapter",
                .alias = "Sony WH-1000XM5",
                .icon = "audio-headphones",
                .paired = true,
                .connected = true,
                .battery = 72,
            },
            {
                .id = "keyboard",
                .adapterId = "adapter",
                .alias = "Keychron K8 Pro",
                .icon = "input-keyboard",
                .paired = true,
                .connected = true,
                .battery = 81,
            },
            {.id = "mouse", .adapterId = "adapter", .alias = "MX Master 3S", .icon = "input-mouse", .paired = true},
            {.id = "gamepad", .adapterId = "adapter", .alias = "8BitDo Pro 2", .icon = "input-gaming", .paired = true},
            {.id = "buds", .adapterId = "adapter", .alias = "Pixel Buds", .icon = "audio-headphones", .rssi = -61},
            {.id = "phone", .adapterId = "adapter", .alias = "Andrii’s Phone", .icon = "phone", .rssi = -67},
        },
        true);
  }
  Q_INVOKABLE void discovery(int count, int rssi = -50) {
    using namespace HoloNight::System;
    QList<BluetoothDevice> devices{
        {
            .id = "headphones",
            .adapterId = "adapter",
            .alias = "Headphones",
            .paired = true,
            .connected = true,
            .battery = 72,
        },
        {.id = "keyboard", .adapterId = "adapter", .alias = "Keyboard", .paired = true},
    };
    for (int index = 0; index < count; ++index) {
      devices.append({
          .id = QString::number(index),
          .adapterId = "adapter",
          .alias = QStringLiteral("Device %1").arg(100 - index),
          .rssi = rssi - index,
      });
    }
    emit snapshotChanged({{.id = "adapter", .address = "AA", .alias = "Computer", .powered = true}}, devices, true);
  }
  Q_INVOKABLE void manyDevices() { discovery(9); }
  Q_INVOKABLE void clear() { emit snapshotChanged({}, {}, false); }
  Q_INVOKABLE void complete() {
    QTimer::singleShot(0, this, [this] { emit operationFinished(last_); });
  }
  Q_INVOKABLE void fail() {
    last_.errorName = QStringLiteral("org.bluez.Error.Failed");
    last_.errorMessage = QStringLiteral("Test Bluetooth error");
    emit operationFinished(last_);
  }
  Q_INVOKABLE void pairing() {
    emit agentRequested({
        .requestId = "interaction",
        .deviceId = "phone",
        .interaction = HoloNight::System::BluetoothInteraction::Confirmation,
        .code = "000042",
        .serviceUuid = {},
        .entered = 0,
    });
  }

 private:
  HoloNight::System::BluetoothResult last_;
};

class NullStorageBackend : public HoloNight::System::StorageBackend {
 public:
  void start() override {}
  void stop() override {}
  void execute(const QString& requestId, HoloNight::System::StorageOperation operation,
               const QString& targetId) override {
    last_request_ = {.requestId = requestId, .targetId = targetId, .operation = operation};
  }
  void finishMount() {
    auto result = last_request_;
    result.mountPath = QStringLiteral("/run/media/volume");
    emit operationFinished(result);
  }
  void failLastOperation() {
    auto result = last_request_;
    result.errorName = QStringLiteral("org.holonight.Storage.Busy");
    emit operationFinished(result);
  }

 private:
  HoloNight::System::StorageResult last_request_;
};
class PopupTestSeed : public QObject {
  Q_OBJECT
 public:
  PopupTestSeed(NullStorageBackend& storage, AudioService& audio, BatteryService& battery)
      : storage_(storage), audio_(audio), battery_(battery) {}
  Q_INVOKABLE void disconnectStorage() { emit storage_.snapshotChanged({}, {}, false); }
  Q_INVOKABLE void finishStorageMount() { storage_.finishMount(); }
  Q_INVOKABLE void failStorage() { storage_.failLastOperation(); }
  Q_INVOKABLE void setStorageVolumeCount(int count, bool mounted = false, bool separate = false, int groupSize = 1,
                                         const QString& name = "USB SSD", bool locked = false, int mountedIndex = -1) {
    HoloNight::System::StorageDrive drive;
    drive.id = "popup-drive";
    drive.model = name;
    drive.canPowerOff = true;
    drive.canEject = true;
    drive.connectionBus = "usb";
    drive.removable = true;
    drive.mediaPresent = true;
    QList<HoloNight::System::StorageDrive> drives;
    QList<HoloNight::System::StorageVolume> volumes;
    for (int i = 0; i < count; ++i) {
      HoloNight::System::StorageVolume volume;
      volume.id = QStringLiteral("popup-volume-%1").arg(i);
      if (separate) {
        drive.id = QStringLiteral("popup-drive-%1").arg(i / groupSize);
      }
      if ((separate && i % groupSize == 0) || i == 0) {
        drives.append(drive);
      }
      const bool is_mounted = mounted || i == mountedIndex;
      if (is_mounted) {
        volume.mountPoints = {QStringLiteral("/run/media/volume")};
      }
      volume.driveId = drive.id;
      volume.label = QStringLiteral("Volume %1").arg(i);
      volume.usage = "filesystem";
      volume.canMount = !is_mounted;
      volume.canUnmount = is_mounted;
      volume.locked = locked;
      volumes.append(volume);
    }
    emit storage_.snapshotChanged(drives, volumes, true);
  }
  Q_INVOKABLE void setRecordingRoutes(int count) {
    audio_.recordingStreams()->clear();
    audio_.inputs()->clear();
    for (int i = 0; i < count; ++i) {
      AudioDevice device;
      device.id = i + 1;
      device.type = AudioDeviceType::Source;
      device.display_name = i == 0 ? "Headset mic" : "Front microphone";
      device.is_default = i == 0;
      audio_.onDeviceAdded(device);
      AudioStream stream;
      stream.id = i + 1;
      stream.type = AudioStreamType::SourceOutput;
      stream.device = device.id;
      stream.application = "Teams";
      audio_.onStreamAdded(stream);
    }
  }
  Q_INVOKABLE void clearPlaybackStreams() { audio_.playbackStreams()->clear(); }
  Q_INVOKABLE void addPlaybackStream(int streamId, const QString& application, int volume = 50) {
    AudioStream stream;
    stream.id = static_cast<uint32_t>(streamId);
    stream.application = application;
    stream.name = QStringLiteral("Media title");
    stream.volume = static_cast<uint8_t>(volume);
    audio_.onStreamAdded(stream);
  }
  Q_INVOKABLE void removePlaybackStream(int streamId) {
    audio_.onStreamRemovedByType(AudioStreamType::SinkInput, static_cast<uint32_t>(streamId));
  }

  Q_INVOKABLE void setAudioDeviceCount(int count, bool input = false) {
    auto* model = input ? audio_.inputs() : audio_.outputs();
    model->clear();
    for (int i = 0; i < count; ++i) {
      AudioDevice device;
      device.id = static_cast<uint32_t>(i + 1);
      device.name = QStringLiteral("Output %1").arg(i);
      device.description = device.name;
      device.volume = 55;
      device.channel_count = 2;
      device.is_default = i == 0;
      model->applyAdd(device);
    }
  }
  Q_INVOKABLE void setBatteryPower(bool present, bool charging) {
    BatteryStateUpdate update;
    update.present = present;
    update.charging = charging;
    update.discharging = present && !charging;
    battery_.applyStateUpdate(update);
  }

  Q_INVOKABLE void setBatteryMetrics(bool visible) {
    BatteryStateUpdate update;
    update.health = visible ? 82 : 0;
    update.charge_cycles = visible ? 123 : 0;
    battery_.applyStateUpdate(update);
  }

 private:
  NullStorageBackend& storage_;
  AudioService& audio_;
  BatteryService& battery_;
};

class FakeWindowSurface : public QObject {
  Q_OBJECT
  Q_PROPERTY(QPointF menuPosition READ menuPosition NOTIFY changed)
  Q_PROPERTY(QRectF anchor READ anchor NOTIFY changed)
  Q_PROPERTY(bool besideAnchor READ besideAnchor NOTIFY changed)
  Q_PROPERTY(int mode READ mode NOTIFY changed)
  Q_PROPERTY(bool visible READ visible NOTIFY changed)
  Q_PROPERTY(QString target READ target NOTIFY changed)
  Q_PROPERTY(QString screenName READ screenName NOTIFY changed)
  Q_PROPERTY(QStringList choices READ choices NOTIFY changed)
 public:
  [[nodiscard]] QPointF menuPosition() const { return menu_position_; }
  [[nodiscard]] QRectF anchor() const { return anchor_; }
  [[nodiscard]] bool besideAnchor() const { return beside_anchor_; }
  [[nodiscard]] int mode() const { return mode_; }
  [[nodiscard]] bool visible() const { return visible_; }
  [[nodiscard]] QString target() const { return target_; }
  [[nodiscard]] QString screenName() const { return screen_; }
  [[nodiscard]] QStringList choices() const { return choices_; }
  Q_INVOKABLE void toggle(const QString& screen = {}, const QRectF& anchor = {}) {
    if (visible_) {
      hide();
      return;
    }
    mode_ = 0;
    target_.clear();
    choices_.clear();
    anchor_ = anchor.isValid() ? anchor : QRectF(8, 64, 0, 0);
    beside_anchor_ = false;
    open(screen);
  }
  Q_INVOKABLE void menu(const QString& identifier, const QString& screen, const QRectF& anchor = {},
                        bool beside = false) {
    hide();
    mode_ = 1;
    target_ = identifier;
    anchor_ = anchor.isValid() ? anchor : QRectF(8, 64, 0, 0);
    beside_anchor_ = beside;
    open(screen);
  }
  Q_INVOKABLE void chooser(const QStringList& ids, const QString& screen, const QRectF& anchor = {},
                           const QString& /*group_key*/ = {}) {
    hide();
    mode_ = 2;
    choices_ = ids;
    anchor_ = anchor.isValid() ? anchor : QRectF(8, 64, 0, 0);
    beside_anchor_ = false;
    open(screen);
  }
  Q_INVOKABLE void desktopMenu(const QString& screen, qreal position_x = -1, qreal position_y = -1) {
    hide();
    mode_ = 3;
    menu_position_ = QPointF(position_x, position_y);
    open(screen);
  }
  Q_INVOKABLE void hide() {
    visible_ = false;
    emit changed();
    emit dismissed();
  }
 Q_SIGNALS:
  void changed();
  void opened();
  void dismissed();

 private:
  void open(const QString& screen) {
    screen_ = screen;
    visible_ = true;
    emit opened();
    emit changed();
  }
  QRectF anchor_;
  bool beside_anchor_{false};
  QPointF menu_position_{-1, -1};
  int mode_{0};
  bool visible_{false};
  QString target_, screen_;
  QStringList choices_;
};

class TestWindowCommandBackend : public CompositorBackend,
                                 public WorkspaceWindowMover,
                                 public WorkspaceLayoutProvider,
                                 public WorkspaceWindowPlacer {
  Q_OBJECT
  Q_INTERFACES(WorkspaceWindowMover WorkspaceLayoutProvider WorkspaceWindowPlacer)
 public:
  PlacementCapabilities capabilities;
  PlacementCapabilities placementCapabilities() const override { return capabilities; }
  quint32 requestPlacement(const QString& id, const QString& source, const QString& destination, quint32 output,
                           quint32 topology, QPoint position) override {
    request = {id,
               source,
               destination,
               QString::number(output),
               QString::number(topology),
               QString::number(position.x()),
               QString::number(position.y())};
    return ++serial;
  }
  WorkspaceLayout layout;
  WorkspaceLayout workspaceLayout() const override { return layout; }
  void setLayoutSubscribed(bool) override {}
  bool workspaceMovesAvailable() const override { return true; }
  quint32 requestWorkspaceMove(const QString& id, const QString& source, const QString& destination) override {
    request = {id, source, destination};
    return ++serial;
  }
  quint32 serial{0};
  QStringList request;
  void start() override {}
  void activateWorkspace([[maybe_unused]] const QString& workspace_id) override {}
  WindowCommandResult requestWindowCommand(const QString& window_id, WindowCommand command) override {
    if (command != WindowCommand::Activate) {
      request = {window_id, QString::number(static_cast<int>(command))};
      return WindowCommandResult::Accepted;
    }
    activated_id = window_id;
    return WindowCommandResult::Accepted;
  }

  QString activated_id;
};

class CompositorTestSeed : public QObject {
  Q_OBJECT
 public:
  explicit CompositorTestSeed(CompositorService& service) : service_(service) {}
  Q_INVOKABLE [[nodiscard]] QString activatedWindow() const {
    return dynamic_cast<TestWindowCommandBackend&>(*service_.backend()).activated_id;
  }
  Q_INVOKABLE QStringList moveRequest() const {
    return dynamic_cast<TestWindowCommandBackend&>(*service_.backend()).request;
  }
  Q_INVOKABLE void rejectMove(quint32 serial) {
    emit dynamic_cast<TestWindowCommandBackend&>(*service_.backend()).moveEvents.rejected(serial);
  }
  Q_INVOKABLE void moveFixture(bool confirmed = false, int count = 2) {
    auto snapshot = service_.snapshot();
    snapshot.workspaces.resize(1);
    for (int i = 2; i <= count; ++i) {
      snapshot.workspaces.append({.id = QString::number(i),
                                  .display_name = QString::number(i),
                                  .stable_order = i,
                                  .occupied = confirmed && i == 2});
    }
    if (confirmed) {
      snapshot.windows.first().workspace_id = "2";
    }
    service_.publishSnapshotForTest(std::move(snapshot));
  }
  Q_INVOKABLE void finishPlacement(quint32 serial, bool accepted) {
    emit dynamic_cast<TestWindowCommandBackend&>(*service_.backend()).placementEvents.finished(serial, accepted);
  }
  Q_INVOKABLE void enablePlacement(quint32 topology) {
    auto& backend = dynamic_cast<TestWindowCommandBackend&>(*service_.backend());
    backend.capabilities = {topology,
                            {{11, backend.layout.outputs.first()}, {22, backend.layout.outputs.last()}},
                            {{"first", PlacementPolicy::Floating}, {"second", PlacementPolicy::Floating}}};
    emit backend.layoutEvents.changed();
  }
  Q_INVOKABLE void spatialFixture(bool raised, bool vertical = false) {
    auto& backend = dynamic_cast<TestWindowCommandBackend&>(*service_.backend());
    backend.layout.outputs = {{-500, -100, 400, 300}, vertical ? QRectF(-500, 300, 400, 600) : QRectF(0, 0, 500, 400)};
    backend.layout.windows = {{"first", "1", {-600, -100, 1000, 400}},
                              {"second", "1", {-400, 0, 300, 200}},
                              {"missing", "1", {0, 0, 10, 10}},
                              {"first", "2", {0, 0, 20, 20}}};
    if (raised) {
      backend.layout.windows.swapItemsAt(0, 1);
    }
    emit backend.layoutEvents.changed();
  }
  Q_INVOKABLE void seedWorkspaceOverview(bool membership, bool first = true, bool reversed = false) {
    dynamic_cast<TestWindowCommandBackend&>(*service_.backend()).capabilities = {};
    dynamic_cast<TestWindowCommandBackend&>(*service_.backend()).layout = {};
    dynamic_cast<TestWindowCommandBackend&>(*service_.backend()).activated_id.clear();
    dynamic_cast<TestWindowCommandBackend&>(*service_.backend()).request.clear();
    CompositorSnapshot snapshot{
        .connected = true,
        .capabilities = {.window_listing = true,
                         .workspace_listing = true,
                         .workspace_activation = true,
                         .window_workspace_membership = membership},
        .workspaces = {{.id = "1",
                        .display_name = "1",
                        .active = true,
                        .focused = true,
                        .occupied = membership ? std::optional(true) : std::nullopt}},
    };
    const auto* screen = QGuiApplication::primaryScreen();
    const QRectF bounds = screen != nullptr ? QRectF(screen->geometry()) : QRectF{};
    if (screen != nullptr) {
      snapshot.workspaces.first().outputs = {screen->name()};
    }
    const auto append = [&snapshot, membership, bounds](const QString& window_id) {
      std::optional<QRectF> rect;
      if (membership && window_id == QStringLiteral("first") && bounds.isValid()) {
        rect.emplace(bounds.x(), bounds.y(), bounds.width() / 2, bounds.height());
      }
      snapshot.windows.append({.id = window_id,
                               .title = "Duplicate title",
                               .operations = {WindowCommand::Activate, WindowCommand::Minimize, WindowCommand::Restore,
                                              WindowCommand::Close},
                               .workspace_id = membership ? std::optional(QStringLiteral("1")) : std::nullopt,
                               .layout_rect = rect});
    };
    if (first && !reversed) {
      append(QStringLiteral("first"));
    }
    append(QStringLiteral("second"));
    if (first && reversed) {
      append(QStringLiteral("first"));
    }
    service_.publishSnapshotForTest(std::move(snapshot));
  }
  Q_INVOKABLE void updateWindowTitle(const QString& identifier, const QString& title) {
    auto snapshot = service_.snapshot();
    snapshot.active_windows[QStringLiteral("DP-1")].title = title;
    for (auto& window : snapshot.windows) {
      if (window.id == identifier) {
        window.title = title;
      }
    }
    service_.publishSnapshotForTest(snapshot);
  }
  Q_INVOKABLE void setToplevels(bool first, bool second, bool second_active = true, bool active_window = false) {
    CompositorSnapshot snapshot{.connected = true, .capabilities = {.window_listing = true}};
    snapshot.capabilities.active_window = active_window;
    if (first) {
      snapshot.windows.append({
          .id = "first",
          .title = "First document",
          .app_id = "org.sample",
          .activated = !second_active,
          .operations = {WindowCommand::Activate, WindowCommand::Minimize, WindowCommand::Close},
      });
    }
    if (second) {
      snapshot.windows.append({
          .id = "second",
          .title = "Second document",
          .app_id = "org.sample",
          .activated = second_active,
          .operations = {WindowCommand::Activate, WindowCommand::Minimize, WindowCommand::Close},
      });
    }
    service_.publishSnapshotForTest(snapshot);
  }
  Q_INVOKABLE void setActionWindow(bool minimized, bool maximized, bool fullscreen, const QString& title) {
    CompositorSnapshot snapshot{.connected = true, .capabilities = {.window_listing = true}};
    snapshot.windows.append({
        .id = "first",
        .title = title,
        .app_id = "org.sample",
        .minimized = minimized,
        .maximized = maximized,
        .fullscreen = fullscreen,
        .operations =
            {
                WindowCommand::Activate,
                WindowCommand::Minimize,
                WindowCommand::Restore,
                WindowCommand::Maximize,
                WindowCommand::Unmaximize,
                WindowCommand::Fullscreen,
                WindowCommand::Unfullscreen,
                WindowCommand::Close,
            },
    });
    service_.publishSnapshotForTest(snapshot);
  }
  Q_INVOKABLE void setWindowCount(int count) {
    CompositorSnapshot snapshot{.connected = true, .capabilities = {.window_listing = true}};
    for (int i = 0; i < count; ++i) {
      snapshot.windows.append({
          .id = QStringLiteral("window-%1").arg(i),
          .title = QStringLiteral("Document %1").arg(i),
          .app_id = "org.sample",
          .operations = {WindowCommand::Activate, WindowCommand::Close},
      });
    }
    service_.publishSnapshotForTest(snapshot);
  }
  Q_INVOKABLE void setWindow(bool available, const QString& output, const QString& title, const QString& app) {
    CompositorSnapshot snapshot{.connected = true, .capabilities = {.active_window = available}};
    if (!output.isEmpty()) {
      snapshot.active_windows.insert(output, {.app_id = app, .title = title});
    }
    service_.publishSnapshotForTest(snapshot);
  }

  Q_INVOKABLE void setNamedWorkspaces(int count, int activeRow = 0, int focusedRow = -1, bool connected = true,
                                      bool listing = true) {
    CompositorSnapshot snapshot{
        .connected = connected,
        .capabilities = {.workspace_listing = listing, .workspace_activation = true, .urgency = true},
    };
    for (int row = 0; row < count; ++row) {
      snapshot.workspaces.append({
          .id = QStringLiteral("opaque-%1").arg(row),
          .display_name = QStringLiteral("Desktop %1").arg(row + 1),
          .stable_order = row,
          .active = row == activeRow,
          .focused = row == focusedRow,
          .urgent = row == 1,
      });
    }
    service_.publishSnapshotForTest(snapshot);
  }

  Q_INVOKABLE void reset() {
    service_.publishSnapshotForTest({
        .connected = true,
        .focused_output = "DP-1",
        .capabilities =
            {
                .workspace_listing = true,
                .workspace_activation = true,
                .active_window = true,
                .focused_output = true,
                .urgency = true,
                .occupancy = true,
            },
        .workspaces =
            {
                {
                    .id = "1",
                    .display_name = "1",
                    .outputs = {"DP-1"},
                    .active = true,
                    .focused = true,
                    .occupied = true,
                },
            },
    });
  }

 private:
  CompositorService& service_;
};

class FakeNumberedProvider : public QObject, public NumberedWorkspaceProvider {
  Q_OBJECT
 public:
  Q_PROPERTY(bool eligible MEMBER eligible)
  bool eligible{true};
  [[nodiscard]] NumberedWorkspaceState numberedWorkspaces() const override {
    return {.eligible = eligible, .assignments = {{"1", 1}}};
  }
  void activateNumberedSlot(int slot) override { emit slotActivated(slot); }
 Q_SIGNALS:
  void slotActivated(int slot);
};

class FakePowerProfilesService : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool available MEMBER available_ NOTIFY changed)
  Q_PROPERTY(QString activeProfile MEMBER active_profile_ NOTIFY changed)
  Q_PROPERTY(bool hasPerformance MEMBER has_performance_ NOTIFY changed)
  Q_PROPERTY(bool hasBalanced MEMBER has_balanced_ NOTIFY changed)
  Q_PROPERTY(bool hasPowerSaver MEMBER has_power_saver_ NOTIFY changed)

 public:
  Q_INVOKABLE void setProfile(const QString& profile) { Q_EMIT requested(profile); }

 Q_SIGNALS:
  void changed();
  void requested(const QString& profile);

 private:
  bool available_{false};
  QString active_profile_{QStringLiteral("balanced")};
  bool has_performance_{true};
  bool has_balanced_{true};
  bool has_power_saver_{true};
};

class FakeQmlServices {
 public:
  FakeQmlServices()
      : battery_(std::make_unique<NullDbusPropertyClient>()),
        audio_(AudioService::SkipInit),
        topbar_test_seed_(weather_, audio_, battery_, keyboard_layout_, network_, tray_model_) {
    storage_.setApplicationLaunchService(&storage_launcher_);
    compositor_.publishSnapshotForTest({
        .connected = true,
        .focused_output = QStringLiteral("DP-1"),
        .capabilities =
            {
                .workspace_listing = true,
                .workspace_activation = true,
                .active_window = true,
                .focused_output = true,
                .urgency = true,
                .occupancy = true,
            },
        .workspaces =
            {
                {
                    .id = QStringLiteral("1"),
                    .display_name = QStringLiteral("1"),
                    .outputs = {QStringLiteral("DP-1")},
                    .active = true,
                    .focused = true,
                    .occupied = true,
                },
            },
    });

    BatteryStateUpdate battery_update;
    battery_update.percent = 74;
    battery_update.present = true;
    battery_.applyStateUpdate(battery_update);

    audio_.applyVolume(55);
    audio_.setAvailable(true);
  }

  void seedStorage(const QString& media = {}, std::optional<int> rotationRate = {}) {
    HoloNight::System::StorageDrive drive;
    drive.id = "test-drive";
    drive.model = "USB SSD";
    drive.connectionBus = "usb";
    drive.media = media;
    drive.rotationRate = rotationRate;
    drive.removable = true;
    drive.mediaPresent = true;
    drive.canPowerOff = true;
    HoloNight::System::StorageVolume volume;
    volume.id = "test-volume";
    volume.driveId = drive.id;
    volume.label = "Documents";
    volume.usage = "filesystem";
    volume.canMount = true;
    emit storage_backend_.snapshotChanged({drive}, {volume}, true);
  }

  StorageService& storage() { return storage_; }
  void failStorageOperation() { storage_backend_.failLastOperation(); }

  [[nodiscard]] bool registerSingletons() {  // NOLINT(readability-function-cognitive-complexity)
    QObject::connect(&window_surface_, &FakeWindowSurface::opened, &windows_, &WindowPresentation::beginOverview);
    QObject::connect(&window_surface_, &FakeWindowSurface::dismissed, &windows_, &WindowPresentation::endOverview);
    return qmlRegisterSingletonInstance("HolonightShell", 1, 0, "SessionIntegrationService", &integration_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "MimeService", &mime_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "IdleService", &idle_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "CompositorService", &compositor_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "CompositorTestSeed", &compositor_test_seed_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "BarLayoutPresentation", &bar_layout_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "WindowPresentation", &windows_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "WindowSurface", &window_surface_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "OverviewThumbnails", &thumbnails_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "WorkspacePresentation", &presentation_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "IntegrationLoader", &integration_loader_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "NumberedTestProvider", &numbered_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "HeadsetService", &headset_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "BatteryService", &battery_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "AudioService", &audio_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "StorageService", &storage_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "PackageUpdatesService", &package_updates_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "BluetoothService", &bluetooth_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "BluetoothTestSeed", &bluetooth_backend_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "PopupTestSeed", &popup_test_seed_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "PowerProfilesService", &power_profiles_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "TrayModel", &tray_model_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "KeyboardLayoutService", &keyboard_layout_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "NetworkService", &network_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "WeatherService", &weather_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "BrightnessService", &brightness_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "TopbarTestSeed", &topbar_test_seed_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "SessionOverlaySurface", &session_overlay_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "SessionService", &session_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "SystemInfoService", &system_info_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "AppearanceService", &appearance_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "NotificationService", &notifications_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "NotificationRuleModel", &notification_rules_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "CalendarService", &calendar_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "SidebarManager", &sidebar_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "LauncherService", &launcher_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "ClipboardHistory", &clipboard_history_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "LauncherSurface", &launcher_surface_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "PopupSurface", &popup_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "StatusPopupSurface", &status_popup_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "TrayMenuSurface", &tray_menu_surface_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "SettingsNavigationService", &settings_navigation_) >=
               0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "TooltipSurface", &tooltip_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "RecentAppsTracker", &recent_apps_tracker_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "SuspendInhibitorService",
                                        &suspend_inhibitor_service_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "MprisService", &mpris_) >= 0 &&
           qmlRegisterSingletonInstance("HolonightShell", 1, 0, "MprisTestSeed", &mpris_test_seed_) >= 0 &&
           qmlRegisterSingletonType<WeatherIconBridge>(
               "HolonightShell", 1, 0, "WeatherIconBridge",
               [](QQmlEngine* engine, QJSEngine*) -> QObject* { return new WeatherIconBridge(engine); }) >= 0 &&
           qmlRegisterSingletonType<ResourceMonitorService>(
               "HolonightShell", 1, 0, "ResourceMonitorService",
               [](QQmlEngine* engine, QJSEngine*) -> QObject* {
                 return new ResourceMonitorService(
                     [](const QString& path) -> QByteArray {
                       if (path == "/proc/stat") {
                         return "cpu 10 0 0 90\ncpu2 5 0 0 45\ncpu10 5 0 0 45\n";
                       }
                       return "MemTotal: 4096 kB\nMemAvailable: 3072 kB\nSwapTotal: 0 kB\n";
                     },
                     [] { return QVariantList{QVariantMap{{"label", "System"}, {"path", "/"}}}; }, engine);
               }) >= 0 &&
           qmlRegisterSingletonType<ShellRuntime>(
               "HolonightShell", 1, 0, "ShellRuntime",
               [](QQmlEngine* engine, QJSEngine*) -> QObject* { return new ShellRuntime(engine); }) >= 0;
  }

  [[nodiscard]] FakeNotificationService& notifications() { return notifications_; }
  [[nodiscard]] FakeSidebarManager& sidebar() { return sidebar_; }

 private:
  // MprisService owns its IMprisDBus via unique_ptr, so the FakeMprisDBus it hands over is
  // captured here (before std::move) to construct MprisTestSeed with a live reference.
  std::unique_ptr<IMprisDBus> captureMprisDbus() {
    auto owned = std::make_unique<FakeMprisDBus>();
    mpris_dbus_ = owned.get();
    return owned;
  }

  XdgTempIsolation xdg_isolation_;  // must be first — sets XDG_CONFIG_HOME before config_service
  FakeSessionIntegrationService integration_;
  FakeMimeService mime_;
  FakeIdleService idle_;
  ConfigService config_service_;
  // Record activation requests without sending commands to a real compositor.
  CompositorService compositor_{std::make_unique<TestWindowCommandBackend>()};
  BarLayoutPresentation bar_layout_;
  WindowPresentation windows_{&compositor_, true};
  FakeWindowSurface window_surface_;
  CompositorTestSeed compositor_test_seed_{compositor_};
  FakeNumberedProvider numbered_;
  OverviewThumbnails thumbnails_;
  WorkspacePresentation presentation_{&compositor_, &numbered_};
  IntegrationLoader integration_loader_{QStringList{}, QProcessEnvironment{}};
  BatteryService battery_;
  FakeHeadsetService headset_;
  SuspendInhibitorService suspend_inhibitor_service_{SuspendInhibitorService::SkipInit};
  AudioService audio_;
  TestBluetoothBackend bluetooth_backend_;
  BluetoothService bluetooth_{&bluetooth_backend_, nullptr};
  ApplicationLaunchService storage_launcher_{nullptr,
                                             [](auto, const auto&, const auto*, const auto&) { return QString{}; },
                                             [] { return ApplicationLaunchService::Capabilities{}; }};
  NullStorageBackend storage_backend_;
  HoloNight::System::StorageController storage_controller_{&storage_backend_};
  StorageService storage_{&storage_controller_};
  PackageUpdatesService package_updates_;
  PopupTestSeed popup_test_seed_{storage_backend_, audio_, battery_};
  FakePowerProfilesService power_profiles_;
  TrayModel tray_model_{&config_service_};
  FakeKeyboardLayoutService keyboard_layout_;
  FakeNetworkService network_;
  FakeWeatherService weather_;
  FakeBrightnessService brightness_;
  FakeTopbarTestSeed topbar_test_seed_;
  FakeSessionService session_;
  FakeSessionOverlaySurface session_overlay_{session_};
  FakeSystemInfoService system_info_;
  FakeAppearanceService appearance_;
  FakeNotificationService notifications_;
  FakeNotificationRuleModel notification_rules_;
  FakeCalendarService calendar_;
  FakeSidebarManager sidebar_;
  FakeLauncherService launcher_;
  FakeLauncherSurface launcher_surface_;
  FakeClipboardHistory clipboard_history_;
  FakePopupSurface popup_;
  FakeStatusPopupSurface status_popup_;
  FakeTrayMenuSurface tray_menu_surface_;
  FakeSettingsNavigationService settings_navigation_;
  FakeTooltipSurface tooltip_;
  FakeRecentAppsTracker recent_apps_tracker_;
  FakeMprisDBus* mpris_dbus_{nullptr};
  MprisService mpris_{captureMprisDbus()};
  MprisTestSeed mpris_test_seed_{*mpris_dbus_};
};

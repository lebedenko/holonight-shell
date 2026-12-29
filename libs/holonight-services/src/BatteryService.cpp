#include "BatteryService.h"

#include "BatteryState.h"

#include <QFile>
#include <QList>
#include <QLoggingCategory>

#include <algorithm>
#include <memory>

Q_LOGGING_CATEGORY(lcBattery, "holonight.battery")

static constexpr auto kUPowerService = "org.freedesktop.UPower";
static constexpr auto kDeviceIface = "org.freedesktop.UPower.Device";
static constexpr auto kPropertiesIface = "org.freedesktop.DBus.Properties";

BatteryService::BatteryService(QObject* parent) : BatteryService(std::make_unique<QtDbusPropertyClient>(), parent) {}

BatteryService::BatteryService(DbusPropertyClientPtr dbus, QObject* parent) : QObject(parent), dbus_(std::move(dbus)) {}

BatteryService::BatteryService(SkipInitTag /*tag*/, QObject* parent) : QObject(parent) {}

void BatteryService::start() {
  if (started_) {
    return;
  }
  started_ = true;

  if (!dbus_->systemBusConnected()) {
    qCWarning(lcBattery) << "BatteryService: system D-Bus not available";
    return;
  }

  dbus_->upowerDevicesAsync(this, [this](auto devices) {
    if (devices) inspectDevices(std::move(*devices));
  });
}

void BatteryService::inspectDevices(QList<QDBusObjectPath> paths) {
  if (paths.isEmpty()) return;
  const auto path = paths.takeFirst().path();
  dbus_->propertyAsync(this, kUPowerService, path, kDeviceIface, "Type",
                       [this, path, paths = std::move(paths)](auto type) mutable {
                         if (!type || !isUPowerBatteryDevice(*type)) return inspectDevices(std::move(paths));
                         device_path_ = path;
                         dbus_->connectSignal(kUPowerService, device_path_, kPropertiesIface, "PropertiesChanged", this,
                                              SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
                         readProperties();
                         probeChargeLimit();
                       });
}

void BatteryService::readProperties() {
  reading_ = true;
  dbus_->allPropertiesAsync(this, kUPowerService, device_path_, kDeviceIface, [this](auto properties) {
    reading_ = false;
    if (!properties) return;
    for (const auto& key : std::as_const(changed_during_read_)) properties->remove(key);
    changed_during_read_.clear();
    applyStateUpdate(batteryStateUpdateFromProperties(*properties));
  });
}

void BatteryService::applyStateUpdate(const BatteryStateUpdate& update) {
  // Apply reset-triggering state flags first so LowBatteryMonitor sees a consistent state
  // when percentChanged fires. Then emit discharging last so dischargingChanged (which also
  // triggers threshold checks) has an up-to-date percent_ to read.
  if (update.charging.has_value()) {
    setCharging(*update.charging);
  }
  if (update.fully_charged.has_value()) {
    setFullyCharged(*update.fully_charged);
  }
  if (update.present.has_value()) {
    setPresent(*update.present);
  }
  if (update.time_to_empty.has_value()) {
    setTimeToEmpty(*update.time_to_empty);
  }
  if (update.time_to_full.has_value()) {
    setTimeToFull(*update.time_to_full);
  }
  if (update.health.has_value()) {
    setHealth(*update.health);
  }
  if (update.charge_cycles.has_value()) {
    setChargeCycles(*update.charge_cycles);
  }
  if (update.charge_limit.has_value()) {
    setChargeLimit(*update.charge_limit);
  }
  if (update.percent.has_value()) {
    setPercent(*update.percent);
  }
  if (update.discharging.has_value()) {
    setDischarging(*update.discharging);
  }
}

int BatteryService::timeRemaining() const {
  if (discharging_) {
    return time_to_empty_;
  }
  if (charging_) {
    return time_to_full_;
  }
  return 0;
}

void BatteryService::onPropertiesChanged(const QString& interface, const QVariantMap& changed,
                                         const QStringList& /*invalidated*/) {
  if (interface != QLatin1String(kDeviceIface)) {
    return;
  }

  if (reading_)
    for (auto it = changed.begin(); it != changed.end(); ++it) changed_during_read_.insert(it.key());
  applyStateUpdate(batteryStateUpdateFromProperties(changed));
}

void BatteryService::setPercent(int value) {
  const int clamped_value = std::clamp(value, 0, 100);
  if (percent_ == clamped_value) {
    return;
  }
  percent_ = clamped_value;
  emit percentChanged();
}

void BatteryService::setCharging(bool value) {
  if (charging_ == value) {
    return;
  }
  charging_ = value;
  emit chargingChanged();
  emit timeRemainingChanged();  // timeRemaining() selects time-to-full vs time-to-empty by state
}

void BatteryService::setDischarging(bool value) {
  if (discharging_ == value) {
    return;
  }
  discharging_ = value;
  emit dischargingChanged();
  emit timeRemainingChanged();  // timeRemaining() selects time-to-full vs time-to-empty by state
}

void BatteryService::setFullyCharged(bool value) {
  if (fully_charged_ == value) {
    return;
  }
  fully_charged_ = value;
  emit fullyChargedChanged();
}

void BatteryService::setPresent(bool value) {
  if (present_ == value) {
    return;
  }
  present_ = value;
  emit presentChanged();
}

void BatteryService::setTimeToEmpty(int value) {
  if (time_to_empty_ == value) {
    return;
  }
  time_to_empty_ = value;
  if (discharging_) {
    emit timeRemainingChanged();
  }
}

void BatteryService::setTimeToFull(int value) {
  if (time_to_full_ == value) {
    return;
  }
  time_to_full_ = value;
  if (charging_) {
    emit timeRemainingChanged();
  }
}

void BatteryService::setHealth(int value) {
  if (health_ == value) {
    return;
  }
  health_ = value;
  emit healthChanged();
}

void BatteryService::setChargeCycles(int value) {
  if (charge_cycles_ == value) {
    return;
  }
  charge_cycles_ = value;
  emit chargeCyclesChanged();
}

void BatteryService::setChargeLimit(int value) {
  if (charge_limit_ == value) {
    return;
  }
  charge_limit_ = value;
  emit chargeLimitChanged();
}

void BatteryService::probeChargeLimit() {
  // Probe 1: UPower ChargeEndThreshold on the battery device object.
  dbus_->propertyAsync(this, kUPowerService, device_path_, kDeviceIface, "ChargeEndThreshold", [this](auto upower_val) {
    if (upower_val.has_value() && upower_val->isValid()) {
      const int limit = static_cast<int>(upower_val->toUInt());
      if (limit > 0) {
        setChargeLimit(limit);
        return;
      }
    }

    // Probes 2–3: sysfs charge_control_end_threshold (paths configurable for tests).
    for (const QString& sysfs_path : sysfs_charge_limit_paths_) {
      QFile file{sysfs_path};
      if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        continue;
      }
      const int limit = file.readAll().trimmed().toInt();
      if (limit > 0) {
        setChargeLimit(limit);
        return;
      }
    }

    // All probes failed — charge_limit_ stays -1, ChargeLimitRow remains hidden.
    qCInfo(lcBattery) << "BatteryService: charge limit not available on this system";
  });
}

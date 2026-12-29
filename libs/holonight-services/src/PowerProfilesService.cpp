#include "PowerProfilesService.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusServiceWatcher>
#include <QLoggingCategory>
#include <QMetaType>

#include <memory>

Q_LOGGING_CATEGORY(lcPowerProfiles, "holonight.powerprofiles")

namespace {
constexpr auto kFreedesktopService = "org.freedesktop.UPower.PowerProfiles";
constexpr auto kFreedesktopPath = "/org/freedesktop/UPower/PowerProfiles";
constexpr auto kHadessService = "net.hadess.PowerProfiles";
constexpr auto kHadessPath = "/net/hadess/PowerProfiles";
constexpr auto kPropertiesIface = "org.freedesktop.DBus.Properties";
constexpr auto kActiveProfileProp = "ActiveProfile";
constexpr auto kProfilesProp = "Profiles";
constexpr auto kProfileNameKey = "Profile";
}  // namespace

PowerProfilesService::PowerProfilesService(QObject* parent)
    : PowerProfilesService(std::make_unique<QtDbusPropertyClient>(), parent) {}

PowerProfilesService::PowerProfilesService(DbusPropertyClientPtr dbus, QObject* parent)
    : QObject(parent), dbus_(std::move(dbus)) {}

PowerProfilesService::PowerProfilesService(SkipInitTag /*tag*/, QObject* parent) : QObject(parent) {}

void PowerProfilesService::start() {
  if (started_) {
    return;
  }
  started_ = true;

  if (!dbus_->systemBusConnected()) {
    qCWarning(lcPowerProfiles) << "PowerProfilesService: system D-Bus not available";
    return;
  }

  setupWatcher();
  initFromService();
}

void PowerProfilesService::setupWatcher() {
  // Watch both bus names so the buttons appear/disappear if the daemon is (re)started or stopped
  // at runtime. The interface name matches the bus name for this daemon, so detection re-runs in
  // full on registration.
  watcher_ = new QDBusServiceWatcher(this);
  watcher_->setConnection(QDBusConnection::systemBus());
  watcher_->setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
  watcher_->addWatchedService(QLatin1String(kFreedesktopService));
  watcher_->addWatchedService(QLatin1String(kHadessService));
  connect(watcher_, &QDBusServiceWatcher::serviceOwnerChanged, this,
          [this](const QString&, const QString&, const QString&) {
            clearState();
            initFromService();
          });
}

void PowerProfilesService::initFromService() {
  disconnectPropertiesChanged();
  pending_changes_.clear();
  probeService(false, ++generation_);
}

void PowerProfilesService::probeService(bool legacy, quint64 generation) {
  const auto name = QString::fromLatin1(legacy ? kHadessService : kFreedesktopService);
  dbus_->serviceRegisteredAsync(this, name, [this, legacy, generation, name](bool present) {
    if (generation != generation_) return;
    if (!present) {
      if (!legacy) return probeService(true, generation);
      return clearState();
    }
    service_ = iface_ = name;
    path_ = QString::fromLatin1(legacy ? kHadessPath : kFreedesktopPath);
    if (!dbus_->connectSignal(service_, path_, QLatin1String(kPropertiesIface), QStringLiteral("PropertiesChanged"),
                              this, SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)))) {
      qCWarning(lcPowerProfiles) << "PowerProfilesService: failed to connect PropertiesChanged for" << service_;
      clearState();
      return;
    }
    properties_changed_connected_ = true;

    dbus_->allPropertiesAsync(this, service_, path_, iface_, [this, generation](auto properties) {
      if (generation != generation_) return;
      if (!properties) return clearState();
      properties->insert(pending_changes_);
      pending_changes_.clear();
      applyActiveProfile(properties->value(QLatin1String(kActiveProfileProp)).toString());
      applyProfiles(parseProfileNames(properties->value(QLatin1String(kProfilesProp))));

      setAvailable(true);
    });
  });
}

void PowerProfilesService::onPropertiesChanged(const QString& interface, const QVariantMap& changed,
                                               const QStringList& /*invalidated*/) {
  if (interface != iface_) {
    return;
  }
  if (!available_) {
    pending_changes_.insert(changed);
    return;
  }
  if (changed.contains(QLatin1String(kActiveProfileProp))) {
    applyActiveProfile(changed.value(QLatin1String(kActiveProfileProp)).toString());
  }
  if (changed.contains(QLatin1String(kProfilesProp))) {
    applyProfiles(parseProfileNames(changed.value(QLatin1String(kProfilesProp))));
  }
}

void PowerProfilesService::setProfile(const QString& profile) {
  if (!available_ || profile.isEmpty()) {
    return;
  }
  // No optimistic update: leave active_profile_ untouched and wait for the daemon's
  // PropertiesChanged echo so the UI always reflects the daemon's real state.
  dbus_->setPropertyAsync(this, service_, path_, iface_, kActiveProfileProp, profile,
                          [this, generation = generation_, profile](bool ok) {
                            if (!ok && generation == generation_)
                              qCWarning(lcPowerProfiles) << "PowerProfilesService: failed to set profile" << profile;
                          });
}

void PowerProfilesService::applyActiveProfile(const QString& profile) {
  if (active_profile_ == profile) {
    return;
  }
  active_profile_ = profile;
  emit activeProfileChanged();
}

void PowerProfilesService::applyProfiles(const QStringList& names) {
  const bool performance = names.contains(QStringLiteral("performance"));
  const bool balanced = names.contains(QStringLiteral("balanced"));
  const bool power_saver = names.contains(QStringLiteral("power-saver"));
  if (performance == has_performance_ && balanced == has_balanced_ && power_saver == has_power_saver_) {
    return;
  }
  has_performance_ = performance;
  has_balanced_ = balanced;
  has_power_saver_ = power_saver;
  emit profilesChanged();
}

void PowerProfilesService::setAvailable(bool value) {
  if (available_ == value) {
    return;
  }
  available_ = value;
  emit availableChanged();
}

void PowerProfilesService::disconnectPropertiesChanged() {
  if (!properties_changed_connected_) {
    return;
  }

  dbus_->disconnectSignal(service_, path_, QLatin1String(kPropertiesIface), QStringLiteral("PropertiesChanged"), this,
                          SLOT(onPropertiesChanged(QString, QVariantMap, QStringList)));
  properties_changed_connected_ = false;
}

void PowerProfilesService::clearState() {
  disconnectPropertiesChanged();
  service_.clear();
  path_.clear();
  iface_.clear();
  applyActiveProfile({});
  applyProfiles({});
  setAvailable(false);
}

QStringList PowerProfilesService::parseProfileNames(const QVariant& value) {
  // Profiles is aa{sv}: an array of dicts, each with a "Profile" string entry naming the profile.
  QStringList names;
  const auto appendName = [&names](const QVariantMap& entry) {
    const QString name = entry.value(QLatin1String(kProfileNameKey)).toString();
    if (!name.isEmpty()) {
      names << name;
    }
  };

  if (value.userType() == qMetaTypeId<QDBusArgument>()) {
    auto arg = value.value<QDBusArgument>();
    QList<QVariantMap> entries;
    arg >> entries;
    for (const auto& entry : entries) {
      appendName(entry);
    }
    return names;
  }

  if (value.canConvert<QList<QVariantMap>>()) {
    const auto entries = value.value<QList<QVariantMap>>();
    for (const auto& entry : entries) {
      appendName(entry);
    }
    return names;
  }

  if (value.canConvert<QVariantList>()) {
    const QVariantList entries = value.toList();
    for (const auto& entry : entries) {
      if (entry.canConvert<QVariantMap>()) {
        appendName(entry.toMap());
      }
    }
    return names;
  }

  return names;
}

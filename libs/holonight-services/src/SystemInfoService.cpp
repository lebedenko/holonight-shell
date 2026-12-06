#include "SystemInfoService.h"

#include "ConfigService.h"
#include "SystemInfo.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QLoggingCategory>
#include <QStringConverter>
#include <QTextStream>
#include <QUrl>

#include <array>
#include <cerrno>
#include <holonight_shell_config/config_parsers.h>
#include <pwd.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>

Q_LOGGING_CATEGORY(lcSystemInfo, "holonight.systeminfo")

namespace {
constexpr int kAccountsDbusTimeoutMs = 1000;

struct DbusConnectionOverride {
  bool has_custom{false};
  QDBusConnection custom_connection{QString()};
};

DbusConnectionOverride& dbusConnectionOverride() {
  static DbusConnectionOverride state;
  return state;
}

QDBusConnection accountsDbusConnection() {
  const DbusConnectionOverride& state = dbusConnectionOverride();
  return state.has_custom ? state.custom_connection : QDBusConnection::systemBus();
}

constexpr auto kAccountsService = "org.freedesktop.Accounts";
constexpr auto kAccountsManagerPath = "/org/freedesktop/Accounts";
constexpr auto kAccountsManagerInterface = "org.freedesktop.Accounts";
constexpr auto kAccountsUserInterface = "org.freedesktop.Accounts.User";

QString localUserName() {
  passwd account{};
  passwd* result = nullptr;
  std::vector<char> buffer(4096);
  const uid_t uid = getuid();
  int status = 0;
  while ((status = getpwuid_r(uid, &account, buffer.data(), buffer.size(), &result)) == ERANGE &&
         buffer.size() < 1024 * 1024) {
    buffer.resize(buffer.size() * 2);
  }
  if (status != 0 || result == nullptr) {
    return {};
  }
  return QString::fromLocal8Bit(account.pw_name);
}
}  // namespace

void SystemInfoService::setDbusConnection(const QDBusConnection& connection) {
  DbusConnectionOverride& state = dbusConnectionOverride();
  state.has_custom = true;
  state.custom_connection = connection;
}

void SystemInfoService::resetDbusConnection() {
  DbusConnectionOverride& state = dbusConnectionOverride();
  state.has_custom = false;
  state.custom_connection = QDBusConnection(QString());
}

SystemInfoService::SystemInfoService(ConfigService* config, QObject* parent)
    : QObject(parent),
      config_(config),
      accounts_bus_(accountsDbusConnection()),
      local_user_name_(localUserName()),
      user_name_(local_user_name_) {
  readOsRelease();
  if (!accounts_bus_.isConnected()) {
    return;
  }

  auto* watcher = new QDBusServiceWatcher(QString::fromLatin1(kAccountsService), accounts_bus_,
                                          QDBusServiceWatcher::WatchForOwnerChange, this);
  connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
          [this](const QString&, const QString&, const QString& owner) { setAccountsOwner(owner); });

  auto message =
      QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"), QStringLiteral("/org/freedesktop/DBus"),
                                     QStringLiteral("org.freedesktop.DBus"), QStringLiteral("GetNameOwner"));
  message << QString::fromLatin1(kAccountsService);
  auto* pending = new QDBusPendingCallWatcher(accounts_bus_.asyncCall(message, kAccountsDbusTimeoutMs), this);
  connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending] {
    const QDBusPendingReply<QString> reply = *pending;
    pending->deleteLater();
    if (owner_generation_ == 0 && !reply.isError()) {
      setAccountsOwner(reply.value());
    }
  });
}

void SystemInfoService::readOsRelease() {
  QFile file(QStringLiteral("/etc/os-release"));
  QHash<QString, QString> os_release;
  if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    os_release = parseOsRelease(stream.readAll());
  } else {
    qCWarning(lcSystemInfo) << "SystemInfoService: failed to read /etc/os-release:" << file.errorString();
  }

  const SystemInfoSnapshot snapshot = systemInfoFromOsRelease(os_release);
  name_ = snapshot.name;
  display_name_ = snapshot.display_name;
  logo_icon_name_ = resolveThemeLogoIconName(snapshot.logo_icon_name);

  // Steps 1-3 of the resolution precedence (SPEC.md Appendix A). Only reachable when a valid
  // file override, generic flag, or distro-table hit exists; falls through otherwise.
  if (applyLogoConfigOverride(os_release)) {
    qCInfo(lcSystemInfo) << "SystemInfoService: detected system" << name_ << "display" << display_name_ << "logo"
                         << logo_source_ << "(config/alias override)";
    return;
  }

  // Steps 4-5, unchanged (REQ-C-001 / REQ-C-002).
  const QString logo_path = findSystemLogoPath(os_release, {QStringLiteral("/usr/share/pixmaps")});
  logo_source_ = logo_path.isEmpty() ? QStringLiteral("image://icon/%1").arg(logo_icon_name_)
                                     : QUrl::fromLocalFile(logo_path).toString();
  logo_tinted_ = false;

  qCInfo(lcSystemInfo) << "SystemInfoService: detected system" << name_ << "display" << display_name_ << "logo"
                       << logo_source_;
}

bool SystemInfoService::applyLogoConfigOverride(const QHash<QString, QString>& os_release) {
  if (config_ != nullptr) {
    const HoloNight::ShellConfig::LogoConfig& logo_cfg = config_->logo();

    // Step 1: file override.
    if (!logo_cfg.file.isEmpty()) {
      const QFileInfo file_info(logo_cfg.file);
      if (file_info.exists() && file_info.isReadable()) {
        logo_source_ = QUrl::fromLocalFile(logo_cfg.file).toString();
        logo_tinted_ = false;
        return true;
      }
      qCWarning(HoloNight::ShellConfig::lcConfigParsers)
          << "Logo file override not readable:" << logo_cfg.file << "— falling back to next resolution step";
      // fall through to step 2/3, NOT the invalid path (REQ-NF-001)
    }

    // Step 2: generic flag.
    if (logo_cfg.generic) {
      logo_source_ = QStringLiteral("qrc:/HolonightShell/linux-logo/linux.svg");
      logo_tinted_ = true;
      return true;
    }
  }

  // Step 3: distro alias table.
  const QString dist_id = os_release.value(QStringLiteral("ID")).trimmed();
  QString mapped = mapDistroIdToLogoName(dist_id);
  if (mapped.isEmpty()) {
    const QStringList id_like = os_release.value(QStringLiteral("ID_LIKE")).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString& token : id_like) {
      mapped = mapDistroIdToLogoName(token.trimmed());
      if (!mapped.isEmpty()) {
        break;
      }
    }
  }
  if (!mapped.isEmpty()) {
    logo_source_ = QStringLiteral("qrc:/HolonightShell/linux-logo/%1.svg").arg(mapped);
    logo_tinted_ = true;
    return true;
  }

  return false;
}

QString SystemInfoService::resolveThemeLogoIconName(const QString& icon_name) {
  if (!icon_name.isEmpty() && QIcon::hasThemeIcon(icon_name)) {
    return icon_name;
  }

  static constexpr std::array fallback_icons = {
      "distributor-logo",
      "computer-symbolic",
  };

  for (const char* fallback_icon : fallback_icons) {
    const QString candidate = QString::fromLatin1(fallback_icon);
    if (QIcon::hasThemeIcon(candidate)) {
      return candidate;
    }
  }

  return QStringLiteral("computer-symbolic");
}

void SystemInfoService::setAccountsOwner(const QString& owner) {
  ++owner_generation_;
  if (!account_path_.isEmpty()) {
    accounts_bus_.disconnect(accounts_owner_, account_path_, QString::fromLatin1(kAccountsUserInterface),
                             QStringLiteral("Changed"), this, SLOT(refreshProfile()));
  }
  accounts_owner_ = owner;
  account_path_.clear();
  if (!avatar_path_.isEmpty() || !real_name_.isEmpty() || user_name_ != local_user_name_) {
    avatar_path_.clear();
    real_name_.clear();
    user_name_ = local_user_name_;
    emit profileChanged();
  }
  if (!owner.isEmpty()) {
    resolveAccount();
  }
}

void SystemInfoService::resolveAccount() {
  auto message =
      QDBusMessage::createMethodCall(accounts_owner_, QString::fromLatin1(kAccountsManagerPath),
                                     QString::fromLatin1(kAccountsManagerInterface), QStringLiteral("FindUserById"));
  message << static_cast<qlonglong>(getuid());
  auto* pending = new QDBusPendingCallWatcher(accounts_bus_.asyncCall(message, kAccountsDbusTimeoutMs), this);
  connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending, generation = owner_generation_] {
    const QDBusPendingReply<QDBusObjectPath> reply = *pending;
    pending->deleteLater();
    if (generation != owner_generation_ || reply.isError() || reply.value().path().isEmpty()) {
      return;
    }

    account_path_ = reply.value().path();
    accounts_bus_.connect(accounts_owner_, account_path_, QString::fromLatin1(kAccountsUserInterface),
                          QStringLiteral("Changed"), this, SLOT(refreshProfile()));
    refreshProfile();
  });
}

void SystemInfoService::refreshProfile() {
  if (account_path_.isEmpty()) {
    return;
  }
  auto message = QDBusMessage::createMethodCall(
      accounts_owner_, account_path_, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("GetAll"));
  message << QString::fromLatin1(kAccountsUserInterface);
  auto* pending = new QDBusPendingCallWatcher(accounts_bus_.asyncCall(message, kAccountsDbusTimeoutMs), this);
  connect(pending, &QDBusPendingCallWatcher::finished, this,
          [this, pending, generation = owner_generation_, request = ++profile_request_] {
            const QDBusPendingReply<QVariantMap> reply = *pending;
            pending->deleteLater();
            if (generation != owner_generation_ || request != profile_request_ || reply.isError()) {
              return;
            }
            const auto properties = reply.value();
            if (!properties.contains(QStringLiteral("UserName"))) {
              return;
            }
            avatar_path_ = properties.value(QStringLiteral("IconFile")).toString();
            real_name_ = properties.value(QStringLiteral("RealName")).toString();
            user_name_ = properties.value(QStringLiteral("UserName")).toString();
            if (user_name_.isEmpty()) {
              user_name_ = local_user_name_;
            }
            emit profileChanged();
          });
}

#include "LogindSessionResolver.h"

#include "AsyncDbus.h"
#include "SessionProbe.h"

#include <QCoreApplication>
#include <QDBusObjectPath>

namespace {
constexpr auto kLogindService = "org.freedesktop.login1";
constexpr auto kLogindPath = "/org/freedesktop/login1";
constexpr auto kLogindManagerIface = "org.freedesktop.login1.Manager";
constexpr int kLoginctlTimeoutMs{2000};
}  // namespace

QString resolveActiveLogindSessionPath(const LogindSessionResolverHooks& hooks) {
  QString pid_session_path = hooks.session_path_for_pid();
  if (!pid_session_path.isEmpty()) {
    return pid_session_path;
  }

  const QString session_id = hooks.active_session_id();
  if (session_id.isEmpty()) {
    return {};
  }

  return hooks.session_path_for_id(session_id);
}

void resolveActiveLogindSessionPath(QObject* owner, std::function<void(QString)> done) {
  const auto lookup = [owner](const QString& method, QVariant argument, auto callback) {
    requestDbus<QDBusObjectPath>(owner, QDBusConnection::systemBus(), kLogindService, kLogindPath, kLogindManagerIface,
                                 method, {argument}, kLoginctlTimeoutMs, [callback](const auto& reply) {
                                   callback(reply.isError() ? QString{} : reply.value().path());
                                 });
  };
  lookup("GetSessionByPID", static_cast<quint32>(QCoreApplication::applicationPid()),
         [owner, lookup, done](const QString& path) {
           if (!path.isEmpty()) return done(path);
           // Systemd user services can run outside session-N.scope.
           runSessionQuery(owner, "loginctl", {"show-seat", "--property=ActiveSession", "--value", "seat0"},
                           kLoginctlTimeoutMs, [lookup, done](bool ok, const QByteArray& id) {
                             if (!ok || id.isEmpty()) return done({});
                             lookup("GetSession", QString::fromLatin1(id), done);
                           });
         });
}

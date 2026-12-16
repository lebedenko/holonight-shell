#include "WindowActivationServer.h"

#include "CompositorService.h"

#include <QDBusAbstractAdaptor>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusServiceWatcher>
#include <QLoggingCategory>
#include <QTimer>

namespace {

Q_LOGGING_CATEGORY(lcWindowActivationServer, "holonight.windowactivation.server")

QStringView resultCategory(WindowActivationResult result) {
  switch (result) {
    case WindowActivationResult::Accepted:
      return u"accepted";
    case WindowActivationResult::InvalidRequest:
      return u"invalid";
    case WindowActivationResult::Unsupported:
      return u"unsupported";
    case WindowActivationResult::Disconnected:
      return u"disconnected";
    case WindowActivationResult::Missing:
      return u"missing";
    case WindowActivationResult::Ambiguous:
      return u"ambiguous";
    case WindowActivationResult::Busy:
      return u"busy";
    case WindowActivationResult::Failed:
      return u"failed";
  }
  return u"failed";
}

const QString kAgentService = QStringLiteral("org.holonight.AgentActivity1");

class WindowActivationAdaptor final : public QDBusAbstractAdaptor {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.holonight.Shell.WindowActivation1")

 public:
  explicit WindowActivationAdaptor(WindowActivationServer* server) : QDBusAbstractAdaptor(server), server_(server) {
    auto bus = QDBusConnection::sessionBus();
    if (server_->compositor() != nullptr && bus.isConnected()) {
      watch(bus);
      bus.connect(kAgentService, QStringLiteral("/org/holonight/AgentActivity1"), kAgentService,
                  QStringLiteral("SessionRemoved"), this, SLOT(removed(QString, QString)));
    }
  }

 public Q_SLOTS:
  // NOLINTNEXTLINE(readability-identifier-naming)
  bool BindAgentSession(const QString& session_id, const QString& provider, const QString& icon,
                        const QList<quint32>& lineage, const QString& title, const QDBusMessage& call) {
    auto bus = QDBusConnection::sessionBus();
    if ((server_->compositor() == nullptr) || bus.interface()->serviceOwner(kAgentService).value() != call.service()) {
      return false;
    }
    const WindowActivationRequest request{.process_lineage = lineage, .title_hint = title};
    pending_.remove(session_id);
    if (server_->compositor()->bindAgent(session_id, provider, icon, request)) {
      return true;
    }
    // Keep the Qt event loop free while the terminal title propagates.
    call.setDelayedReply(true);
    auto* timer = new QTimer(this);
    pending_.insert(session_id, timer);
    connect(timer, &QTimer::timeout, this,
            [this, timer, session_id, provider, icon, request, call, bus, tries = 0] mutable {
              const bool current = pending_.value(session_id) == timer;
              const bool bound = current && server_->compositor()->bindAgent(session_id, provider, icon, request);
              if (!bound && current && ++tries < 14) {
                return;
              }
              if (current) {
                pending_.remove(session_id);
              }
              timer->stop();
              timer->deleteLater();
              if (call.isReplyRequired()) {
                bus.send(call.createReply(QVariant(bound)));
              }
            });
    timer->start(25);
    return false;
  }

  // Protocol spelling is fixed by the public D-Bus contract.
  // NOLINTNEXTLINE(readability-identifier-naming)
  bool RequestWindowActivation(const QList<quint32>& processLineage, const QString& titleHint) {
    return server_->requestWindowActivation(processLineage, titleHint);
  }

 private:
  QHash<QString, QTimer*> pending_;
  WindowActivationServer* server_;

 public:
  void watch(const QDBusConnection& bus) {
    auto* watcher = new QDBusServiceWatcher(kAgentService, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this] {
      pending_.clear();
      server_->compositor()->clearAgents();
    });
  }
 private Q_SLOTS:
  void removed(const QString& session_id, const QString& /*result*/) {
    pending_.remove(session_id);
    server_->compositor()->removeAgent(session_id);
  }
};

}  // namespace

WindowActivationServer::WindowActivationServer(CompositorService* compositor, QObject* parent)
    : QObject(parent), compositor_(compositor) {
  new WindowActivationAdaptor(this);
}

WindowActivationServer::~WindowActivationServer() {
  QDBusConnection bus = QDBusConnection::sessionBus();
  if (object_registered_) {
    bus.unregisterObject(QLatin1String(kObjectPath));
  }
  if (service_registered_) {
    bus.unregisterService(QLatin1String(kServiceName));
  }
}

bool WindowActivationServer::start() {
  if (start_attempted_) {
    return object_registered_;
  }
  start_attempted_ = true;

  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected() || !bus.registerService(QLatin1String(kServiceName))) {
    qCWarning(lcWindowActivationServer) << "registration failed: service unavailable";
    return false;
  }
  service_registered_ = true;

  if (!bus.registerObject(QLatin1String(kObjectPath), this, QDBusConnection::ExportAdaptors)) {
    qCWarning(lcWindowActivationServer) << "registration failed: object unavailable";
    bus.unregisterService(QLatin1String(kServiceName));
    service_registered_ = false;
    return false;
  }
  object_registered_ = true;
  qCInfo(lcWindowActivationServer) << "registered";
  return true;
}

bool WindowActivationServer::requestWindowActivation(const QList<quint32>& process_lineage, const QString& title_hint) {
  const WindowActivationResult result =
      compositor_ == nullptr
          ? WindowActivationResult::Unsupported
          : compositor_->requestWindowActivation({.process_lineage = process_lineage, .title_hint = title_hint});
  qCInfo(lcWindowActivationServer) << "request result:" << resultCategory(result);
  return result == WindowActivationResult::Accepted;
}

#include "WindowActivationServer.moc"

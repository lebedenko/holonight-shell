#include "SessionService.h"

#include "SessionProbe.h"
#include "session/CommandRunner.h"
#include "session/LogindSessionBackend.h"
#include "session/ProcessEnvironment.h"
#include "session/SessionBackend.h"

SessionService::SessionService(QObject* parent) : SessionService(static_cast<IntegrationPlugin*>(nullptr), parent) {}
SessionService::SessionService(IntegrationPlugin* integration, QObject* parent)
    : QObject(parent),
      env_(std::make_unique<SystemProcessEnvironment>()),
      runner_(std::make_unique<DetachedCommandRunner>()),
      backend_((integration != nullptr) ? integration->createSession(env_.get(), runner_.get())
                                        : std::make_unique<LogindSessionBackend>(env_.get(), runner_.get())) { refreshLocker(false); }

SessionService::SessionService(std::unique_ptr<SessionBackend> backend, QObject* parent)
    : QObject(parent), backend_(std::move(backend)) {}

SessionService::~SessionService() = default;

QString SessionService::backendName() const { return backend_->backendName(); }

bool SessionService::logoutSupported() const { return backend_->logoutSupported(); }

bool SessionService::lockerAvailable() const { return backend_->lockerAvailable(); }

QString SessionService::lockerName() const { return backend_->lockerName(); }

void SessionService::refreshLocker(bool lock) {
  const auto generation = ++locker_generation_;
  probeSession(this, [this, generation, lock](const auto& snapshot) {
    if (generation != locker_generation_) {
      return;
    }
    env_->snapshot = snapshot;
    const auto previous = lockerName();
    backend_->refreshLocker();
    if (lockerName() != previous) {
      Q_EMIT lockerChanged();
    }
    if (lock) {
      lock_pending_ = false;
      dispatchLock();
    }
  }, lock);
}

void SessionService::lockScreen() {
  if (!env_) {
    dispatchLock();
  } else if (!lock_pending_) {
    lock_pending_ = true;
    refreshLocker(true);
  }
}

void SessionService::dispatchLock() {
  const SessionCommandResult result = backend_->lockScreen();
  if (!result.ok) {
    emit commandFailed(QStringLiteral("lock"), result.reason);
  }
}

void SessionService::logout() {
  if (!env_ || !logoutSupported()) {
    dispatchLogout();
    return;
  }
  if (logout_pending_) {
    return;
  }
  logout_pending_ = true;
  probeSession(this, [this](const auto& snapshot) {
    env_->snapshot = snapshot;
    runSessionQuery(this, "holonight-session-state", {"probe"}, 15000, [this](bool ok, const QByteArray& output) {
      using State = ProcessEnvironment::ManagedSession;
      env_->ownership = State::Unverifiable;
      if (ok && output == "managed") {
        env_->ownership = State::Managed;
      } else if (ok && output == "unmanaged") {
        env_->ownership = State::Unmanaged;
      }
      logout_pending_ = false;
      dispatchLogout();
    });
  }, true);
}

void SessionService::dispatchLogout() {
  const SessionCommandResult result = backend_->logout();
  if (!result.ok) {
    emit commandFailed(QStringLiteral("logout"), result.reason);
  }
}

void SessionService::sleep() {
  const SessionCommandResult result = backend_->sleep();
  if (!result.ok) {
    emit commandFailed(QStringLiteral("sleep"), result.reason);
  }
}

void SessionService::reboot() {
  const SessionCommandResult result = backend_->reboot();
  if (!result.ok) {
    emit commandFailed(QStringLiteral("reboot"), result.reason);
  }
}

void SessionService::shutdown() {
  const SessionCommandResult result = backend_->shutdown();
  if (!result.ok) {
    emit commandFailed(QStringLiteral("shutdown"), result.reason);
  }
}

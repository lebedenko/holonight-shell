#include "IdleInhibitor.h"

#include "AsyncDbus.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusUnixFileDescriptor>
#include <QLoggingCategory>

#include <unistd.h>

Q_LOGGING_CATEGORY(lcIdleInhibitor, "holonight.idle.inhibitor")

namespace {
constexpr auto kLogindService = "org.freedesktop.login1";
constexpr auto kLogindPath = "/org/freedesktop/login1";
constexpr auto kLogindManagerIface = "org.freedesktop.login1.Manager";
}  // namespace

IdleInhibitor::IdleInhibitor(QObject* parent) : QObject(parent) {}

IdleInhibitor::~IdleInhibitor() { releaseFd(); }

void IdleInhibitor::acquire(const QString& reason, Completion done) {
  if (isHeld()) return done(true);
  pending_.append(std::move(done));
  if (pending_.size() > 1) return;
  requestDbus<QDBusUnixFileDescriptor>(
      this, QDBusConnection::systemBus(), kLogindService, kLogindPath, kLogindManagerIface, "Inhibit",
      {QStringLiteral("idle:sleep"), QStringLiteral("HoloNight Shell"), reason, QStringLiteral("block")}, 2000,
      [this, generation = generation_](const auto& reply) {
        // An obsolete reply retains ownership of its descriptor and closes it on destruction.
        if (generation != generation_) return;
        if (!reply.isError()) inhibit_fd_ = reply.value().takeFileDescriptor();
        const bool held = isHeld();
        for (auto& callback : std::exchange(pending_, {})) callback(held);
      });
}

void IdleInhibitor::release() {
  ++generation_;
  releaseFd();
  for (auto& callback : std::exchange(pending_, {})) callback(false);
}

void IdleInhibitor::releaseFd() {
  if (inhibit_fd_ < 0) {
    return;
  }
  ::close(inhibit_fd_);
  qCInfo(lcIdleInhibitor) << "Inhibitor released, fd:" << inhibit_fd_;
  inhibit_fd_ = -1;
}

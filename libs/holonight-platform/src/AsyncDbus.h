#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

template <typename T, typename Callback>
void requestDbus(QObject* owner, const QDBusConnection& bus, const QString& service, const QString& path,
                 const QString& interface, const QString& method, const QVariantList& arguments, int timeout_ms,
                 Callback done) {
  if (!bus.isConnected()) {
    QMetaObject::invokeMethod(
        owner,
        [done = std::move(done)] {
          done(QDBusPendingReply<T>(
              QDBusPendingCall::fromError(QDBusError(QDBusError::Disconnected, "Bus unavailable"))));
        },
        Qt::QueuedConnection);
    return;
  }
  auto message = QDBusMessage::createMethodCall(service, path, interface, method);
  message.setArguments(arguments);
  auto* watcher = new QDBusPendingCallWatcher(bus.asyncCall(message, timeout_ms), owner);
  QObject::connect(watcher, &QDBusPendingCallWatcher::finished, owner, [done = std::move(done)](auto* call) {
    call->deleteLater();
    done(QDBusPendingReply<T>(*call));
  });
}

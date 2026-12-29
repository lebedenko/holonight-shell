#pragma once

#include "IntegrationPlugin.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>

#include <memory>

class SystemProcessEnvironment;
class CommandRunner;
class SessionBackend;

// QML adapter over the selected integration. Common logind operations remain available without a plugin.
class SessionService : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON

  Q_PROPERTY(QString backendName READ backendName CONSTANT)
  Q_PROPERTY(bool logoutSupported READ logoutSupported CONSTANT)
  Q_PROPERTY(bool lockerAvailable READ lockerAvailable NOTIFY lockerChanged)
  Q_PROPERTY(QString lockerName READ lockerName NOTIFY lockerChanged)

 public:
  explicit SessionService(QObject* parent = nullptr);
  explicit SessionService(IntegrationPlugin* integration, QObject* parent = nullptr);
  // Test seam: takes ownership of a pre-built backend (seams owned by the caller).
  explicit SessionService(std::unique_ptr<SessionBackend> backend, QObject* parent = nullptr);
  ~SessionService() override;

  SessionService(const SessionService&) = delete;
  SessionService& operator=(const SessionService&) = delete;
  SessionService(SessionService&&) = delete;
  SessionService& operator=(SessionService&&) = delete;

  [[nodiscard]] QString backendName() const;
  [[nodiscard]] bool logoutSupported() const;
  [[nodiscard]] bool lockerAvailable() const;
  [[nodiscard]] QString lockerName() const;

  Q_INVOKABLE void lockScreen();
  Q_INVOKABLE void logout();
  Q_INVOKABLE void sleep();
  Q_INVOKABLE void reboot();
  Q_INVOKABLE void shutdown();

 Q_SIGNALS:
  void lockerChanged();
  // Emitted when a session command's backend dispatch fails to launch. `action` is one of
  // "lock"/"logout"/"sleep"/"reboot"/"shutdown"; `reason` is a human-readable failure description.
  void commandFailed(const QString& action, const QString& reason);

 private:
  // Declared before backend_ so they are constructed first: the backend holds raw pointers into
  // them. Null in the test-injection path, where the caller owns the seams.
  void refreshLocker(bool lock);
  void dispatchLock();
  void dispatchLogout();
  bool lock_pending_{false};
  bool logout_pending_{false};
  quint64 locker_generation_{0};
  std::unique_ptr<SystemProcessEnvironment> env_;
  std::unique_ptr<CommandRunner> runner_;
  const std::unique_ptr<SessionBackend> backend_;
};

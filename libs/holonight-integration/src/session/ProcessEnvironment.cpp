#include "ProcessEnvironment.h"

bool SystemProcessEnvironment::isRunning(const QString& process_name) const {
  return snapshot.processes.contains(process_name.left(15));
}

QString SystemProcessEnvironment::findExecutable(const QString& name) const {
  return snapshot.executables.value(name);
}

bool SystemProcessEnvironment::isUserServiceActive(const QString& service_name) const {
  return snapshot.services.contains(service_name);
}

ProcessEnvironment::ManagedSession SystemProcessEnvironment::managedSession() const { return ownership; }

#include "SessionProbe.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFutureWatcher>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

namespace {
using Snapshot = SystemProcessEnvironment::Snapshot;

Snapshot discoverProcesses() {
  Snapshot snapshot;
  const QDir proc(QStringLiteral("/proc"));
  for (const auto& entry : proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
    bool numeric = false;
    entry.toLongLong(&numeric);
    if (!numeric) {
      continue;
    }
    QFile comm(proc.filePath(entry + QStringLiteral("/comm")));
    if (comm.open(QIODevice::ReadOnly)) {
      snapshot.processes.insert(QString::fromUtf8(comm.readLine()).trimmed());
    }
  }
  for (const auto* name : {"hyprlock", "swaylock", "gtklock", "waylock", "uwsm"}) {
    const QString program = QString::fromLatin1(name);
    snapshot.executables.insert(program, QStandardPaths::findExecutable(program));
  }
  return snapshot;
}

struct Probe : QObject {
  using QObject::QObject;
  Snapshot snapshot;
  int pending = 0;
  QList<std::function<void(const Snapshot&)>> callbacks;
};
}  // namespace

void runSessionQuery(QObject* owner, const QString& program, const QStringList& arguments, int timeout_ms,
                     std::function<void(bool, const QByteArray&)> complete) {
  // The process outlives cancellation until Qt reaps it. Destroying a running
  // QProcess with the consumer would synchronously wait for its child.
  auto* process = new QProcess;
  auto* deadline = new QTimer(process);
  deadline->setSingleShot(true);
  QObject::connect(deadline, &QTimer::timeout, process, &QProcess::kill);
  QObject::connect(owner, &QObject::destroyed, process, &QProcess::kill);
  const auto finish = [process, deadline, context = QPointer<QObject>(owner),
                       complete = std::move(complete)](bool success) {
    const bool valid = success && deadline->isActive();
    deadline->stop();
    process->deleteLater();
    if (context) {
      complete(valid, process->readAllStandardOutput().trimmed());
    }
  };
  QObject::connect(process, &QProcess::finished, process, [finish](int code, QProcess::ExitStatus status) {
    finish(status == QProcess::NormalExit && code == 0);
  });
  QObject::connect(process, &QProcess::errorOccurred, process, [finish](QProcess::ProcessError error) {
    if (error == QProcess::FailedToStart) {
      finish(false);
    }
  });
  deadline->start(timeout_ms);
  process->start(program, arguments);
}

void probeSession(QObject* owner, std::function<void(const Snapshot&)> complete, bool fresh) {
  // Called on the application thread. Startup consumers share one pass,
  // while an explicit lock always rechecks current process ownership.
  static QPointer<Probe> startup;
  auto* probe = fresh ? nullptr : startup.data();
  const bool launch = !probe;
  if (launch) {
    probe = new Probe(QCoreApplication::instance());
    if (!fresh) {
      startup = probe;
    }
  }
  probe->callbacks.append([context = QPointer<QObject>(owner), complete = std::move(complete)](const Snapshot& result) {
    if (context) {
      complete(result);
    }
  });
  if (!launch) {
    return;
  }
  auto* watcher = new QFutureWatcher<Snapshot>(probe);
  QObject::connect(watcher, &QFutureWatcher<Snapshot>::finished, probe, [probe, watcher] {
    probe->snapshot = watcher->result();
    const auto done = [probe] {
      if (--probe->pending == 0) {
        if (startup == probe) {
          startup.clear();
        }
        probe->deleteLater();
        for (const auto& callback : std::as_const(probe->callbacks)) {
          callback(probe->snapshot);
        }
      }
    };
    probe->pending = 1;
    for (const auto* daemon : {"hypridle", "swayidle", "xss-lock"}) {
      const QString name = QString::fromLatin1(daemon);
      if (probe->snapshot.processes.contains(name)) {
        continue;
      }
      ++probe->pending;
      const auto unit = name + QStringLiteral(".service");
      runSessionQuery(probe, "systemctl", {"--user", "is-active", "--quiet", unit}, 1000,
                      [probe, unit, done](bool active, const QByteArray&) {
        if (active) {
          probe->snapshot.services.insert(unit);
        }
        done();
      });
    }
    done();
  });
  watcher->setFuture(QtConcurrent::run(discoverProcesses));
}

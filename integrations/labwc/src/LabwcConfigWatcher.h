#pragma once

#include <QFileSystemWatcher>
#include <QProcess>
#include <QTimer>

class LabwcConfigWatcher final : public QObject {
 public:
  explicit LabwcConfigWatcher(QObject* parent);

 private:
  void reconcile();
  void watch(const QString& path);
  QByteArray nativeDigest() const;

  const QString directory_;
  const QString appearance_;
  QFileSystemWatcher watcher_;
  QTimer debounce_;
  QProcess adapter_;
  QByteArray native_digest_;
  QByteArray pending_digest_;
};

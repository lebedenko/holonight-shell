#pragma once

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QHash>
#include <QTimer>
#include <QVariant>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <functional>

class ResourceMonitorService : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_SINGLETON
  Q_PROPERTY(QVariantMap current READ current NOTIFY sampled)
  Q_PROPERTY(QVariantList history READ history NOTIFY sampled)
  Q_PROPERTY(QVariantList storage READ storage NOTIFY storageChanged)

 public:
  using CpuCounters = std::array<quint64, 8>;
  using CpuSnapshot = QMap<int, CpuCounters>;
  using Reader = std::function<QByteArray(const QString&)>;
  using StorageQuery = std::function<QVariantList()>;

  explicit ResourceMonitorService(QObject* parent = nullptr);
  ResourceMonitorService(Reader reader, StorageQuery storage_query, QObject* parent = nullptr);

  QVariantMap current() const { return current_; }
  QVariantList history() const { return history_; }
  QVariantList storage() const { return storage_; }
  Q_INVOKABLE void setConsumerActive(QObject* consumer, bool active);

  static CpuSnapshot parseCpu(const QByteArray& data);
  static double cpuUsage(const CpuCounters& previous, const CpuCounters& current);
  static QVariantMap parseMemory(const QByteArray& data);
  static QVariantList selectMounts(const QByteArray& data, const QString& home, const QStringList& extras);

 Q_SIGNALS:
  void sampled();
  void storageChanged();

 private:
  void stopIfUnused();
  void sample();
  void refreshStorage();

  Reader reader_;
  StorageQuery storage_query_;
  QHash<QObject*, QMetaObject::Connection> consumers_;
  QElapsedTimer clock_;
  QTimer sample_timer_;
  QTimer storage_timer_;
  QFutureWatcher<QVariantList> storage_job_;
  quint64 session_ = 0;
  quint64 job_session_ = 0;
  bool storage_pending_ = false;
  bool gap_ = true;
  CpuSnapshot previous_cpu_;
  QVariantMap current_;
  QVariantList history_;
  QVariantList storage_;
};

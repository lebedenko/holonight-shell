#include "ResourceMonitorService.h"

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QtConcurrent/QtConcurrentRun>

#include <limits>

namespace {
constexpr qint64 kHistoryMs = 120000;

QByteArray readFile(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

QString mountPath(QByteArray field) {
  field.replace("\\040", " ").replace("\\011", "\t").replace("\\012", "\n").replace("\\134", "\\");
  return QFile::decodeName(field);
}

bool containsPath(const QString& mount, const QString& path) {
  return mount == "/" || mount == path || path.startsWith(mount + '/');
}

ResourceMonitorService::StorageQuery configuredStorageQuery() {
  const QDir config(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
  QSettings preferences(config.filePath("holonight/shell-preferences.ini"), QSettings::IniFormat);
  const auto value = preferences.value("resources/mounts");
  const auto extras =
      value.metaType().id() == QMetaType::QStringList ? value.toStringList() : value.toString().split(',');
  const auto home = QDir::homePath();
  return [home, extras] {
    auto rows = ResourceMonitorService::selectMounts(readFile("/proc/self/mountinfo"), home, extras);
    for (auto& value : rows) {
      auto row = value.toMap();
      const auto path = row.value("path").toString();
      if (row.value("eligible").toBool()) {
        const QStorageInfo capacity(path);
        if (capacity.isValid() && capacity.isReady() && capacity.rootPath() == path &&
            capacity.fileSystemType() == row.value("type").toByteArray() && capacity.bytesTotal() > 0 &&
            capacity.bytesAvailable() >= 0 && capacity.bytesAvailable() <= capacity.bytesTotal()) {
          row.insert("available", capacity.bytesAvailable());
          row.insert("usedFraction", 1.0 - double(capacity.bytesAvailable()) / double(capacity.bytesTotal()));
        }
      }
      value = row;
    }
    return rows;
  };
}
}  // namespace

ResourceMonitorService::ResourceMonitorService(QObject* parent)
    : ResourceMonitorService(readFile, configuredStorageQuery(), parent) {}

ResourceMonitorService::ResourceMonitorService(Reader reader, StorageQuery storage_query, QObject* parent)
    : QObject(parent), reader_(std::move(reader)), storage_query_(std::move(storage_query)) {
  clock_.start();
  sample_timer_.setInterval(1000);
  storage_timer_.setInterval(30000);
  connect(&sample_timer_, &QTimer::timeout, this, &ResourceMonitorService::sample);
  connect(&storage_timer_, &QTimer::timeout, this, &ResourceMonitorService::refreshStorage);
  connect(&storage_job_, &QFutureWatcherBase::finished, this, [this] {
    storage_pending_ = false;
    if (consumers_.isEmpty()) {
      return;
    }
    if (job_session_ != session_) {
      refreshStorage();
      return;
    }
    storage_ = storage_job_.result();
    Q_EMIT storageChanged();
  });
}

void ResourceMonitorService::setConsumerActive(QObject* consumer, bool active) {
  if (!consumer || consumers_.contains(consumer) == active) {
    return;
  }
  if (!active) {
    disconnect(consumers_.take(consumer));
    stopIfUnused();
    return;
  }
  consumers_.insert(consumer, connect(consumer, &QObject::destroyed, this, [this, consumer] {
                      consumers_.remove(consumer);
                      stopIfUnused();
                    }));
  if (consumers_.size() == 1) {
    ++session_;
    sample_timer_.start();
    storage_timer_.start();
    refreshStorage();
    sample();
  }
}

void ResourceMonitorService::stopIfUnused() {
  if (consumers_.isEmpty()) {
    sample_timer_.stop();
    storage_timer_.stop();
    previous_cpu_.clear();
    gap_ = true;
  }
}

void ResourceMonitorService::refreshStorage() {
  if (storage_pending_ || consumers_.isEmpty()) {
    return;
  }
  storage_pending_ = true;
  job_session_ = session_;
  storage_job_.setFuture(QtConcurrent::run(storage_query_));
}

ResourceMonitorService::CpuSnapshot ResourceMonitorService::parseCpu(const QByteArray& data) {
  CpuSnapshot result;
  for (const auto& line : data.split('\n')) {
    const auto fields = line.simplified().split(' ');
    const auto& name = fields.first();
    if (!name.startsWith("cpu") || fields.size() < 5) {
      continue;
    }
    bool valid_id = false;
    const int id = name == "cpu" ? -1 : name.mid(3).toInt(&valid_id);
    if (name != "cpu" && (!valid_id || id < 0 || name.mid(3) != QByteArray::number(id))) {
      continue;
    }
    CpuCounters counters{};
    bool valid = true;
    for (size_t i = 0; i < counters.size() && i + 1 < size_t(fields.size()); ++i) {
      bool ok = false;
      const auto& field = fields[qsizetype(i + 1)];
      counters[i] = field.toULongLong(&ok);
      valid = valid && ok && !field.startsWith('-');
    }
    if (valid) {
      result.insert(id, counters);
    }
  }
  return result;
}

double ResourceMonitorService::cpuUsage(const CpuCounters& previous, const CpuCounters& current) {
  double total = 0;
  double busy = 0;
  for (size_t i = 0; i < current.size(); ++i) {
    if (current[i] < previous[i]) {
      return -1;
    }
    const auto delta = double(current[i] - previous[i]);
    total += delta;
    if (i != 3 && i != 4) {
      busy += delta;
    }
  }
  return total > 0 ? 100.0 * busy / total : -1;
}

QVariantMap ResourceMonitorService::parseMemory(const QByteArray& data) {
  QHash<QByteArray, qint64> bytes;
  for (const auto& line : data.split('\n')) {
    const auto fields = line.simplified().split(' ');
    if (fields.size() != 3 || fields[2] != "kB") {
      continue;
    }
    bool ok = false;
    const auto kib = fields[1].toLongLong(&ok);
    if (ok && kib >= 0 && kib <= std::numeric_limits<qint64>::max() / 1024) {
      bytes.insert(fields[0], kib * 1024);
    }
  }
  QVariantMap metrics;
  const auto add = [&](const QString& name, const QByteArray& total_key, const QByteArray& free_key) {
    const auto total = bytes.value(total_key, -1);
    const auto free = bytes.value(free_key, -1);
    metrics.insert(name + "Total", total);
    metrics.insert(name + "Used", total > 0 && free >= 0 && free <= total ? total - free : -1);
  };
  add("memory", "MemTotal:", "MemAvailable:");
  add("swap", "SwapTotal:", "SwapFree:");
  return metrics;
}

void ResourceMonitorService::sample() {
  const auto cpu = parseCpu(reader_("/proc/stat"));
  QVariantList cores;
  double aggregate = -1;
  for (auto iter = cpu.cbegin(); iter != cpu.cend(); ++iter) {
    const int id = iter.key();
    const auto old = previous_cpu_.constFind(id);
    const auto usage = old == previous_cpu_.cend() ? -1 : cpuUsage(old.value(), iter.value());
    if (id == -1) {
      aggregate = usage;
    } else {
      cores.append(QVariantMap{{"id", id}, {"usage", usage}});
    }
  }
  previous_cpu_ = cpu;
  current_ = parseMemory(reader_("/proc/meminfo"));
  current_.insert("cpu", aggregate);
  current_.insert("cores", cores);
  const auto used = current_.value("memoryUsed").toLongLong();
  const auto time = clock_.elapsed();
  while (!history_.isEmpty() && history_.front().toMap().value("time").toLongLong() < time - kHistoryMs) {
    history_.removeFirst();
  }
  history_.append(
      QVariantMap{{"time", time},
                  {"gap", gap_},
                  {"cpu", aggregate},
                  {"memory", used < 0 ? -1.0 : 100.0 * double(used) / current_.value("memoryTotal").toDouble()}});
  gap_ = false;
  Q_EMIT sampled();
}

QVariantList ResourceMonitorService::selectMounts(const QByteArray& data, const QString& home,
                                                  const QStringList& extras) {
  static const QSet<QByteArray> local_types{"bcachefs", "btrfs", "exfat", "ext2",     "ext3", "ext4", "f2fs", "jfs",
                                            "nilfs2",   "ntfs",  "ntfs3", "reiserfs", "vfat", "xfs",  "zfs"};
  struct Mount {
    QByteArray device;
    QByteArray type;
  };
  QMap<QString, Mount> mounts;
  for (const auto& line : data.split('\n')) {
    const auto fields = line.split(' ');
    const auto separator = fields.indexOf("-", 6);
    if (separator >= 6 && separator + 3 < fields.size()) {
      mounts.insert(mountPath(fields[4]), {fields[2], fields[separator + 1]});
    }
  }

  QVariantList rows;
  QSet<QString> seen;
  const auto add = [&](const QString& path, const QString& label, bool include_unavailable = false) {
    const auto mount = mounts.value(path);
    const bool eligible = local_types.contains(mount.type);
    if (seen.contains(path) || (!eligible && !include_unavailable)) {
      return;
    }
    seen.insert(path);
    rows.append(QVariantMap{{"label", label}, {"path", path}, {"type", mount.type}, {"eligible", eligible}});
  };
  add("/", tr("System"), true);

  QString home_mount = "/";
  for (auto iter = mounts.cbegin(); iter != mounts.cend(); ++iter) {
    if (iter.key().size() > home_mount.size() && containsPath(iter.key(), home)) {
      home_mount = iter.key();
    }
  }
  const auto root = mounts.value("/");
  const auto home_fs = mounts.value(home_mount);
  if (home_mount != "/" && (home_fs.device != root.device || home_fs.type != root.type)) {
    add(home_mount, tr("Home"));
  }
  for (const auto& entry : extras) {
    auto path = entry.trimmed();
    if (path.startsWith("~/")) {
      path.replace(0, 1, home);
    }
    if (QDir::isAbsolutePath(path)) {
      path = QDir::cleanPath(path);
      add(path, path.section('/', -1));
    }
  }
  return rows;
}

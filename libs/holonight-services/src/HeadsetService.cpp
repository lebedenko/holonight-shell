#include "HeadsetService.h"

#include <QJSEngine>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include <cmath>
#include <utility>

namespace {
const QString sidetone = "CAP_SIDETONE";
const QString inactive = "CAP_INACTIVE_TIME";
const QString preset = "CAP_EQUALIZER_PRESET";
const QString equalizer = "CAP_EQUALIZER";

QVariantMap parse(const QByteArray& bytes) {
  // Preset indices follow insertion order. QJsonObject sorts keys, so capture
  // the names before converting the parsed data to QVariant maps.
  QJSEngine engine;
  auto decode = engine.evaluate(R"((text) => {
    const result = JSON.parse(text);
    for (const device of result.devices || []) {
      if (device.equalizer_presets)
        device.equalizer_presets = Object.keys(device.equalizer_presets);
    }
    return result;
  })");
  const auto result = decode.call({QString::fromUtf8(bytes)});
  return result.isError() ? QVariantMap{} : result.toVariant().toMap();
}

QVariantMap limits(const QVariantMap& record, const QString& id) {
  auto eq = record.value("equalizer").toMap();
  if (eq.isEmpty() && id == "046d:0af7") return {{"bands", 5}, {"min", -12}, {"max", 12}, {"step", 1}, {"baseline", 0}};
  const int count = eq.value("bands").toInt();
  for (const auto* field : {"bands", "min", "max", "step"}) {
    bool valid = false;
    const double value = eq.value(field).toDouble(&valid);
    if (!valid || !std::isfinite(value)) return {};
  }
  if (count < 1 || count > 64 || count != eq.value("bands").toDouble() ||
      eq.value("min").toDouble() >= eq.value("max").toDouble() || eq.value("step").toDouble() <= 0)
    return {};
  return eq;
}

QString duration(int minutes) {
  if (minutes <= 0) return {};
  if (minutes < 60) return QObject::tr("%1 min").arg(minutes);
  auto text = QObject::tr("%1 h").arg(minutes / 60);
  if (minutes % 60) text += " " + QObject::tr("%1 min").arg(minutes % 60);
  return text;
}
}  // namespace

HeadsetService::HeadsetService(QObject* parent)
    : HeadsetService(QStandardPaths::findExecutable("headsetcontrol"), 5000, parent) {}

HeadsetService::HeadsetService(QString executable, int timeout_ms, QObject* parent)
    : QObject(parent), executable_(std::move(executable)) {
  if (executable_.isEmpty()) return;
  deadline_.setSingleShot(true);
  deadline_.setInterval(timeout_ms);
  connect(&deadline_, &QTimer::timeout, &process_, &QProcess::kill);
  connect(&process_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
    finish(deadline_.isActive() && status == QProcess::NormalExit && code == 0);
  });
  connect(&process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
    if (error == QProcess::FailedToStart) {
      poll_.stop();
      executable_.clear();
      finish(false);
    }
  });
  connect(&poll_, &QTimer::timeout, this, &HeadsetService::refresh);
  poll_.start(15000);
  refresh();
}

HeadsetService::~HeadsetService() {
  process_.disconnect(this);
  if (process_.state() != QProcess::NotRunning) {
    process_.kill();
    process_.waitForFinished();
  }
}

QVariantMap HeadsetService::selected() const {
  for (const auto& item : devices_) {
    auto device = item.toMap();
    if (device.value("id") == selected_id_) {
      device.insert("sent", sent_.value(selected_id_));
      return device;
    }
  }
  return {};
}

void HeadsetService::selectDevice(const QString& id) {
  if (writing() || id == selected_id_) return;
  for (const auto& device : devices_) {
    if (device.toMap().value("id") == id) {
      selected_id_ = id;
      error_.clear();
      emit devicesChanged();
      return;
    }
  }
}

void HeadsetService::refresh() {
  if (!busy_ && !executable_.isEmpty()) run({});
}

void HeadsetService::run(QStringList arguments) {
  busy_ = true;
  emit busyChanged();
  deadline_.start();
  process_.start(executable_, QStringList{"--timeout", "1500", "-o", "json"} + arguments);
}

void HeadsetService::finish(bool success) {
  deadline_.stop();
  const auto output = process_.readAllStandardOutput();
  process_.readAllStandardError();
  const auto result = success ? parse(output) : QVariantMap{};
  busy_ = false;
  if (writing() && queued_arguments_.isEmpty()) {
    const auto actions = result.value("actions").toList();
    const auto action = actions.value(0).toMap();
    if (actions.size() == 1 && action.value("status") == "success" &&
        action.value("capability") == pending_capability_ && action.value("device") == selected().value("name")) {
      auto& values = sent_[selected_id_];
      values.insert(pending_capability_, pending_value_);
      if (pending_capability_ == preset) values.remove(equalizer);
      if (pending_capability_ == equalizer) values.remove(preset);
      error_.clear();
    } else {
      error_ = tr("Could not apply headset setting.");
    }
    pending_capability_.clear();
    emit devicesChanged();
    emit writingChanged();
    refresh();
  } else {
    const auto records = result.value("devices").toList();
    bool failed = !result.value("devices").canConvert<QVariantList>();
    for (const auto& item : records) {
      const auto record = item.toMap();
      failed |=
          record.isEmpty() || record.value("errors").toMap().contains("battery") || record.value("status") == "error";
    }
    if (failed && !retry_ && !executable_.isEmpty()) {
      retry_ = true;
      refresh();
    } else {
      retry_ = false;
      const auto previous = selected();
      updateDevices(records);
      if (!queued_arguments_.isEmpty()) {
        // A user can commit while discovery is running. Never redirect that command
        // to a replacement device or apply it against changed capability limits.
        const auto current = selected();
        auto arguments = std::exchange(queued_arguments_, {});
        if (previous.value("id") == current.value("id") && previous.value("eq") == current.value("eq") &&
            previous.value("presets") == current.value("presets") &&
            previous.value("sidetone") == current.value("sidetone") &&
            previous.value("autoOff") == current.value("autoOff")) {
          run(arguments);
        } else {
          pending_capability_.clear();
          emit writingChanged();
        }
      }
    }
  }
  emit busyChanged();
}

void HeadsetService::updateDevices(const QVariantList& records) {
  QVariantList next;
  QSet<QString> ids;
  static const QRegularExpression hex("^0x([0-9a-f]{4})$");
  for (const auto& item : records) {
    const auto record = item.toMap();
    const auto battery = record.value("battery").toMap();
    const auto caps = record.value("capabilities").toStringList();
    const bool charging = battery.value("status") == "BATTERY_CHARGING";
    if (!caps.contains("CAP_BATTERY_STATUS") || (!charging && battery.value("status") != "BATTERY_AVAILABLE")) continue;
    const auto vendor = hex.match(record.value("id_vendor").toString().toLower()).captured(1);
    const auto product = hex.match(record.value("id_product").toString().toLower()).captured(1);
    const auto id = vendor + ":" + product;
    if (vendor.isEmpty() || product.isEmpty() || ids.contains(id)) continue;
    ids.insert(id);
    bool valid_level = false;
    const int level = battery.value("level").toInt(&valid_level);
    const auto time = duration(battery.value(charging ? "time_to_full_min" : "time_to_empty_min").toInt());
    const auto eq = caps.contains(equalizer) ? limits(record, id) : QVariantMap{};
    auto presets = record.value("equalizer_presets").toStringList();
    if (!caps.contains(preset) || presets.size() != record.value("equalizer_presets_count").toInt()) presets.clear();
    for (auto& name : presets) {
      for (int i = 0; i < name.size(); ++i)
        if (i == 0 || name[i - 1].isSpace()) name[i] = name[i].toUpper();
      if (name == "Moba") name = "MOBA";
    }
    QVariantMap reported;
    const auto mic = record.value("sidetone").toMap();
    if (mic.contains("level")) reported.insert(sidetone, mic.value("level"));
    if (record.contains("inactive_time")) reported.insert(inactive, record.value("inactive_time"));
    if (record.contains("equalizer_preset")) reported.insert(preset, record.value("equalizer_preset"));
    if (eq.contains("values")) reported.insert(equalizer, eq.value("values"));
    next.append(QVariantMap{{"id", id},
                            {"name", record.value("device", id)},
                            {"charging", charging},
                            {"level", valid_level && level >= 0 && level <= 100 ? level : -1},
                            {"time", time},
                            {"sidetone", caps.contains(sidetone)},
                            {"autoOff", caps.contains(inactive)},
                            {"presets", presets},
                            {"eq", eq},
                            {"reported", reported}});
  }
  if (next == devices_) return;
  devices_ = next;
  for (const auto& id : sent_.keys())
    if (!ids.contains(id)) sent_.remove(id);
  if (!ids.contains(selected_id_)) {
    selected_id_ = devices_.value(0).toMap().value("id").toString();
    error_.clear();
  }
  emit devicesChanged();
}

void HeadsetService::write(const QString& capability, const QString& option, const QVariant& value,
                           const QString& argument) {
  if (writing() || selected_id_.isEmpty() || executable_.isEmpty()) return;
  pending_capability_ = capability;
  pending_value_ = value;
  const QStringList arguments{"-d", selected_id_, option, argument};
  if (busy_) {
    queued_arguments_ = arguments;
  } else {
    run(arguments);
  }
  emit writingChanged();
}

void HeadsetService::setSidetone(int level) {
  if (selected().value("sidetone").toBool() && level >= 0 && level <= 128)
    write(sidetone, "-s", level, QString::number(level));
}

void HeadsetService::setAutoOff(int minutes) {
  if (selected().value("autoOff").toBool() && minutes >= 0 && minutes <= 90)
    write(inactive, "-i", minutes, QString::number(minutes));
}

void HeadsetService::setPreset(int index) {
  if (index >= 0 && index < selected().value("presets").toStringList().size())
    write(preset, "-p", index, QString::number(index));
}

void HeadsetService::setEqualizer(const QVariantList& bands) {
  const auto eq = selected().value("eq").toMap();
  if (eq.isEmpty() || bands.size() != eq.value("bands").toInt()) return;
  QStringList args;
  const double min = eq.value("min").toDouble();
  for (const auto& band : bands) {
    bool ok = false;
    const auto value = band.toDouble(&ok);
    const auto steps = (value - min) / eq.value("step").toDouble();
    if (!ok || !std::isfinite(value) || value < min || value > eq.value("max").toDouble() ||
        std::abs(steps - std::round(steps)) > 1e-6)
      return;
    args.append(QString::number(value));
  }
  write(equalizer, "-e", bands, args.join(','));
}

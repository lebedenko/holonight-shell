#include "LabwcConfigWatcher.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

LabwcConfigWatcher::LabwcConfigWatcher(QObject* parent)
    : QObject(parent),
      directory_(qEnvironmentVariable("HOLONIGHT_LABWC_CONFIG_DIR")),
      appearance_(qEnvironmentVariable(
          "HOLONIGHT_APPEARANCE_FILE",
          QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/holonight/appearance.toml")),
      native_digest_(nativeDigest()) {
  debounce_.setSingleShot(true);
  debounce_.setInterval(180);
  auto schedule = [this] { debounce_.start(); };
  connect(&watcher_, &QFileSystemWatcher::fileChanged, this, schedule);
  connect(&watcher_, &QFileSystemWatcher::directoryChanged, this, schedule);
  connect(&debounce_, &QTimer::timeout, this, &LabwcConfigWatcher::reconcile);
  connect(&adapter_, &QProcess::errorOccurred, this,
          [this] { qWarning() << "labwc appearance adapter:" << adapter_.errorString(); });
  connect(&adapter_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
    const auto result = QJsonDocument::fromJson(adapter_.readAllStandardOutput()).object();
    if (code == 0 && status == QProcess::NormalExit && result["success"].toBool()) {
      native_digest_ = pending_digest_;
    } else {
      qWarning() << "Failed to reconcile labwc configuration in" << directory_ << adapter_.readAllStandardError();
    }
    for (const auto item : result["outputs"].toArray()) {
      const auto output = item.toObject();
      if (!output["diagnostic"].toString().isEmpty()) qWarning().noquote() << output["diagnostic"].toString();
    }
  });
  reconcile();
}

void LabwcConfigWatcher::watch(const QString& path) {
  QFileInfo file(path);
  if (file.isFile() && !watcher_.files().contains(path)) watcher_.addPath(path);
  auto directory = file.absoluteDir();
  while (!directory.exists() && !directory.isRoot()) directory = QFileInfo(directory.path()).absoluteDir();
  if (!watcher_.directories().contains(directory.path())) watcher_.addPath(directory.path());
}

QByteArray LabwcConfigWatcher::nativeDigest() const {
  QCryptographicHash digest(QCryptographicHash::Sha256);
  for (const auto& name : {"/menu.xml", "/themerc-override"}) {
    QFile file(directory_ + name);
    if (file.open(QIODevice::ReadOnly)) {
      digest.addData(name);
      digest.addData(&file);
    }
  }
  return digest.result();
}

void LabwcConfigWatcher::reconcile() {
  if (adapter_.state() != QProcess::NotRunning) {
    debounce_.start();
    return;
  }
  for (const auto& name : {"/rc.xml", "/menu.xml", "/themerc-override"}) watch(directory_ + name);
  watch(appearance_);
  const auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/holonight/";
  watch(config + "shortcuts.toml");
  watch(config + "keyboard.ini");
  pending_digest_ = nativeDigest();
  QStringList args{"labwc-render", "--appearance", appearance_, "--json"};
  if (native_digest_ != pending_digest_) args << "--reload-native";
  adapter_.start("holonight-appearance-adapter", args);
}

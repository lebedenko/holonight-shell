// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Andrii L <lebeden@gmail.com>
#include "ApplicationLaunchService.h"
#include "MimeService.h"
#include "launcher/DesktopEntryScanner.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>

#include <holonight/config/path.h>
#include <holonight/config/shortcuts.h>
#include <holonight_system/compositor/KeyboardShortcuts.h>
#include <unistd.h>

namespace {
using HoloNight::Config::ShortcutProfile;

int failure(const QString& message) {
  qWarning().noquote() << message;
  return 1;
}

int applications() {
  QJsonArray entries;
  for (const auto& entry : DesktopEntryScanner().scan()) {
    entries.append(QJsonObject{{"id", QFileInfo(entry.desktop_file).fileName()}, {"name", entry.name}});
  }
  QTextStream(stdout) << QJsonDocument(entries).toJson(QJsonDocument::Compact) << '\n';
  return 0;
}

int terminal(QCoreApplication& app) {
  ApplicationLaunchService service;
  MimeService::queryDefaultTerminal([&](const QString& desktop) {
    const auto done = [](const QString&, const QString& error) {
      QCoreApplication::exit(error.isEmpty() ? 0 : failure(error));
    };
    if (!desktop.isEmpty()) {
      for (const auto& entry : DesktopEntryScanner().scanForDefaultApps()) {
        if (QFileInfo(entry.desktop_file).fileName() != desktop) continue;
        const auto command = commandForDesktopEntry(entry);
        if (!command.isValid() || QStandardPaths::findExecutable(command.program).isEmpty()) break;
        service.launchDesktop(entry, {}, &app, done);
        return;
      }
    }
    for (const auto& candidate :
         {qEnvironmentVariable("TERMINAL").trimmed(), QStringLiteral("lab-sensible-terminal")}) {
      if (candidate.isEmpty()) continue;
      LauncherCommand command;
      command.program = QStandardPaths::findExecutable(candidate);
      if (!command.isValid()) continue;
      service.launch(std::move(command), &app, done);
      return;
    }
    QCoreApplication::exit(failure("No terminal emulator is available"));
  });
  return QCoreApplication::exec();
}

int dispatch(QCoreApplication& app, const ShortcutProfile& profile, const std::string& id) {
  const auto binding = profile.bindings.find(id);
  if (!profile.enabled || binding == profile.bindings.end() || binding->second.empty())
    return failure("No active shortcut for this action");

  ApplicationLaunchService service;
  const auto done = [](const QString&, const QString& error) {
    QCoreApplication::exit(error.isEmpty() ? 0 : failure(error));
  };
  if (const auto command = profile.commands.find(id); command != profile.commands.end()) {
    QStringList argv;
    for (const auto& part : command->second) argv.append(QString::fromStdString(part));
    LauncherCommand request;
    request.program = argv.takeFirst();
    request.arguments = std::move(argv);
    service.launch(std::move(request), &app, done);
    return QCoreApplication::exec();
  }
  if (const auto desktop = profile.applications.find(id); desktop != profile.applications.end()) {
    for (const auto& entry : DesktopEntryScanner().scan()) {
      if (QFileInfo(entry.desktop_file).fileName() != QString::fromStdString(desktop->second)) continue;
      service.launchDesktop(entry, {}, &app, done);
      return QCoreApplication::exec();
    }
    return failure("Shortcut application is unavailable");
  }
  return failure("Expected an application or custom command");
}

QJsonDocument query(const QString& program, const QStringList& arguments, int timeout = 3000) {
  QProcess process;
  process.setProcessChannelMode(QProcess::ForwardedErrorChannel);
  process.start(program, arguments);
  if (!process.waitForFinished(timeout) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
    return {};
  return QJsonDocument::fromJson(process.readAllStandardOutput());
}

constexpr int pending = 2;

int applyLabwc(const QDir& runtime) {
  if (qEnvironmentVariable("HOLONIGHT_LABWC_EFFECTIVE_CONFIG") != runtime.filePath("rc.xml")) return pending;
  const auto appearance = HoloNight::Config::resolveAppearancePath();
  if (!appearance) return failure("Cannot resolve appearance path");
  const QString adapter = "holonight-appearance-adapter";
  const auto capabilities = query(adapter, {"capabilities", "--json"}).object();
  if (!capabilities["capabilities"].toArray().contains("labwc-shortcuts"))
    return failure("Managed shortcuts require an updated labwc appearance adapter");
  const auto result = query(adapter,
                            {"labwc-render", "--appearance", QString::fromStdString(appearance.value->string()),
                             "--json", "--require-reload"},
                            15000);
  return result.object()["success"].toBool() ? 0 : failure("Could not apply the labwc shortcut profile");
}

std::optional<QString> readSource(const QString& path) {
  QFile file(path);
  if (!QDir::isAbsolutePath(path) || !QFileInfo(file).isFile() || !file.open(QFile::ReadOnly)) return {};
  const auto bytes = file.readAll();
  if (file.error() != QFile::NoError) return {};
  return QString::fromUtf8(bytes);
}

int project(const QString& session, const ShortcutProfile& profile, QString path, bool live) {
  if (live) {
    const QDir runtime(qEnvironmentVariable("HOLONIGHT_SESSION_RUN_DIR"));
    const QFileInfo info(runtime.path());
    if (!runtime.isAbsolute() || !info.isDir() || info.isSymLink() || info.ownerId() != getuid() ||
        !QFileInfo(runtime.filePath("finalized")).isFile())
      return pending;
    if (session == "labwc" || session == "desktop") return applyLabwc(runtime);
    const auto marker = readSource(runtime.filePath("shortcuts.native"));
    if (!marker) return pending;
    path = *marker;
    if (session == "hyprland" && path != ":bundled:") {
      const auto wrapper = readSource(runtime.filePath("hyprland.lua"));
      if (!wrapper || !wrapper->contains("\n-- HoloNight personal shortcuts v2\n")) return pending;
    }
  }
  if (session != "sway" && session != "hyprland") return failure("Unknown shortcut backend");
  QString fragment;
  if (profile.enabled) {
    QString source = ":bundled:";
    if (path != source) {
      const auto native = readSource(path);
      if (!native) return failure("Cannot read the selected compositor configuration");
      source = *native;
    }
    QList<KeyboardShortcuts::Binding> bindings;
    for (const auto& [id, keys] : profile.bindings) {
      const auto action = QString::fromStdString(id);
      if (keys.empty()) bindings.append({action, {}, false});
      for (const auto& key : keys)
        bindings.append({action, QString::fromStdString(key), profile.approved.contains(key)});
    }
    if (session == "hyprland" && path != ":bundled:") {
      fragment = KeyboardShortcuts::renderPersonalHyprland(bindings);
    } else {
      const auto projection = KeyboardShortcuts::render(session, bindings, source);
      fragment = projection.fragment;
      for (auto [key, reason] : projection.conflicts.asKeyValueRange())
        qWarning().noquote() << "Inactive shortcut" << key << reason;
      if (!projection.complete) qWarning("Native shortcut inspection is incomplete");
    }
  }
  if (!live) {
    QTextStream(stdout) << fragment;
    return 0;
  }
  QString error;
  return KeyboardShortcuts::apply(session, fragment, &error) ? 0 : failure(error);
}
}  // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  const auto args = QCoreApplication::arguments();
  if (args.size() == 2 && args[1] == "terminal") return terminal(app);
  if (args.size() == 2 && args[1] == "applications") return applications();
  const auto profile = HoloNight::Config::readShortcuts();
  if (!profile) return failure("Cannot read shortcut profile");
  if (args.size() == 3 && args[1] == "dispatch") return dispatch(app, *profile.value, args[2].toStdString());
  if (args.size() == 3 && args[1] == "apply") return project(args[2], *profile.value, {}, true);
  if (args.size() == 4 && args[1] == "render") return project(args[2], *profile.value, args[3], false);
  return failure("Expected terminal, applications, dispatch ACTION, apply SESSION or render SESSION SOURCE");
}

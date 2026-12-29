#include "Logger.h"
#include "QuickControlsRuntime.h"
#include "app/ControlServer.h"
#include "app/ShellApplication.h"
#include "version.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QLocalSocket>

#include <print>

namespace {
// Qt application entry points require the traditional argc/argv pair.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays)
int sendControlCommand(int argc, char* argv[], const QByteArray& command) {
  QCoreApplication app(argc, argv);
  QLocalSocket socket;
  socket.connectToServer(ControlServer::socketPath(), QIODevice::WriteOnly);
  if (!socket.waitForConnected(500)) {
    qWarning("holonight-shell: failed to connect to running shell control socket");
    return 1;
  }
  socket.write(command);
  socket.flush();
  socket.waitForBytesWritten(500);
  socket.disconnectFromServer();
  return 0;
}
}  // namespace

// NOLINTNEXTLINE(cppcoreguidelines-avoid-c-arrays,modernize-avoid-c-arrays)
int main(int argc, char* argv[]) {
  // Parse help and version before initializing the full log system to keep outputs simple
  for (int index = 1; index < argc; ++index) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    const QString arg = QString::fromLocal8Bit(argv[index]);
    if (arg == QStringLiteral("--help") || arg == QStringLiteral("-h")) {
      std::println(stdout, "Usage: holonight-shell [options]");
      std::println(stdout, "Options:");
      std::println(stdout, "  -h, --help             Show this help message");
      std::println(stdout, "  -V, --version          Show version information");
      std::println(stdout, "  --toggle-workspace-overview Toggle the workspace overview");
      std::println(stdout, "  --toggle-window-overview Toggle the window overview");
      std::println(stdout, "  --open-sidebar [tab-id] Open the sidebar on the requested tab");
      std::println(stdout, "  --toggle-clipboard     Toggle Clipboard mode in the launcher");
      std::println(stdout, "  --toggle-launcher      Toggle the desktop launcher popup");
      std::println(stdout, "  -v, --verbose          Show info and warning logs on terminal");
      std::println(stdout, "  -d, --debug            Show all logs (including debug) on terminal");
      std::println(stdout, "  --log-level=<level>    Set terminal log level (debug, info, warning, critical, fatal)");
      std::println(stdout, "  --log-file=<path>      Write logs to the specified file");
      std::println(stdout, "  --no-log-file          Disable logging to file");
      return 0;
    }
  }

  // Initialize the logging system early
  holonight::logger::initialize(argc, argv);

  for (int index = 1; index < argc; ++index) {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    const QString arg = QString::fromLocal8Bit(argv[index]);
    if (arg == QStringLiteral("--open-sidebar")) {
      QByteArray command("sidebar:open:");
      if (index + 1 < argc) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        const QString tab_id = QString::fromLocal8Bit(argv[index + 1]);
        if (!tab_id.startsWith(QLatin1Char('-'))) {
          command += tab_id.toUtf8();
        }
      }
      const int result = sendControlCommand(argc, argv, command);
      holonight::logger::shutdown();
      return result;
    }
    if (arg == QStringLiteral("--toggle-window-overview") || arg == QStringLiteral("--toggle-workspace-overview") ||
        arg == QStringLiteral("--toggle-launcher") || arg == QStringLiteral("--toggle-clipboard")) {
      const int result = sendControlCommand(argc, argv, arg.sliced(2).toLatin1());
      holonight::logger::shutdown();
      return result;
    }
    if (arg == QStringLiteral("--version") || arg == QStringLiteral("-V")) {
      std::println(stdout, "holonight-shell {}", holonight::shellVersion);
      holonight::logger::shutdown();
      return 0;
    }
  }

  QGuiApplication::setDesktopFileName(QStringLiteral("org.holonight.Shell"));
  QGuiApplication app(argc, argv);
  app.setProperty("holonightDeferredIcons", true);
  QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/HolonightShell/holonight-shell.svg")));
  ShellApplication shell(&app);
  holonight::configureQuickControls();
  shell.registerQmlTypes();
  shell.startServices();
  shell.startShell();

  int result = QGuiApplication::exec();
  holonight::logger::shutdown();
  return result;
}

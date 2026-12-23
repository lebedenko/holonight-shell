#include "IntegrationLoader.h"
#include "NumberedWorkspaceProvider.h"
#include "OverviewThumbnails.h"
#include "WindowCatalog.h"
#include "WorkspaceLayoutProvider.h"
#include "WorkspaceWindowMover.h"
#include "WorkspaceWindowPlacer.h"

#include <QFile>
#include <QGuiApplication>
#include <QPainter>
#include <QProcess>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QRasterWindow>
#include <QScreen>
#include <QStandardPaths>
#include <QTest>
#include <QTimer>

#include <algorithm>
#include <array>
#include <print>

class SmokeWindow final : public QRasterWindow {
 public:
  QColor color{Qt::blue};

 protected:
  void paintEvent([[maybe_unused]] QPaintEvent* event) override {
    QPainter painter(this);
    painter.fillRect(QRect(QPoint(), size()), color);
  }
};

const CompositorWindow* findWindow(const CompositorSnapshot& snapshot) {
  const CompositorWindow* target = nullptr;
  for (const auto& window : snapshot.windows) {
    if (window.title == "labwc-smoke-renamed") {
      target = &window;
    }
  }
  return target;
}

class WorkspaceSmoke {
 public:
  WorkspaceSmoke(QGuiApplication& application, IntegrationLoader& integration, CompositorBackend* compositor)
      : app_(&application), loader_(&integration), backend_(compositor) {
    first_.setTitle("labwc-smoke-first");
    second_.setTitle("labwc-smoke-second");
    first_.resize(320, 200);
    second_.resize(320, 200);
  }
  void advance(const CompositorSnapshot& snapshot) {
    if (workspace_passed_) {
      advanceWindows(snapshot);
      return;
    }
    advanceWorkspaces(snapshot);
  }

 private:
  void request(WindowCommand operation) {
    if (backend_->requestWindowCommand(command_id_, operation) != WindowCommandResult::Accepted) {
      QCoreApplication::exit(9);
    }
  }
  void advanceWindows(const CompositorSnapshot& snapshot) {
    if (!snapshot.capabilities.active_window) {
      return;
    }
    if (snapshot.workspaces.size() != 2) {
      QCoreApplication::exit(8);
      return;
    }
    QString title;
    for (const auto& window : snapshot.active_windows) {
      title = window.title;
    }
    if (window_stage_ == 0 && title == "labwc-smoke-first") {
      window_stage_ = -1;
      enumeration_backend_ = loader_->createCompositor();
      QObject::connect(enumeration_backend_.get(), &CompositorBackend::snapshotReady, app_,
                       [&](const CompositorSnapshot& initial) {
                         if (window_stage_ != -1 || !initial.capabilities.active_window) {
                           return;
                         }
                         for (const auto& window : initial.active_windows) {
                           if (window.title == "labwc-smoke-first" && !window.app_id.isEmpty()) {
                             window_stage_ = 1;
                             second_.show();
                             break;
                           }
                         }
                       });
      enumeration_backend_->start();
    } else if (window_stage_ == 1 && title == "labwc-smoke-second") {
      window_stage_ = 2;
      second_.setTitle("labwc-smoke-renamed");
    } else if (window_stage_ >= 2) {
      advanceCommands(snapshot);
    }
  }
  void advanceCommands(const CompositorSnapshot& snapshot) {
    const auto* target = findWindow(snapshot);
    if (window_stage_ == 2 && (target != nullptr)) {
      if (snapshot.windows.size() != 2 || !snapshot.capabilities.window_listing) {
        QCoreApplication::exit(10);
        return;
      }
      command_id_ = target->id;
      window_stage_ = 3;
      request(WindowCommand::Minimize);
    } else if (window_stage_ == 3 && (target != nullptr) && target->minimized) {
      window_stage_ = 4;
      request(WindowCommand::Restore);
      request(WindowCommand::Activate);
    } else if (window_stage_ == 4 && (target != nullptr) && !target->minimized && target->activated) {
      window_stage_ = 5;
      request(WindowCommand::Maximize);
    } else if (window_stage_ == 5 && (target != nullptr) && target->maximized) {
      window_stage_ = 6;
      request(WindowCommand::Unmaximize);
    } else if (window_stage_ == 6 && (target != nullptr) && !target->maximized) {
      window_stage_ = 7;
      request(WindowCommand::Fullscreen);
    } else if (window_stage_ == 7 && (target != nullptr) && target->fullscreen) {
      window_stage_ = 8;
      request(WindowCommand::Unfullscreen);
    } else if (window_stage_ == 8 && (target != nullptr) && !target->fullscreen) {
      window_stage_ = 9;
      request(WindowCommand::Close);
    } else if (window_stage_ == 9 && (target == nullptr) && snapshot.windows.size() == 1) {
      if (backend_->requestWindowCommand(command_id_, WindowCommand::Close) != WindowCommandResult::InvalidWindow) {
        QCoreApplication::exit(11);
        return;
      }
      window_stage_ = 10;
      first_.close();
    } else if (window_stage_ == 10 && snapshot.windows.isEmpty()) {
      std::println("labwc windows: inventory, minimize, maximize, fullscreen, activation, close and stale IDs passed");
      QCoreApplication::exit(0);
    }
  }
  void advanceWorkspaces(const CompositorSnapshot& snapshot) {
    if (!snapshot.connected || !snapshot.capabilities.workspace_activation) {
      return;
    }
    if (snapshot.workspaces.size() != 2) {
      QCoreApplication::exit(5);
      return;
    }
    if (destination_.isEmpty()) {
      QStringList names;
      for (const auto& workspace : snapshot.workspaces) {
        names.append(workspace.display_name);
        if (!workspace.active && workspace.can_activate) {
          destination_ = workspace.id;
        }
      }
      names.sort();
      if (names != QStringList{"code", "web"} || destination_.isEmpty()) {
        QCoreApplication::exit(6);
        return;
      }
      QTimer::singleShot(0, app_, [&] { backend_->activateWorkspace(destination_); });
    } else {
      for (const auto& workspace : snapshot.workspaces) {
        if (workspace.id == destination_ && workspace.active) {
          std::println("labwc plugin: real workspace listing, activation and isolation passed");
          workspace_passed_ = true;
          first_.show();
        }
      }
    }
  }
  QGuiApplication* app_;
  IntegrationLoader* loader_;
  CompositorBackend* backend_;
  std::unique_ptr<CompositorBackend> enumeration_backend_;
  QString destination_;
  SmokeWindow first_;
  SmokeWindow second_;
  int window_stage_ = 0;
  bool workspace_passed_ = false;
  QString command_id_;
};

int runHold(QGuiApplication& app) {
  SmokeWindow first;
  SmokeWindow second;
  second.color = Qt::red;
  first.setTitle("labwc-taskbar-first");
  second.setTitle("labwc-taskbar-second");
  first.resize(320, 200);
  second.resize(320, 200);
  IntegrationLoader observer_loader;
  auto observer = observer_loader.createCompositor();
  QObject::connect(observer.get(), &CompositorBackend::snapshotReady, &app, [](const CompositorSnapshot& snapshot) {
    for (const auto& window : snapshot.windows) {
      if (!window.activated) {
        continue;
      }
      QFile marker(qEnvironmentVariable("XDG_RUNTIME_DIR") + QStringLiteral("/labwc-smoke-activated"));
      if (marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        marker.write(window.title.toUtf8());
      }
    }
  });
  const auto record_screens = [] {
    const auto runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    QFile count(runtime + QStringLiteral("/labwc-smoke-screen-count"));
    if (count.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      count.write(QByteArray::number(QGuiApplication::screens().size()));
    }
    QFile primary(runtime + QStringLiteral("/labwc-smoke-primary-output"));
    if (primary.open(QIODevice::WriteOnly | QIODevice::Truncate) && QGuiApplication::primaryScreen()) {
      primary.write(QGuiApplication::primaryScreen()->name().toUtf8());
    }
  };
  record_screens();
  QObject::connect(&app, &QGuiApplication::screenRemoved, &app,
                   [&](QScreen*) { QTimer::singleShot(0, &app, record_screens); });
  observer->start();
  first.show();
  if (QGuiApplication::screens().size() > 1) {
    second.setScreen(QGuiApplication::screens().last());
    second.showFullScreen();
  } else {
    {
      second.show();
    }
  }
  return QGuiApplication::exec();
}

// Only run inside the disposable compositor started by labwc-runtime-smoke.sh.
int runMembership(IntegrationLoader& loader) {
  const auto home = qEnvironmentVariable("HOME");
  if (!home.startsWith("/tmp/uqc102-tests-") || qEnvironmentVariable("WLR_BACKENDS") != "headless") {
    return 20;
  }
  enum class Access { Full, NoCapture, NoManagement };
  const auto configure = [&](const QString& names, Access access = Access::Full) {
    QFile file(home + "/labwc/rc.xml");
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
      return false;
    }
    QString permissions;
    if (access != Access::Full) {
      permissions = "<privilegedInterfaces><allow>ext_workspace_manager_v1</allow>";
      if (access == Access::NoCapture) {
        permissions += "<allow>zwlr_foreign_toplevel_manager_v1</allow>";
      }
      permissions += "</privilegedInterfaces>";
    }
    file.write(QString(R"(<labwc_config><desktops><names><name>%1</name></names></desktops>
      %2<keyboard>
      <keybind key="W-m"><action name="SendToDesktop" to="3"/></keybind>
      <keybind key="W-e"><action name="ToggleSnapToEdge" direction="left"/></keybind>
      <keybind key="W-b"><action name="ToggleAlwaysOnBottom"/></keybind>
      <keybind key="W-t"><action name="ToggleAlwaysOnTop"/></keybind>
      <keybind key="W-l"><action name="Lower"/></keybind>
      <keybind key="W-r"><action name="Raise"/></keybind>
      <keybind key="W-p"><action name="ToggleOmnipresent"/></keybind>
      </keyboard></labwc_config>)")
                   .arg(names.split(',').join("</name><name>"))
                   .arg(permissions)
                   .toUtf8());
    file.close();
    return QProcess::execute("labwc", {"--reconfigure"}) == 0;
  };
  const auto key = [](const QString& name) {
    return QProcess::execute("wtype", {"-s", "300", "-M", "logo", "-k", name, "-m", "logo"}) == 0;
  };
  CompositorSnapshot state;
  auto backend = loader.createCompositor();
  QObject::connect(backend.get(), &CompositorBackend::snapshotReady, [&](CompositorSnapshot snapshot) {
    std::ranges::sort(snapshot.workspaces, {}, &CompositorWorkspace::stable_order);
    state = std::move(snapshot);
  });
  backend->start();
  const auto occupied = [&](const QString& bits) {
    if (!state.capabilities.window_workspace_membership || state.capabilities.occupancy ||
        state.workspaces.size() != bits.size()) {
      return false;
    }
    for (qsizetype i = 0; i < bits.size(); ++i) {
      if (state.workspaces[i].occupied != (bits[i] == '1')) {
        return false;
      }
    }
    return true;
  };
  if (!configure("one,two,three,four") || !QTest::qWaitFor([&] { return occupied("0000"); })) {
    return 21;
  }
  const auto first = state.workspaces.first().id;
  const auto third = state.workspaces[2].id;
  backend->activateWorkspace(first);
  if (!QTest::qWaitFor([&] { return state.workspaces.first().active; })) {
    return 22;
  }
  SmokeWindow left;
  SmokeWindow right;
  right.color = Qt::red;
  for (auto* window : {&left, &right}) {
    window->setTitle("identical");
    window->resize(300, 200);
    window->show();
    if (!QTest::qWaitFor([&] { return occupied("1000") && state.windows.size() == (window == &left ? 1 : 2); })) {
      return 23;
    }
  }
  const auto active = std::ranges::find(state.windows, true, &CompositorWindow::activated);
  if (active == state.windows.end()) {
    return 24;
  }
  const auto moved = active->id;
  auto* spatial = qobject_cast<WorkspaceLayoutProvider*>(backend.get());
  if (!spatial || !spatial->workspaceLayout().outputs.isEmpty()) {
    return 51;
  }
  spatial->setLayoutSubscribed(true);
  const auto stacked = [&](bool raised) {
    return QTest::qWaitFor([&] {
      const auto layout = spatial->workspaceLayout();
      return layout.outputs.size() == QGuiApplication::screens().size() && layout.windows.size() == 2 &&
             layout.windows.at(raised ? 1 : 0).window_id == moved;
    });
  };
  if (!stacked(true) || !key("l") || !stacked(false) || !key("r") || !stacked(true) || !key("b") || !stacked(false) ||
      !key("t") || !stacked(true) || !key("t")) {
    return 52;
  }
  if (!key("e") || !QTest::qWaitFor([&] { return right.width() > 300 && right.height() > 200; }) || !key("e") ||
      !QTest::qWaitFor([&] { return right.size() == QSize(300, 200); })) {
    return 53;
  }
  SmokeWindow dialog;
  dialog.setTransientParent(&right);
  dialog.setModality(Qt::WindowModal);
  dialog.setTitle("modal");
  dialog.resize(180, 120);
  dialog.show();
  if (!QTest::qWaitFor([&] {
        const auto layout = spatial->workspaceLayout();
        return layout.windows.size() == 3 && layout.windows.last().rect.size() == dialog.size() &&
               layout.windows.at(1).window_id == moved;
      })) {
    return 54;
  }
  dialog.close();
  if (!stacked(true) || !QTest::qWaitFor([&] { return right.isActive(); })) {
    return 55;
  }
  const auto assigned = [&](const std::optional<QString>& id) {
    const auto it = std::ranges::find(state.windows, moved, &CompositorWindow::id);
    return it != state.windows.end() && it->workspace_id == id;
  };
  if (!key("m") || !QTest::qWaitFor([&] { return occupied("1010") && assigned(third); })) {
    return 25;
  }
  WindowCatalog catalog;
  OverviewThumbnails previews;
  QQmlEngine engine;
  previews.decorateEngine(engine);
  const auto sync = [&] {
    catalog.replace(state.windows);
    previews.reconcile(OverviewThumbnails::Backend::ForeignIdentifier, [&](const QString& id) {
      const auto* window = catalog.find(id);
      return window && window->workspace_id ? catalog.captureIdentifier(id) : QString{};
    });
  };
  sync();
  if (!QTest::qWaitFor([&] { return previews.active(); })) {
    return 31;
  }
  const auto other = state.windows.first().id == moved ? state.windows.last().id : state.windows.first().id;
  previews.setWindows({moved, other});
  const auto image = [&](const QString& id) {
    const auto url = previews.frameUrl(id, previews.revision());
    if (url.isEmpty()) {
      return QImage{};
    }
    auto* provider = static_cast<QQuickImageProvider*>(engine.imageProvider(url.host()));
    return provider->requestImage(url.path().mid(1), nullptr, {});
  };
  const auto matches = [&](const QString& id, QColor color) {
    const auto frame = image(id);
    return !frame.isNull() && frame.pixelColor(frame.rect().center()) == color;
  };
  if (!QTest::qWaitFor([&] { return matches(other, Qt::blue) && matches(moved, Qt::red); })) {
    qWarning() << "Initial frames" << image(other).size() << image(moved).size();
    return 32;
  }
  auto* mover = qobject_cast<WorkspaceWindowMover*>(backend.get());
  const auto second = state.workspaces[1].id;
  if (!mover || !mover->workspaceMovesAvailable() || mover->requestWorkspaceMove(moved, first, second) ||
      mover->requestWorkspaceMove(moved, third, third) || mover->requestWorkspaceMove("missing", third, first)) {
    return 45;
  }
  auto* placer = qobject_cast<WorkspaceWindowPlacer*>(backend.get());
  if (!placer || placer->placementCapabilities().outputs.size() != 2) {
    return 61;
  }
  quint32 completed = 0;
  quint32 refused = 0;
  QObject::connect(&placer->placementEvents, &WorkspacePlacementEvents::finished, &engine,
                   [&](quint32 serial, bool success) { (success ? completed : refused) = serial; });
  const auto place = [&](const QString& from, const QString& to, int index, int offset) {
    const auto caps = placer->placementCapabilities();
    const auto output = caps.outputs.at(index);
    const auto point = output.usable.topLeft().toPoint() + QPoint(offset, 110);
    const auto serial = placer->requestPlacement(moved, from, to, output.id, caps.topology, point);
    return serial && QTest::qWaitFor([&] {
             return completed == serial && assigned(to) && state.workspaces[2].active &&
                    std::ranges::any_of(spatial->workspaceLayout().windows, [&](const auto& entry) {
                      return entry.window_id == moved && entry.workspace_id == to && entry.rect.topLeft() == point;
                    });
           });
  };
  if (!place(third, third, 0, 100) || !place(third, third, 0, 150) || !place(third, third, 1, 120) ||
      !place(third, second, 1, 140) || !place(second, third, 0, 160)) {
    return 62;
  }
  const auto caps = placer->placementCapabilities();
  const auto invalid =
      placer->requestPlacement(moved, third, second, caps.outputs.first().id, caps.topology, {-100000, -100000});
  if (!invalid || !QTest::qWaitFor([&] { return refused == invalid && assigned(third); }) ||
      placer->requestPlacement(moved, third, first, caps.outputs.first().id, caps.topology + 1, {})) {
    return 63;
  }
  const auto waitPolicy = [&](PlacementPolicy policy) {
    return QTest::qWaitFor([&] { return placer->placementCapabilities().policies.value(moved) == policy; });
  };
  const auto transfer = [&](PlacementPolicy policy) {
    if (!waitPolicy(policy)) {
      return false;
    }
    for (int index : {1, 0}) {
      const auto current = placer->placementCapabilities();
      const auto output = current.outputs.at(index);
      const auto tile = current.tile_targets.value(moved).value(output.id);
      const auto serial =
          placer->requestPlacement(moved, third, third, output.id, current.topology, output.usable.topLeft().toPoint());
      if (!serial || !QTest::qWaitFor([&] {
            return completed == serial && placer->placementCapabilities().policies.value(moved) == policy &&
                   std::ranges::any_of(spatial->workspaceLayout().windows, [&](const auto& entry) {
                     return entry.window_id == moved && output.usable.contains(entry.rect.center()) &&
                            (policy != PlacementPolicy::Tiled || entry.rect == tile);
                   });
          })) {
        return false;
      }
    }
    return true;
  };
  const auto command = [&](WindowCommand action) {
    return backend->requestWindowCommand(moved, action) == WindowCommandResult::Accepted;
  };
  if (!command(WindowCommand::Activate) || !QTest::qWaitFor([&] { return right.isActive(); }) || !key("e") ||
      !transfer(PlacementPolicy::Tiled) || !key("e") || !waitPolicy(PlacementPolicy::Floating) ||
      !command(WindowCommand::Maximize) || !transfer(PlacementPolicy::Maximized) ||
      !command(WindowCommand::Unmaximize) || !waitPolicy(PlacementPolicy::Floating) ||
      !command(WindowCommand::Fullscreen) || !transfer(PlacementPolicy::Fullscreen) ||
      !command(WindowCommand::Unfullscreen) || !waitPolicy(PlacementPolicy::Floating)) {
    return 64;
  }
  std::println("Managed placement retained tile, maximized and fullscreen state");
  std::println("Placement v5: four workspace/output combinations and invalid target rejection passed");
  // Both submissions see the same snapshot. Only the first is valid at execution.
  quint32 rejected = 0;
  QObject::connect(&mover->moveEvents, &WorkspaceMoveEvents::rejected, &engine,
                   [&](quint32 serial) { rejected = serial; });
  const auto accepted = mover->requestWorkspaceMove(moved, third, second);
  const auto stale = mover->requestWorkspaceMove(moved, third, first);
  if (!accepted || !stale || !QTest::qWaitFor([&] {
        return rejected == stale && assigned(second) && occupied("1100") && state.workspaces[2].active;
      })) {
    return 46;
  }
  sync();
  if (!mover->requestWorkspaceMove(moved, second, third) ||
      !QTest::qWaitFor([&] { return assigned(third) && occupied("1010") && state.workspaces[2].active; }) ||
      backend->requestWindowCommand(moved, WindowCommand::Activate) != WindowCommandResult::Accepted ||
      !QTest::qWaitFor([&] { return right.isActive(); })) {
    return 47;
  }
  sync();
  right.color = Qt::green;
  right.update();
  if (!QTest::qWaitFor([&] { return matches(moved, Qt::green) && matches(other, Qt::blue); })) {
    return 33;
  }
  for (int step = 0; step < 20; ++step) {
    right.resize(300 - step * 5, 200 + step * 10);
    QTest::qWait(16);
  }
  right.resize(200, 400);
  if (!QTest::qWaitFor([&] {
        const auto layout = spatial->workspaceLayout();
        return image(moved).size() == QSize(160, 320) && std::ranges::any_of(layout.windows, [&](const auto& entry) {
                 return entry.window_id == moved && entry.workspace_id == third &&
                        entry.rect.size() == QSizeF(200, 400);
               });
      })) {
    qWarning() << "Resized frame" << image(moved).size();
    return 34;
  }
  previews.setPreviewSizes({{moved, 180}}, moved);
  right.update();
  if (!QTest::qWaitFor([&] { return image(moved).size() == QSize(200, 400); })) {
    return 65;
  }
  previews.setPreviewSizes({{moved, 180}}, other);
  right.update();
  if (!QTest::qWaitFor([&] { return image(moved).size() == QSize(90, 180); })) {
    return 66;
  }
  // Reconnect with both identical windows already mapped on different workspaces.
  {
    CompositorSnapshot initial;
    auto late = loader.createCompositor();
    QObject::connect(late.get(), &CompositorBackend::snapshotReady,
                     [&](CompositorSnapshot snapshot) { initial = std::move(snapshot); });
    auto* late_layout = qobject_cast<WorkspaceLayoutProvider*>(late.get());
    if (!late_layout) {
      return 30;
    }
    late_layout->setLayoutSubscribed(true);
    late->start();
    if (!QTest::qWaitFor([&] {
          QSet<QString> ids;
          for (const auto& window : std::as_const(initial.windows)) {
            ids.insert(window.workspace_id.value_or(QString{}));
          }
          return late_layout->workspaceLayout().windows.size() == 2 && initial.windows.size() == 2 &&
                 ids == QSet<QString>{first, third};
        })) {
      return 30;
    }
  }
  if (!key("p") || !QTest::qWaitFor([&] {
        return spatial->workspaceLayout().windows.size() == 1 && occupied("1000") && assigned(std::nullopt);
      })) {
    return 26;
  }
  sync();
  if (mover->requestWorkspaceMove(moved, third, first) || !image(moved).isNull() || !key("p") ||
      !QTest::qWaitFor([&] { return occupied("1010") && assigned(third); })) {
    return 26;
  }
  sync();
  if (!QTest::qWaitFor([&] { return matches(moved, Qt::green); })) {
    return 35;
  }
  backend->activateWorkspace(first);
  if (!QTest::qWaitFor([&] { return state.workspaces.first().active; }) ||
      backend->requestWindowCommand(moved, WindowCommand::Activate) != WindowCommandResult::Accepted ||
      !QTest::qWaitFor([&] { return state.workspaces[2].active; })) {
    return 27;
  }
  if (!configure("one,two,three,denied", Access::NoManagement) || !QTest::qWaitFor([&] {
        return spatial->workspaceLayout().outputs.isEmpty() && occupied("1010") &&
               state.workspaces.last().display_name == "denied";
      })) {
    return 49;
  }
  const auto denied = mover->requestWorkspaceMove(moved, third, first);
  if (!denied || !QTest::qWaitFor([&] { return rejected == denied && assigned(third); })) {
    return 50;
  }
  if (!configure("one,two,three,four", Access::NoCapture) || !QTest::qWaitFor([&] {
        return spatial->workspaceLayout().windows.size() == 2 && assigned(third) && occupied("1010") &&
               state.workspaces.last().display_name == "four" &&
               std::ranges::none_of(state.windows,
                                    [](const auto& window) { return window.foreign_toplevel_identifier.has_value(); });
      })) {
    return 37;
  }
  sync();
  if (!image(moved).isNull() || !image(other).isNull() ||
      backend->requestWindowCommand(moved, WindowCommand::Minimize) != WindowCommandResult::Accepted ||
      !QTest::qWaitFor([&] {
        return assigned(third) &&
               std::ranges::any_of(state.windows, [&](const auto& w) { return w.id == moved && w.minimized; });
      }) ||
      !mover->requestWorkspaceMove(moved, third, first) || !QTest::qWaitFor([&] {
        return assigned(first) && occupied("1000") && state.workspaces[2].active &&
               std::ranges::any_of(state.windows, [&](const auto& w) { return w.id == moved && w.minimized; });
      }) ||
      !mover->requestWorkspaceMove(moved, first, third) || !QTest::qWaitFor([&] { return assigned(third); }) ||
      backend->requestWindowCommand(moved, WindowCommand::Restore) != WindowCommandResult::Accepted) {
    return 38;
  }
  // Activation or a later layout update can mask a lost restore batch.
  if (!QTest::qWaitFor([&] {
        return std::ranges::any_of(state.windows,
                                   [&](const auto& window) { return window.id == moved && !window.minimized; }) &&
               std::ranges::any_of(spatial->workspaceLayout().windows,
                                   [&](const auto& entry) {
                                     return entry.window_id == moved && entry.workspace_id == third &&
                                            entry.rect.isValid();
                                   }) &&
               placer->placementCapabilities().policies.value(moved) == PlacementPolicy::Floating;
      })) {
    qWarning() << "Restored window did not return to spatial layout";
    return 67;
  }
  if (backend->requestWindowCommand(moved, WindowCommand::Activate) != WindowCommandResult::Accepted ||
      !QTest::qWaitFor([&] { return right.isActive(); })) {
    return 38;
  }
  if (!configure("one,two,renamed,four") || !QTest::qWaitFor([&] {
        return occupied("1010") && state.workspaces[2].display_name == "renamed" && assigned(third);
      }) ||
      !configure("one,two") || !QTest::qWaitFor([&] { return occupied("10") && assigned(first); }) ||
      !configure("one,two,three,four") ||
      !QTest::qWaitFor([&] { return occupied("1000") && state.workspaces[2].id != third; })) {
    return 28;
  }
  if (mover->requestWorkspaceMove(moved, first, third)) {
    return 48;
  }
  std::array<SmokeWindow, 7> extra;
  for (auto& window : extra) {
    window.resize(120, 80);
    window.show();
  }
  if (!QTest::qWaitFor([&] { return state.windows.size() == 9 && occupied("1000"); })) {
    return 39;
  }
  sync();
  QStringList order{moved};
  for (const auto& window : std::as_const(state.windows)) {
    if (window.id != moved && window.id != other) {
      order.append(window.id);
    }
  }
  order.append(other);
  previews.setWindows(order);
  if (!QTest::qWaitFor([&] {
        return matches(moved, Qt::green) && image(other).isNull() &&
               std::ranges::count_if(order, [&](const auto& id) { return !image(id).isNull(); }) == 8;
      })) {
    return 40;
  }
  order.swapItemsAt(0, 8);
  previews.setWindows(order);
  if (!QTest::qWaitFor([&] { return matches(other, Qt::blue) && image(moved).isNull(); })) {
    return 41;
  }
  previews.stop();
  if (previews.active() || !image(other).isNull()) {
    return 42;
  }
  sync();
  if (!QTest::qWaitFor([&] { return previews.active(); })) {
    return 43;
  }
  previews.setWindows({moved, other});
  if (!QTest::qWaitFor([&] { return matches(moved, Qt::green) && matches(other, Qt::blue); })) {
    return 44;
  }
  for (auto& window : extra) {
    window.close();
  }
  left.close();
  right.close();
  if (!QTest::qWaitFor([&] { return occupied("0000") && state.windows.isEmpty(); })) {
    return 29;
  }
  if (!QTest::qWaitFor([&] { return image(moved).isNull() && image(other).isNull(); })) {
    return 36;
  }
  previews.stop();
  if (spatial->workspaceLayout().outputs.size() == 2 && !QStandardPaths::findExecutable("wlr-randr").isEmpty()) {
    const QStringList topology{"--output",    "HEADLESS-1", "--custom-mode", "1920x1080",  "--scale",       "1.25",
                               "--pos",       "0,0",        "--output",      "HEADLESS-2", "--custom-mode", "1280x720",
                               "--transform", "90",         "--pos",         "-800,-200"};
    if (QProcess::execute("wlr-randr", topology) != 0 || !QTest::qWaitFor([&] {
          const auto layout = spatial->workspaceLayout();
          return layout.windows.isEmpty() && layout.outputs.size() == 2 &&
                 layout.outputs.contains(QRectF(0, 0, 1536, 864)) &&
                 layout.outputs.contains(QRectF(-800, -200, 720, 1280));
        })) {
      return 56;
    }
  }
  std::println("Layout v4 stacking, modal, tiling, resize, reconnect and permission checks passed");
  std::println(
      "Exact non-following moves, stale rejection, live pixels, inactive workspace, repaint, resize and removal "
      "passed");
  std::println("Membership: identical windows, native move, pin, activation, rename, removal and recreation passed");
  return 0;
}

int main(int argc, char* argv[]) {
  QGuiApplication app(argc, argv);
  QGuiApplication::setQuitOnLastWindowClosed(false);
  if (QCoreApplication::arguments().contains(QStringLiteral("--hold"))) {
    return runHold(app);
  }
  IntegrationLoader loader;
  if (loader.backendName() != "labwc") {
    return 1;
  }
  if (QCoreApplication::arguments().contains("--membership")) {
    return runMembership(loader);
  }
  auto backend = loader.createCompositor();
  if (!backend || (dynamic_cast<NumberedWorkspaceProvider*>(backend.get()) != nullptr)) {
    return 2;
  }
  QFile maps("/proc/self/maps");
  if (!maps.open(QIODevice::ReadOnly)) {
    return 3;
  }
  const auto mappings = maps.readAll();
  for (const auto* name : {"hyprland", "sway", "wayland"}) {
    if (mappings.contains(QByteArray("libholonight_backend_") + name)) {
      return 4;
    }
  }
  WorkspaceSmoke smoke(app, loader, backend.get());
  QObject::connect(backend.get(), &CompositorBackend::snapshotReady, &app,
                   [&smoke](const CompositorSnapshot& snapshot) { smoke.advance(snapshot); });
  QTimer::singleShot(15000, &app, [&] { QCoreApplication::exit(7); });
  backend->start();
  return QGuiApplication::exec();
}

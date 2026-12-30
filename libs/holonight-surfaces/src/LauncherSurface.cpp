#include "LauncherSurface.h"

#include "IconImageProvider.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QScreen>

#include <holonight/wayland/layershellcontext.h>

Q_LOGGING_CATEGORY(lcLauncher, "holonight.launcher")

using namespace Holonight::Wayland;

LauncherSurface::LauncherSurface(QObject* parent) : TransientSurfaceHost("LauncherSurface", parent) {
  connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen* screen) {
    if (loading_ && loading_output_ == screen) {
      retire();
    }
  });
  connect(LayerShellContext::instance(), &LayerShellContext::availabilityChanged, this,
          [this] { executeCommand(lifecycle_.providerAvailabilityChanged(providerAvailable())); });
}

LauncherSurface::~LauncherSurface() { destroySurface(); }

void LauncherSurface::toggle(const QString& screen_name) { toggleMode(false, screen_name); }

void LauncherSurface::toggleClipboard(const QString& screen_name) { toggleMode(true, screen_name); }

void LauncherSurface::setClipboardMode(bool clipboard) {
  if (clipboard_mode_ != clipboard) {
    clipboard_mode_ = clipboard;
    emit clipboardModeChanged();
  }
}

void LauncherSurface::toggleMode(bool clipboard, const QString& screen_name) {
  const auto trigger = clipboard ? QStringLiteral("clipboard") : QStringLiteral("launcher");
  if (!request.open(trigger, screen_name, true)) {
    return;
  }
  setClipboardMode(clipboard);
  executeCommand(lifecycle_.show(screen_name, providerAvailable()));
}

void LauncherSurface::show(const QString& screen_name) {
  if (!request.open(QStringLiteral("launcher"), screen_name)) {
    return;
  }
  setClipboardMode(false);
  qCInfo(lcLauncher) << "show requested" << screen_name << "provider available" << providerAvailable() << "visible"
                     << visible_ << "closing" << lifecycle_.closing() << "view" << view();
  executeCommand(lifecycle_.show(screen_name, providerAvailable()));
}

void LauncherSurface::hide() {
  qCInfo(lcLauncher) << "hide requested"
                     << "view" << view() << "visible" << visible_ << "closing" << lifecycle_.closing();
  if (!hasSurface()) {
    retire();
    return;
  }
  executeCommand(lifecycle_.hide(true));
}

void LauncherSurface::retire() {
  lifecycle_ = {};
  destroySurface();
  setVisible(false);
  request.finish();
}

void LauncherSurface::notifyHideReady() {
  qCInfo(lcLauncher) << "notifyHideReady"
                     << "view" << view() << "visible" << visible_ << "closing" << lifecycle_.closing();
  executeCommand(lifecycle_.notifyHideReady(hasSurface()));
}

void LauncherSurface::setEngineDecorator(std::function<void(QQmlEngine&)> decorator) {
  decorate_engine_ = std::move(decorator);
}

void LauncherSurface::ensureSurface(const QString& screen_name) {
  qCInfo(lcLauncher) << "ensureSurface" << screen_name;
  QScreen* screen = QGuiApplication::primaryScreen();
  if (!screen_name.isEmpty()) {
    for (QScreen* candidate : QGuiApplication::screens()) {
      if (candidate->name() == screen_name) {
        screen = candidate;
        break;
      }
    }
  }
  if (screen == nullptr) {
    qCritical("LauncherSurface: no screen available");
    retire();
    return;
  }

  auto spec = surfaceSpec(screen);
  if (decorate_engine_) {
    spec.before_load = [initialize = spec.before_load, decorate = decorate_engine_](QQmlEngine* engine) {
      initialize(engine);
      decorate(*engine);
    };
  }
  engine_.prepare(spec, *this);
  if (resolved_) {
    executeCommand(lifecycle_.surfaceCreated(openSurface(spec)));
    return;
  }

  // A distinct component identifies each pending request, even when the
  // replacement uses the same mode and output. The engine shares the load.
  loading_output_ = screen;
  loading_ = new QQmlComponent(spec.engine, spec.qml_url, QQmlComponent::Asynchronous, this);
  const auto complete = [this, component = loading_, clipboard = clipboard_mode_, spec] {
    if (component != loading_ || component->isLoading()) {
      return;
    }
    if (component->isError()) {
      qCWarning(lcLauncher) << component->errors();
      spec.engine->clearComponentCache();
    }
    if (!component->isReady() || !loading_output_ || !providerAvailable() || clipboard != clipboard_mode_) {
      retire();
      return;
    }
    // setSource reuses the compiled unit while each open gets a fresh view.
    resolved_ = true;
    loading_ = nullptr;
    loading_output_.clear();
    component->deleteLater();
    executeCommand(lifecycle_.surfaceCreated(openSurface(spec)));
  };
  if (loading_->isLoading()) {
    // Leave the loader callback before clearing a failed component from the
    // cache. The component owns the queued callback and is a child of this host.
    connect(loading_, &QQmlComponent::statusChanged, loading_, complete, Qt::QueuedConnection);
  } else {
    complete();
  }
}

void LauncherSurface::destroySurface() {
  qCInfo(lcLauncher) << "destroySurface" << "view" << view();
  if (loading_) {
    loading_->deleteLater();
    loading_ = nullptr;
    loading_output_.clear();
  }
  clearPendingSurface();
  closeSurface();
}

LayerSurfaceSpec LauncherSurface::surfaceSpec(QScreen* screen) {
  return {
      .output = screen,
      .name_space = QStringLiteral("launcher"),
      .layer = Layer::Top,
      .anchors = Anchor::Top | Anchor::Bottom | Anchor::Left | Anchor::Right,
      .width = 0,
      .height = 0,
      .exclusive_zone = 0,
      .keyboard_interactivity = KeyboardInteractivity::Exclusive,
      .qml_url = QUrl(QStringLiteral("qrc:/HolonightShell/Launcher/Launcher.qml")),
      .window_flags = Qt::FramelessWindowHint | Qt::BypassWindowManagerHint,
      .color = Qt::transparent,
      .before_load =
          [](QQmlEngine* engine) { engine->addImageProvider(QStringLiteral("icon"), new IconImageProvider()); },
  };
}

void LauncherSurface::onSurfaceTerminated() { retire(); }

void LauncherSurface::executeCommand(const LauncherSurfaceCommand& command) {
  switch (command.type) {
    case LauncherSurfaceCommandType::None:
      break;
    case LauncherSurfaceCommandType::CreateSurface: {
      destroySurface();
      ensureSurface(command.screen_name);
      break;
    }
    case LauncherSurfaceCommandType::DestroySurface:
      destroySurface();
      break;
    case LauncherSurfaceCommandType::StartCloseAnimation:
      if (auto* root = qobject_cast<QQuickItem*>(rootObject())) {
        QMetaObject::invokeMethod(root, "startClose");
      }
      break;
  }

  if (command.visible.has_value()) {
    setVisible(*command.visible);
    if (!*command.visible) {
      request.finish();
    }
  }
}

void LauncherSurface::setVisible(bool visible) {
  if (visible_ == visible) {
    return;
  }
  visible_ = visible;
  emit visibleChanged();
}

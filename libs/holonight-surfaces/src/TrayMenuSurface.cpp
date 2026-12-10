#include "TrayMenuSurface.h"

#include "IconImageProvider.h"
#include "ShellConstants.h"
#include "TrayMenuSurfacePolicy.h"

#include <QGuiApplication>
#include <QJSValue>
#include <QMetaMethod>
#include <QMouseEvent>
#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickView>
#include <QScreen>
#include <QTimer>

#include <algorithm>

using namespace Holonight::Wayland;

namespace {
QScreen* screenForMenuRequest(const QString& screen_name, int screen_x, int screen_y) {
  if (!screen_name.isEmpty()) {
    for (QScreen* candidate : QGuiApplication::screens()) {
      if (candidate->name() == screen_name) {
        return candidate;
      }
    }
  }
  for (QScreen* candidate : QGuiApplication::screens()) {
    if (candidate->geometry().contains(screen_x, screen_y)) {
      return candidate;
    }
  }
  return QGuiApplication::primaryScreen();
}

bool hasOpenableSubmenu(const DbusMenuModel* model) {
  if (model == nullptr) {
    return false;
  }
  for (int row = 0; row < model->rowCount(); ++row) {
    const QModelIndex index = model->index(row);
    if (model->data(index, DbusMenuModel::VisibleRole).toBool() &&
        model->data(index, DbusMenuModel::EnabledRole).toBool() &&
        model->data(index, DbusMenuModel::HasSubmenuRole).toBool() &&
        model->data(index, DbusMenuModel::TypeRole).toString() != QLatin1String("separator")) {
      return true;
    }
  }
  return false;
}
}  // namespace

TrayMenuSurface::TrayMenuSurface(QObject* parent) : PairedTransientSurfaceHost("TrayMenuSurface", parent) {}
TrayMenuSurface::~TrayMenuSurface() { destroySurface(); }

void TrayMenuSurface::show(const QString& screen_name, int screen_x, int screen_y, DbusMenuModel* model,
                           DbusMenuClient* client) {
  destroySurface();
  if (model != nullptr) {
    model->setParent(this);
  }
  active_model_ = model;
  active_client_ = client;
  setMenuVisible(ensureSurface(screen_name, screen_x, screen_y, model));
}

void TrayMenuSurface::hide() {
  destroySurface();
  setMenuVisible(false);
}

bool TrayMenuSurface::ensureSurface(const QString& screen_name, int screen_x, int screen_y, DbusMenuModel* model) {
  QScreen* screen = screenForMenuRequest(screen_name, screen_x, screen_y);
  if (screen == nullptr) {
    qCritical("TrayMenuSurface: no screen available");
    return false;
  }
  return openPair(surfaceSpec(screen, screen_x, screen_y, model));
}

PairedLayerSurfaceSpec TrayMenuSurface::surfaceSpec(QScreen* screen, int screen_x, int screen_y, DbusMenuModel* model) {
  const QRect screen_geometry = screen->geometry();
  const int anchor_y = std::max({screen_y, screen_geometry.y() + kBarHeight, screen->availableGeometry().y()});
  const auto placement = trayMenuPlacement(screen_geometry, screen_x, anchor_y, hasOpenableSubmenu(model));
  const auto geometry = trayMenuGeometry(screen_geometry, placement);

  return {
      .dismiss =
          {
              .output = screen,
              .name_space = QStringLiteral("tray-menu-dismiss"),
              .layer = Layer::Top,
              .anchors = Anchor::Top | Anchor::Bottom | Anchor::Left | Anchor::Right,
              .width = 0,
              .height = 0,
              .exclusive_zone = 0,
              .qml_url = QUrl(QStringLiteral("qrc:/HolonightShell/Tray/TrayMenuDismissOverlay.qml")),
              .window_flags = Qt::FramelessWindowHint | Qt::BypassWindowManagerHint,
              .color = Qt::transparent,
          },
      .content =
          {
              .output = screen,
              .name_space = QStringLiteral("tray-menu"),
              .layer = Layer::Top,
              .anchors = Anchor::Top | Anchor::Left,
              .width = geometry.surface_width,
              .height = geometry.surface_height,
              .margin_top = geometry.margin_top,
              .margin_left = geometry.margin_left,
              // Placement is relative to the full output. The dismiss surface respects the bar reservation.
              .exclusive_zone = -1,
              .keyboard_interactivity = KeyboardInteractivity::OnDemand,
              .input_region_policy = InputRegionPolicy::Empty,
              .qml_url = QUrl(QStringLiteral("qrc:/HolonightShell/Popups/Tray/TrayMenuPopup.qml")),
              .initial_properties =
                  {
                      {QStringLiteral("menuModel"), QVariant::fromValue(model)},
                      {
                          QStringLiteral("menuClient"),
                          QVariant::fromValue(static_cast<QObject*>(this)),
                      },
                      {QStringLiteral("columnWidth"), placement.width},
                      {QStringLiteral("columnGap"), kTraySubmenuGap},
                      {QStringLiteral("columnStep"), placement.column_step},
                      {QStringLiteral("columnCount"), geometry.column_count},
                      {QStringLiteral("columnIndex"), geometry.column_index},
                      {QStringLiteral("paddingLeft"), geometry.padding_left},
                      {QStringLiteral("paddingTop"), geometry.padding_top},
                      {QStringLiteral("maxPanelHeight"), placement.height},
                  },
              .window_flags = Qt::FramelessWindowHint | Qt::BypassWindowManagerHint,
              .color = Qt::transparent,
              .before_load =
                  [](QQmlEngine* engine) { engine->addImageProvider(QStringLiteral("icon"), new IconImageProvider()); },
          },
  };
}

void TrayMenuSurface::applyInputRegion() {
  auto* root = contentRootObject();
  if (root == nullptr) {
    return;
  }
  const QRegion region = trayMenuInputRegion(root->property("panelBounds").value<QJSValue>().toVariant().toList());
  if (region != applied_input_region_ &&
      contentHost()->setInputRegion(region.isEmpty() ? InputRegionPolicy::Empty : InputRegionPolicy::Region, region)) {
    applied_input_region_ = region;
  }
}

void TrayMenuSurface::activateItem(int item_id) {
  if (active_client_ != nullptr) {
    active_client_->activateItem(item_id);
  }
}

void TrayMenuSurface::close() {
  const QPointer<QQuickView> menu = contentView();
  QTimer::singleShot(0, this, [this, menu] {
    if (!menu || menu != contentView()) {
      return;
    }
    if (active_client_ != nullptr) {
      active_client_->close();
    } else {
      hide();
    }
  });
}

bool TrayMenuSurface::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::MouseButtonRelease) {
    const auto* bar = qobject_cast<QQuickView*>(watched);
    const auto* release = static_cast<QMouseEvent*>(event);
    const auto* menu = contentView();
    if (menu != nullptr && bar != nullptr && bar->screen() == menu->screen() &&
        QRectF(QPointF(), bar->size()).contains(release->position())) {
      close();
    }
  }
  return PairedTransientSurfaceHost::eventFilter(watched, event);
}

void TrayMenuSurface::onPairOpened() {
  if (auto* root = contentRootObject()) {
    const auto property = QQmlProperty(root, QStringLiteral("panelBounds")).property();
    const auto slot = staticMetaObject.method(staticMetaObject.indexOfSlot("applyInputRegion()"));
    connect(root, property.notifySignal(), this, slot, Qt::QueuedConnection);
  }
  setMenuVisible(true);
}

void TrayMenuSurface::onPairConfigured() {
  if (auto* root = contentRootObject();
      root != nullptr && contentHost()->state() == LayerSurfaceHost::State::Configured) {
    root->setProperty("geometryReady", true);
    applyInputRegion();
  }
}

void TrayMenuSurface::onPairTerminated() {
  applied_input_region_ = {};
  setMenuVisible(false);
  if (hasPendingPair()) {
    return;
  }
  active_client_ = nullptr;
  delete active_model_;
  active_model_ = nullptr;
}

void TrayMenuSurface::destroySurface() {
  clearPendingPair();
  closePair();
  applied_input_region_ = {};
  active_client_ = nullptr;
  delete active_model_;
  active_model_ = nullptr;
}

void TrayMenuSurface::setMenuVisible(bool visible) {
  if (menu_visible_ == visible) {
    return;
  }
  menu_visible_ = visible;
  Q_EMIT menuVisibleChanged();
}

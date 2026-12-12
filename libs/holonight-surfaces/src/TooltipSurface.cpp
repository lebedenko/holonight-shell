#include "TooltipSurface.h"

#include "IconImageProvider.h"
#include "TooltipGeometry.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QScreen>

#include <holonight/wayland/layershellcontext.h>

static constexpr int kTooltipGap = 4;
static constexpr int kTooltipHeight = 106;

using namespace Holonight::Wayland;

TooltipSurface::TooltipSurface(QObject* parent) : TransientSurfaceHost("TooltipSurface", parent) {
  auto* context = LayerShellContext::instance();
  connect(context, &LayerShellContext::availabilityChanged, this, [this, context] {
    if (!context->isAvailable()) {
      cancelHovers();
    }
  });
  connect(qGuiApp, &QGuiApplication::screenRemoved, this,
          [this](QScreen* screen) { emit hoversCancelled(screen->name()); });
}

TooltipSurface::~TooltipSurface() { hide(); }

void TooltipSurface::setSuppressed(bool suppressed) {
  if (suppressed_ == suppressed) {
    return;
  }
  suppressed_ = suppressed;
  if (suppressed_) {
    cancelHovers();
  }
  emit suppressedChanged();
}

void TooltipSurface::cancelHovers() {
  hide();
  emit hoversCancelled({});
}

void TooltipSurface::showFor(QObject* owner, const QString& screen_name, int anchor_x, int anchor_width,
                             const QString& title, const QString& description, const QString& icon_name,
                             int battery_percent, bool charging, int signal_strength) {
  if (!owner || suppressed_ || !providerAvailable()) {
    return;
  }
  QScreen* screen = screen_name.isEmpty() ? QGuiApplication::primaryScreen() : nullptr;
  for (QScreen* candidate : QGuiApplication::screens()) {
    if (candidate->name() == screen_name) {
      screen = candidate;
      break;
    }
  }
  if (!screen) {
    return;
  }

  hide();
  owner_ = owner;
  owner_destroyed_ = connect(owner, &QObject::destroyed, this, &TooltipSurface::hide);
  setContent(title, description, icon_name, battery_percent, charging, signal_strength);
  setTooltipVisible(openSurface(surfaceSpec(screen, anchor_x, anchor_width)));
}

void TooltipSurface::updateFor(QObject* owner, const QString& title, const QString& description,
                               const QString& icon_name, int battery_percent, bool charging, int signal_strength) {
  if (owner && owner == owner_) {
    setContent(title, description, icon_name, battery_percent, charging, signal_strength);
  }
}

void TooltipSurface::hideFor(QObject* owner) {
  if (owner && owner == owner_) {
    hide();
  }
}

LayerSurfaceSpec TooltipSurface::surfaceSpec(QScreen* screen, int anchor_x, int anchor_width) {
  const int left =
      TooltipGeometry::leftMargin(screen->geometry().width(), screen->geometry().x(), anchor_x, anchor_width);
  return {
      .output = screen,
      .name_space = QStringLiteral("tooltip"),
      .layer = Layer::Top,
      .anchors = Anchor::Top | Anchor::Left,
      .width = TooltipGeometry::kWidth,
      .height = kTooltipHeight,
      .margin_top = kTooltipGap,
      .margin_left = left,
      .exclusive_zone = 0,
      .input_region_policy = InputRegionPolicy::Empty,
      .qml_url = QUrl(QStringLiteral("qrc:/HolonightShell/Popups/Tooltip/TooltipPopup.qml")),
      .window_flags = Qt::FramelessWindowHint | Qt::BypassWindowManagerHint,
      .color = Qt::transparent,
      .before_load =
          [](QQmlEngine* engine) { engine->addImageProvider(QStringLiteral("icon"), new IconImageProvider()); },
  };
}

void TooltipSurface::onSurfaceTerminated() { hide(); }
void TooltipSurface::onSurfaceConfigured() { setTooltipVisible(true); }

void TooltipSurface::hide() {
  disconnect(owner_destroyed_);
  owner_.clear();
  clearPendingSurface();
  closeSurface();
  setTooltipVisible(false);
}

void TooltipSurface::setTooltipVisible(bool visible) {
  if (tooltip_visible_ == visible) {
    return;
  }
  tooltip_visible_ = visible;
  Q_EMIT tooltipVisibleChanged();
}

void TooltipSurface::setContent(const QString& title, const QString& description, const QString& icon_name,
                                int battery_percent, bool charging, int signal_strength) {
  if (title_ == title && description_ == description && icon_name_ == icon_name &&
      battery_percent_ == battery_percent && charging_ == charging && signal_strength_ == signal_strength) {
    return;
  }
  title_ = title;
  description_ = description;
  icon_name_ = icon_name;
  battery_percent_ = battery_percent;
  charging_ = charging;
  signal_strength_ = signal_strength;
  Q_EMIT contentChanged();
}

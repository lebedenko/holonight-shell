#include "TooltipSurface.h"
#include "TrayItemProperties.h"
#include "TrayMenuSurface.h"
#include "TrayModel.h"

#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlComponent>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrl>
#include <QtCore/qtestsupport_core.h>

#include <gtest/gtest.h>

using namespace HoloNight::ShellConfig;

namespace {

QImage imageWithColor(const QColor& color) {
  QImage image(2, 2, QImage::Format_ARGB32);
  image.fill(color);
  return image;
}

TrayItem makeItem(const QString& service, const QString& path, const QString& title = QStringLiteral("Title")) {
  return TrayItem{
      .service = service,
      .object_path = path,
      .icon_name = QStringLiteral("regular-icon"),
      .attention_icon_name = QStringLiteral("attention-icon"),
      .status = QStringLiteral("Active"),
      .title = title,
      .icon_pixmap_cache = imageWithColor(Qt::red),
      .attention_pixmap_cache = imageWithColor(Qt::blue),
  };
}

class ThemePathScope {
 public:
  ThemePathScope() : old_theme_name_(QIcon::themeName()), old_search_paths_(QIcon::themeSearchPaths()) {
    QDir theme_dir(temp_dir_.path() + QStringLiteral("/TestTheme"));
    theme_dir.mkpath(QStringLiteral("22x22/panel"));
    QFile index(theme_dir.filePath(QStringLiteral("index.theme")));
    if (index.open(QIODevice::WriteOnly | QIODevice::Text)) {
      index.write(
          "[Icon Theme]\nName=TestTheme\nDirectories=22x22/panel\n[22x22/panel]\nSize=22\nContext=Panel\nType=Fixed\n");
    }
    writeIcon(theme_dir.filePath(QStringLiteral("22x22/panel/slack-indicator.png")));
    writeIcon(theme_dir.filePath(QStringLiteral("22x22/panel/slack-indicator-attention.png")));
    QIcon::setThemeSearchPaths({temp_dir_.path()});
    QIcon::setThemeName(QStringLiteral("TestTheme"));
  }

  ~ThemePathScope() {
    QIcon::setThemeName(old_theme_name_);
    QIcon::setThemeSearchPaths(old_search_paths_);
  }

  ThemePathScope(const ThemePathScope&) = delete;
  ThemePathScope& operator=(const ThemePathScope&) = delete;
  ThemePathScope(ThemePathScope&&) = delete;
  ThemePathScope& operator=(ThemePathScope&&) = delete;

 private:
  static void writeIcon(const QString& path) {
    QImage image(22, 22, QImage::Format_ARGB32);
    image.fill(Qt::white);
    image.save(path, "PNG");
  }

  QTemporaryDir temp_dir_;
  QString old_theme_name_;
  QStringList old_search_paths_;
};

TrayIconOverridesConfig makeOverrideConfig(
    const QString& icon = QStringLiteral("slack-indicator"),
    const QString& attention_icon = QStringLiteral("slack-indicator-attention")) {
  TrayIconOverrideConfig override;
  override.name = QStringLiteral("slack");
  override.id = QStringLiteral("Slack_status_icon_1");
  override.icon = icon;
  override.attention_icon = attention_icon;
  return TrayIconOverridesConfig{.items = {override}};
}

// Mirrors the slot priority algorithm from TraySection.qml §4.
// Urgent (NeedsAttention) items claim leftmost visible positions; Passive items are excluded.
struct SlotEntry {
  QString key;
  int row{};
};

QList<SlotEntry> computeSlots(const TrayModel& model, int max_visible = 3) {
  QList<SlotEntry> urgent;
  QList<SlotEntry> non_urgent;
  for (int row = 0; row < model.rowCount(); ++row) {
    const QModelIndex idx = model.index(row, 0);
    const QString status = model.data(idx, TrayModel::StatusRole).toString();
    const QString key = model.data(idx, TrayModel::ItemKeyRole).toString();
    if (status == QStringLiteral("Passive")) {
      continue;
    }
    if (status == QStringLiteral("NeedsAttention")) {
      urgent.append({.key = key, .row = row});
    } else {
      non_urgent.append({.key = key, .row = row});
    }
  }
  QList<SlotEntry> visible = urgent.mid(0, max_visible);
  const int free_count = max_visible - static_cast<int>(visible.size());
  for (int i = 0; i < free_count && i < static_cast<int>(non_urgent.size()); ++i) {
    visible.append(non_urgent.at(i));
  }
  return visible;
}

}  // namespace

TEST(TrayModel, InsertsRowsAndExposesAllRoles) {
  TrayModel model;
  const QString key = QStringLiteral("org.example.StatusNotifierItem:/Item");
  model.addItem(makeItem(QStringLiteral("org.example.StatusNotifierItem"), QStringLiteral("/Item")), key);

  ASSERT_EQ(model.rowCount(), 1);
  const QModelIndex index = model.index(0, 0);
  EXPECT_EQ(model.data(index, TrayModel::ServiceRole).toString(), QStringLiteral("org.example.StatusNotifierItem"));
  EXPECT_EQ(model.data(index, TrayModel::ObjectPathRole).toString(), QStringLiteral("/Item"));
  EXPECT_EQ(model.data(index, TrayModel::IconNameRole).toString(), QStringLiteral("regular-icon"));
  EXPECT_EQ(model.data(index, TrayModel::AttentionIconNameRole).toString(), QStringLiteral("attention-icon"));
  EXPECT_EQ(model.data(index, TrayModel::StatusRole).toString(), QStringLiteral("Active"));
  EXPECT_EQ(model.data(index, TrayModel::IconPixmapUrlRole).toString(),
            QStringLiteral("image://tray/org.example.StatusNotifierItem:/Item?v=1"));
  EXPECT_EQ(model.data(index, TrayModel::AttentionPixmapUrlRole).toString(),
            QStringLiteral("image://tray/attn/org.example.StatusNotifierItem:/Item?v=1"));
  EXPECT_EQ(model.data(index, TrayModel::TitleRole).toString(), QStringLiteral("Title"));
  EXPECT_EQ(model.data(index, TrayModel::ItemKeyRole).toString(), key);
  EXPECT_FALSE(model.data(index, TrayModel::HasUnreadRole).toBool());

  const QHash<int, QByteArray> roles = model.roleNames();
  EXPECT_EQ(roles.value(TrayModel::ServiceRole), QByteArray("service"));
  EXPECT_EQ(roles.value(TrayModel::ObjectPathRole), QByteArray("objectPath"));
  EXPECT_EQ(roles.value(TrayModel::IconNameRole), QByteArray("iconName"));
  EXPECT_EQ(roles.value(TrayModel::AttentionIconNameRole), QByteArray("attentionIconName"));
  EXPECT_EQ(roles.value(TrayModel::StatusRole), QByteArray("status"));
  EXPECT_EQ(roles.value(TrayModel::IconPixmapUrlRole), QByteArray("iconPixmapUrl"));
  EXPECT_EQ(roles.value(TrayModel::AttentionPixmapUrlRole), QByteArray("attentionPixmapUrl"));
  EXPECT_EQ(roles.value(TrayModel::TitleRole), QByteArray("title"));
  EXPECT_EQ(roles.value(TrayModel::ItemKeyRole), QByteArray("itemKey"));
  EXPECT_EQ(roles.value(TrayModel::HasUnreadRole), QByteArray("hasUnread"));
}

TEST(TrayModel, InvalidIndexesAndParentIndexesAreEmpty) {
  TrayModel model;
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/one")), QStringLiteral("svc:/one"));

  EXPECT_EQ(model.rowCount(model.index(0, 0)), 0);
  EXPECT_FALSE(model.data({}).isValid());
  EXPECT_FALSE(model.data(model.index(-1, 0), TrayModel::ServiceRole).isValid());
  EXPECT_FALSE(model.data(model.index(1, 0), TrayModel::ServiceRole).isValid());
  EXPECT_FALSE(model.data(model.index(0, 0), Qt::DisplayRole).isValid());
}

TEST(TrayModel, AddingExistingKeyUpdatesExistingRow) {
  TrayModel model;
  QSignalSpy changed(&model, &TrayModel::dataChanged);
  const QString key = QStringLiteral("svc:/one");
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/one"), QStringLiteral("Old")), key);
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/one"), QStringLiteral("New")), key);

  ASSERT_EQ(model.rowCount(), 1);
  EXPECT_EQ(changed.count(), 1);
  EXPECT_EQ(model.data(model.index(0, 0), TrayModel::TitleRole).toString(), QStringLiteral("New"));
}

TEST(TrayModel, RemovesExistingRowsAndRemapsFollowingIndexes) {
  TrayModel model;
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/one"), QStringLiteral("One")),
                QStringLiteral("svc:/one"));
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/two"), QStringLiteral("Two")),
                QStringLiteral("svc:/two"));
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/three"), QStringLiteral("Three")),
                QStringLiteral("svc:/three"));

  model.removeItem(QStringLiteral("svc:/two"));
  model.removeItem(QStringLiteral("missing:/item"));

  ASSERT_EQ(model.rowCount(), 2);
  EXPECT_EQ(model.data(model.index(0, 0), TrayModel::ItemKeyRole).toString(), QStringLiteral("svc:/one"));
  EXPECT_EQ(model.data(model.index(1, 0), TrayModel::ItemKeyRole).toString(), QStringLiteral("svc:/three"));

  const TrayItem* remaining = model.itemForKey(QStringLiteral("svc:/three"));
  ASSERT_NE(remaining, nullptr);
  EXPECT_EQ(remaining->title, QStringLiteral("Three"));
}

TEST(TrayModel, ImageForKeyReturnsRegularAttentionAndNullUnknownImages) {
  TrayModel model;
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/one")), QStringLiteral("svc:/one"));

  EXPECT_EQ(model.imageForKey(QStringLiteral("svc:/one")).pixelColor(0, 0), QColor(Qt::red));
  EXPECT_EQ(model.imageForKey(QStringLiteral("svc:/one"), true).pixelColor(0, 0), QColor(Qt::blue));
  EXPECT_TRUE(model.imageForKey(QStringLiteral("missing:/item")).isNull());
}

TEST(TrayModel, TrayImageProviderParsesAttentionPrefixAndCacheBustSuffix) {
  TrayModel model;
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/one")), QStringLiteral("svc:/one"));
  TrayImageProvider provider(&model);

  QSize regular_size;
  const QImage regular = provider.requestImage(QStringLiteral("svc:/one?v=42"), &regular_size, {});
  EXPECT_EQ(regular_size, QSize(2, 2));
  EXPECT_EQ(regular.pixelColor(0, 0), QColor(Qt::red));

  QSize attention_size;
  const QImage attention = provider.requestImage(QStringLiteral("attn/svc:/one?v=43"), &attention_size, {});
  EXPECT_EQ(attention_size, QSize(2, 2));
  EXPECT_EQ(attention.pixelColor(0, 0), QColor(Qt::blue));

  QSize missing_size(10, 10);
  EXPECT_TRUE(provider.requestImage(QStringLiteral("missing:/item?v=44"), &missing_size, {}).isNull());
  EXPECT_EQ(missing_size, QSize(0, 0));
}

TEST(TrayModel, ValidTrayIconOverrideReplacesIconNameAndSuppressesPixmapUrl) {
  ThemePathScope theme;
  TrayModel model;
  model.updateTrayIconOverrides(makeOverrideConfig());

  TrayItem item = makeItem(QStringLiteral(":1.168"), QStringLiteral("/StatusNotifierItem"));
  item.id = QStringLiteral("Slack_status_icon_1");
  const QTemporaryDir directory;
  ASSERT_TRUE(directory.isValid());
  ASSERT_TRUE(imageWithColor(Qt::red).save(directory.filePath(item.icon_name + QStringLiteral(".png"))));
  item.icon_theme_path = directory.path();
  model.addItem(item, QStringLiteral(":1.168:/StatusNotifierItem"));

  const QModelIndex idx = model.index(0, 0);
  EXPECT_EQ(model.data(idx, TrayModel::IconNameRole).toString(), QStringLiteral("slack-indicator"));
  EXPECT_TRUE(model.data(idx, TrayModel::IconPixmapUrlRole).toString().isEmpty());
}

TEST(TrayModel, InvalidTrayIconOverrideFallsBackToDbusIconAndPixmap) {
  ThemePathScope theme;
  TrayModel model;
  model.updateTrayIconOverrides(makeOverrideConfig(QStringLiteral("missing-icon"), QString{}));

  TrayItem item = makeItem(QStringLiteral(":1.168"), QStringLiteral("/StatusNotifierItem"));
  item.id = QStringLiteral("Slack_status_icon_1");
  model.addItem(item, QStringLiteral(":1.168:/StatusNotifierItem"));

  const QModelIndex idx = model.index(0, 0);
  EXPECT_EQ(model.data(idx, TrayModel::IconNameRole).toString(), QStringLiteral("regular-icon"));
  EXPECT_FALSE(model.data(idx, TrayModel::IconPixmapUrlRole).toString().isEmpty());
}

TEST(TrayModel, AttentionTrayIconOverrideUsesAttentionIconWhenValid) {
  ThemePathScope theme;
  TrayModel model;
  model.updateTrayIconOverrides(makeOverrideConfig());

  TrayItem item = makeItem(QStringLiteral(":1.168"), QStringLiteral("/StatusNotifierItem"));
  item.id = QStringLiteral("Slack_status_icon_1");
  item.status = QStringLiteral("NeedsAttention");
  model.addItem(item, QStringLiteral(":1.168:/StatusNotifierItem"));

  const QModelIndex idx = model.index(0, 0);
  EXPECT_EQ(model.data(idx, TrayModel::AttentionIconNameRole).toString(), QStringLiteral("slack-indicator-attention"));
  EXPECT_TRUE(model.data(idx, TrayModel::AttentionPixmapUrlRole).toString().isEmpty());
}

TEST(TrayModel, TrayIconOverrideReloadUpdatesExistingRows) {
  ThemePathScope theme;
  TrayModel model;

  TrayItem item = makeItem(QStringLiteral(":1.168"), QStringLiteral("/StatusNotifierItem"));
  item.id = QStringLiteral("Slack_status_icon_1");
  model.addItem(item, QStringLiteral(":1.168:/StatusNotifierItem"));
  ASSERT_EQ(model.data(model.index(0, 0), TrayModel::IconNameRole).toString(), QStringLiteral("regular-icon"));

  QSignalSpy changed(&model, &TrayModel::dataChanged);
  model.updateTrayIconOverrides(makeOverrideConfig());

  EXPECT_EQ(changed.count(), 1);
  EXPECT_EQ(model.data(model.index(0, 0), TrayModel::IconNameRole).toString(), QStringLiteral("slack-indicator"));
}

TEST(TrayModel, SlotAlgorithmExcludesPassiveItems) {
  TrayModel model;
  TrayItem passive = makeItem(QStringLiteral("svc"), QStringLiteral("/p1"), QStringLiteral("P1"));
  passive.status = QStringLiteral("Passive");
  model.addItem(passive, QStringLiteral("svc:/p1"));
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/a1"), QStringLiteral("A1")),
                QStringLiteral("svc:/a1"));
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/a2"), QStringLiteral("A2")),
                QStringLiteral("svc:/a2"));

  const QList<SlotEntry> visible = computeSlots(model);
  ASSERT_EQ(visible.size(), 2);
  EXPECT_EQ(visible.at(0).key, QStringLiteral("svc:/a1"));
  EXPECT_EQ(visible.at(1).key, QStringLiteral("svc:/a2"));
}

TEST(TrayModel, SlotAlgorithmPlacesUrgentItemsFirst) {
  TrayModel model;
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/a1"), QStringLiteral("A1")),
                QStringLiteral("svc:/a1"));
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/a2"), QStringLiteral("A2")),
                QStringLiteral("svc:/a2"));
  TrayItem urgent = makeItem(QStringLiteral("svc"), QStringLiteral("/u1"), QStringLiteral("U1"));
  urgent.status = QStringLiteral("NeedsAttention");
  model.addItem(urgent, QStringLiteral("svc:/u1"));

  const QList<SlotEntry> visible = computeSlots(model);
  ASSERT_EQ(visible.size(), 3);
  EXPECT_EQ(visible.at(0).key, QStringLiteral("svc:/u1"));  // urgent -> leftmost
  EXPECT_EQ(visible.at(1).key, QStringLiteral("svc:/a1"));  // non-urgent in model order
  EXPECT_EQ(visible.at(2).key, QStringLiteral("svc:/a2"));
}

TEST(TrayModel, SlotAlgorithmCapsAtMaxVisible) {
  TrayModel model;
  for (int i = 1; i <= 4; ++i) {
    const QString path = QStringLiteral("/a%1").arg(i);
    model.addItem(makeItem(QStringLiteral("svc"), path), QStringLiteral("svc:") + path);
  }

  const QList<SlotEntry> visible = computeSlots(model, 3);
  ASSERT_EQ(visible.size(), 3);
  EXPECT_EQ(visible.at(0).key, QStringLiteral("svc:/a1"));
  EXPECT_EQ(visible.at(1).key, QStringLiteral("svc:/a2"));
  EXPECT_EQ(visible.at(2).key, QStringLiteral("svc:/a3"));
  // Fourth item is in overflow: total non-passive minus visible = 1
  EXPECT_EQ(model.rowCount() - static_cast<int>(visible.size()), 1);
}

TEST(TrayModel, UrgencyTransitionTriggersDataChangedAndUpdatesSlotOrder) {
  TrayModel model;
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/a1")), QStringLiteral("svc:/a1"));
  model.addItem(makeItem(QStringLiteral("svc"), QStringLiteral("/a2")), QStringLiteral("svc:/a2"));

  QSignalSpy changed(&model, &TrayModel::dataChanged);

  TrayItem now_urgent = makeItem(QStringLiteral("svc"), QStringLiteral("/a2"));
  now_urgent.status = QStringLiteral("NeedsAttention");
  model.updateItem(QStringLiteral("svc:/a2"), now_urgent);

  ASSERT_EQ(changed.count(), 1);
  EXPECT_EQ(model.data(model.index(1, 0), TrayModel::StatusRole).toString(), QStringLiteral("NeedsAttention"));

  const QList<SlotEntry> visible = computeSlots(model);
  ASSERT_EQ(visible.size(), 2);
  EXPECT_EQ(visible.at(0).key, QStringLiteral("svc:/a2"));  // promoted to front
  EXPECT_EQ(visible.at(1).key, QStringLiteral("svc:/a1"));
}

TEST(TrayModel, ResolvesAndRefreshesAppProvidedIconFiles) {
  const QTemporaryDir directory;
  ASSERT_TRUE(directory.isValid());
  const QString name = QStringLiteral("keymapp #1");
  const QString file = directory.filePath(name + QStringLiteral(".png"));
  ASSERT_TRUE(imageWithColor(Qt::red).save(file));

  const QString key = QStringLiteral("org.example.Keymapp/StatusNotifierItem");
  const TrayItem item = mergeTrayItemProperties(
      nullptr, QStringLiteral("org.example.Keymapp"), QStringLiteral("/StatusNotifierItem"),
      {{QStringLiteral("IconName"), name}, {QStringLiteral("IconThemePath"), directory.path()}});
  TrayModel model(nullptr);
  model.addItem(item, key);
  const auto iconUrl = [&] { return QUrl(model.index(0).data(TrayModel::IconNameRole).toString()); };
  const QUrl initial = iconUrl();
  ASSERT_EQ(initial.toLocalFile(), file);

  ASSERT_TRUE(imageWithColor(Qt::green).save(file));
  model.updateItem(key, mergeTrayItemProperties(model.itemForKey(key), item.service, item.object_path,
                                                {{QStringLiteral("IconName"), name}}));
  EXPECT_EQ(iconUrl().toLocalFile(), file);
  EXPECT_NE(iconUrl(), initial);
}

TEST(TrayModel, ResolvesAttentionIconAndTracksPathChangesAndClearing) {
  const QTemporaryDir first;
  const QTemporaryDir second;
  ASSERT_TRUE(first.isValid());
  ASSERT_TRUE(second.isValid());
  const QString name = QStringLiteral("attention.png");
  const QString first_file = first.filePath(name);
  const QString second_file = second.filePath(name);
  ASSERT_TRUE(imageWithColor(Qt::red).save(first_file));
  ASSERT_TRUE(imageWithColor(Qt::green).save(second_file));

  TrayModel model;
  const QString key = QStringLiteral("org.example.Tray/StatusNotifierItem");
  TrayItem item = makeItem(QStringLiteral("org.example.Tray"), QStringLiteral("/StatusNotifierItem"));
  item.attention_icon_name = name;
  item.icon_theme_path = first.path();
  model.addItem(item, key);
  const auto attentionName = [&] { return model.index(0).data(TrayModel::AttentionIconNameRole).toString(); };
  EXPECT_EQ(QUrl(attentionName()).toLocalFile(), first_file);

  const auto setPath = [&](const QVariant& path) {
    model.updateItem(key, mergeTrayItemProperties(model.itemForKey(key), item.service, item.object_path,
                                                  {{QStringLiteral("IconThemePath"), path}}));
  };
  setPath(second.path());
  EXPECT_EQ(QUrl(attentionName()).toLocalFile(), second_file);
  const QString before_refresh = attentionName();
  setPath(second.path());
  EXPECT_EQ(QUrl(attentionName()).toLocalFile(), second_file);
  EXPECT_NE(attentionName(), before_refresh);

  setPath(QString{});
  EXPECT_EQ(attentionName(), name);
  EXPECT_FALSE(model.index(0).data(TrayModel::AttentionPixmapUrlRole).toString().isEmpty());
}

TEST(TrayModel, AppIconLookupPreservesExplicitSourcesAndMissingFileFallbacks) {
  const QTemporaryDir directory;
  ASSERT_TRUE(directory.isValid());
  TrayItem item = makeItem(QStringLiteral("org.example.Tray"), QStringLiteral("/StatusNotifierItem"));
  item.icon_theme_path = directory.path();
  const QString key = QStringLiteral("org.example.Tray/StatusNotifierItem");
  TrayModel model;
  model.addItem(item, key);
  const auto iconName = [&] { return model.index(0).data(TrayModel::IconNameRole).toString(); };
  EXPECT_EQ(iconName(), item.icon_name);
  EXPECT_FALSE(model.index(0).data(TrayModel::IconPixmapUrlRole).toString().isEmpty());

  const QString explicit_url = QStringLiteral("file:///tmp/explicit.png");
  item.icon_name = explicit_url;
  model.updateItem(key, item);
  EXPECT_EQ(iconName(), explicit_url);

  const QString outside_name = QDir(directory.path()).dirName() + QStringLiteral("/regular-icon");
  ASSERT_TRUE(imageWithColor(Qt::red).save(directory.filePath(QStringLiteral("regular-icon.png"))));
  item.icon_name = QStringLiteral("../") + outside_name;
  model.updateItem(key, item);
  EXPECT_EQ(iconName(), item.icon_name);
}

TEST(TrayModel, TooltipEngineLoadsNamedIcon) {
  ThemePathScope theme;
  ASSERT_TRUE(QIcon::hasThemeIcon(QStringLiteral("slack-indicator")));
  auto* screen = QGuiApplication::primaryScreen();
  ASSERT_NE(screen, nullptr);
  const auto spec = TooltipSurface::surfaceSpec(screen, 100, 20);
  ASSERT_TRUE(spec.before_load);
  QQmlEngine engine;
  spec.before_load(&engine);
  QQmlComponent component(&engine);
  component.setData(R"(import QtQuick
Image { source: "image://icon/slack-indicator" }
)",
                    QUrl{});
  const std::unique_ptr<QObject> image(component.create());
  ASSERT_NE(image, nullptr) << qPrintable(component.errorString());
  EXPECT_TRUE(QTest::qWaitFor([&] { return image->property("status").toInt() == 1; }));
}

namespace {
class TrayMenuPeer : public QDBusVirtualObject {
 public:
  QString introspect(const QString&) const override { return {}; }

  bool handleMessage(const QDBusMessage& message, const QDBusConnection& connection) override {
    if (message.member() == QStringLiteral("Get")) {
      connection.send(message.createReply(QVariant::fromValue(QDBusVariant(QVariant::fromValue(menu_path)))));
      return true;
    }
    if (message.member() == QStringLiteral("GetLayout")) {
      layouts.append(message);
      return true;
    }
    if (message.member() == QStringLiteral("AboutToShow")) {
      connection.send(message.createReply(false));
      return true;
    }
    if (message.member() == QStringLiteral("ContextMenu")) {
      fallback_calls.append(message.arguments());
      connection.send(message.createReply());
      return true;
    }
    return false;
  }

  QDBusObjectPath menu_path{QStringLiteral("/NO_DBUSMENU")};
  QList<QDBusMessage> layouts;
  QList<QVariantList> fallback_calls;
};
}  // namespace

TEST(TrayModel, RoutesMenuRepliesToTheCurrentClick) {
  const QString connection_name = QStringLiteral("tray-menu-test-peer");
  auto peer_bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, connection_name);
  const auto disconnect = qScopeGuard([&] { QDBusConnection::disconnectFromBus(connection_name); });
  if (!peer_bus.isConnected()) {
    GTEST_SKIP() << "D-Bus session required";
  }
  TrayMenuPeer peer;
  ASSERT_TRUE(peer_bus.registerVirtualObject(QStringLiteral("/TrayTest"), &peer, QDBusConnection::SubPath));
  TrayModel model;
  const QString key = QStringLiteral("menu");
  model.addItem(makeItem(peer_bus.baseService(), QStringLiteral("/TrayTest")), key);

  model.openContextMenu(key, 10, 20);
  ASSERT_TRUE(QTest::qWaitFor([&] { return peer.fallback_calls.size() == 1; }));
  EXPECT_TRUE(peer.layouts.isEmpty());
  EXPECT_EQ(peer.fallback_calls.constLast(), (QVariantList{10, 20}));

  peer.menu_path = QDBusObjectPath(QStringLiteral("/TrayTest/Menu"));
  model.openContextMenu(key, 30, 40);
  ASSERT_TRUE(QTest::qWaitFor([&] { return peer.layouts.size() == 1; }));
  ASSERT_TRUE(peer_bus.send(peer.layouts.constLast().createErrorReply(QDBusError::UnknownObject, "Missing menu")));
  ASSERT_TRUE(QTest::qWaitFor([&] { return peer.fallback_calls.size() == 2; }));
  EXPECT_EQ(peer.fallback_calls.constLast(), (QVariantList{30, 40}));

  model.openContextMenu(key, 50, 60);
  ASSERT_TRUE(QTest::qWaitFor([&] { return peer.layouts.size() == 2; }));
  peer.menu_path = QDBusObjectPath(QStringLiteral("/NO_DBUSMENU"));
  model.openContextMenu(key, 70, 80);
  ASSERT_TRUE(QTest::qWaitFor([&] { return peer.fallback_calls.size() == 3; }));
  auto* stale_client = model.findChild<DbusMenuClient*>();
  ASSERT_NE(stale_client, nullptr);
  QSignalSpy missing(stale_client, &DbusMenuClient::menuObjectMissing);
  ASSERT_TRUE(peer_bus.send(peer.layouts.constLast().createErrorReply(QDBusError::UnknownObject, "Stale menu")));
  ASSERT_TRUE(QTest::qWaitFor([&] { return missing.size() == 1; }));

  peer.menu_path = QDBusObjectPath(QStringLiteral("/TrayTest/Menu"));
  model.openContextMenu(key, 90, 100);
  ASSERT_TRUE(QTest::qWaitFor([&] { return peer.layouts.size() == 3; }));
  auto* client = model.findChild<DbusMenuClient*>();
  ASSERT_NE(client, nullptr);
  QSignalSpy ready(client, &DbusMenuClient::menuReady);
  QDBusArgument child;
  child.beginStructure();
  child << 1 << QVariantMap{{QStringLiteral("label"), QStringLiteral("Open")}};
  child.beginArray(QMetaType::fromType<QDBusVariant>());
  child.endArray();
  child.endStructure();

  QDBusArgument layout;
  layout.beginStructure();
  layout << 0 << QVariantMap{};
  layout.beginArray(QMetaType::fromType<QDBusVariant>());
  layout << QDBusVariant(QVariant::fromValue(child));
  layout.endArray();
  layout.endStructure();
  ASSERT_TRUE(peer_bus.send(peer.layouts.constLast().createReply({1u, QVariant::fromValue(layout)})));
  ASSERT_TRUE(QTest::qWaitFor([&] { return ready.size() == 1; }));
  auto* menu = ready.constFirst().at(0).value<DbusMenuModel*>();
  ASSERT_NE(menu, nullptr);
  EXPECT_EQ(menu->rowCount(), 1);
  EXPECT_EQ(ready.constFirst().at(1).toInt(), 90);
  EXPECT_EQ(ready.constFirst().at(2).toInt(), 100);
  EXPECT_EQ(peer.fallback_calls.size(), 3);
}

TEST(TrayModel, DelayedLayoutCannotDispatchFallbackAfterDismissal) {
  const QString connection_name = QStringLiteral("tray-menu-dismissal-peer");
  auto peer_bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, connection_name);
  const auto disconnect = qScopeGuard([&] { QDBusConnection::disconnectFromBus(connection_name); });
  if (!peer_bus.isConnected()) {
    GTEST_SKIP() << "D-Bus session required";
  }
  TrayMenuPeer peer;
  peer.menu_path = QDBusObjectPath(QStringLiteral("/TrayTest/Menu"));
  ASSERT_TRUE(peer_bus.registerVirtualObject(QStringLiteral("/TrayTest"), &peer, QDBusConnection::SubPath));
  TrayMenuSurface surface;
  TrayModel model;
  model.setMenuSurface(&surface);
  const QString key = QStringLiteral("menu");
  model.addItem(makeItem(peer_bus.baseService(), QStringLiteral("/TrayTest")), key);

  model.openContextMenu(key, 10, 20);
  ASSERT_TRUE(QTest::qWaitFor([&] { return peer.layouts.size() == 1; }));
  surface.hide();
  ASSERT_TRUE(peer_bus.send(peer.layouts.constLast().createErrorReply(QDBusError::UnknownObject, "Stale menu")));

  // Route a second request through the same connection to drain the old reply.
  peer.menu_path = QDBusObjectPath(QStringLiteral("/NO_DBUSMENU"));
  model.openContextMenu(key, 30, 40);
  ASSERT_TRUE(QTest::qWaitFor([&] { return !peer.fallback_calls.isEmpty(); }));
  EXPECT_EQ(peer.fallback_calls, (QList<QVariantList>{{30, 40}}));
}

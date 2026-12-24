#include <QFile>
#include <QTemporaryDir>

#include <algorithm>
#include <gtest/gtest.h>
#include <holonight_shell_config/config_parsers.h>
#include <holonight_shell_config/config_path.h>
#include <holonight_shell_config/config_schema.h>
#include <holonight_shell_config/config_writer.h>
#include <stdexcept>

namespace {

using HoloNight::ShellConfig::MissingDefaults;
using HoloNight::ShellConfig::parseConfigTable;
using HoloNight::ShellConfig::ProductConfig;
using HoloNight::ShellConfig::ProductConfigWriter;
using HoloNight::ShellConfig::resolveProductConfigPath;

TEST(ShellConfigPackageTest, BarLayout) {
  MissingDefaults missing;
  const auto table = toml::parse(R"(
bar.order = ["clock","clock","bad","logo"]
bar.fill_width = "spacer"
bar.logo.enabled = false
bar.statuses.order = ["keyboard_layout","bad","keyboard_layout"]
bar.statuses.bluetooth.enabled = false
weather.show_in_bar = false
)");
  const auto config = parseConfigTable(table, missing);
  auto expected = ProductConfig{}.bar.order;
  expected.move(expected.size() - 1, 0);
  EXPECT_EQ(config.bar.order, expected);
  auto widgets = ProductConfig{}.bar.status_order;
  EXPECT_EQ(widgets.size(), 9);
  widgets.move(8, 0);
  EXPECT_EQ(config.bar.status_order, widgets);
  EXPECT_EQ(config.bar.disabled_statuses, QStringList{"bluetooth"});
  EXPECT_FALSE(config.weather.show_in_bar);
  EXPECT_TRUE(config.bar.disabled.contains("logo"));
  EXPECT_EQ(config.bar.fill_width, "spacer");
  QTemporaryDir dir;
  const auto path = dir.filePath("bar.toml");
  ASSERT_TRUE(ProductConfigWriter::write(config, path));
  EXPECT_EQ(parseConfigTable(toml::parse_file(path.toStdString()), missing).bar, config.bar);
  for (auto source : {"bar.statuses.order = [1]", "bar.statuses.order = 2", "bar.statuses.audio.enabled = 1",
                      "bar.order = [1]", "bar.order = 2", "bar.fill_width = 'logo'"})
    EXPECT_FALSE(HoloNight::ShellConfig::validateConfigTable(toml::parse(source)).empty());
}

TEST(ShellConfigPackageTest, ProductPathPrefersXdgConfigHome) {
  EXPECT_EQ(resolveProductConfigPath({{QStringLiteral("XDG_CONFIG_HOME"), QStringLiteral("/xdg")},
                                      {QStringLiteral("HOME"), QStringLiteral("/home/test")}}),
            QStringLiteral("/xdg/holonight/config.toml"));
}

TEST(ShellConfigPackageTest, ProductPathFallsBackToHomeConfig) {
  EXPECT_EQ(resolveProductConfigPath({{QStringLiteral("XDG_CONFIG_HOME"), QString()},
                                      {QStringLiteral("HOME"), QStringLiteral("/home/test")}}),
            QStringLiteral("/home/test/.config/holonight/config.toml"));
}

TEST(ShellConfigPackageTest, ProductPathIsEmptyWithoutResolvableBase) {
  EXPECT_TRUE(resolveProductConfigPath({}).isEmpty());
  EXPECT_TRUE(
      resolveProductConfigPath({{QStringLiteral("XDG_CONFIG_HOME"), QString()}, {QStringLiteral("HOME"), QString()}})
          .isEmpty());
}

TEST(ShellConfigPackageTest, LegacyAppearanceTableIsInert) {
  const auto table = toml::parse(R"(
[appearance]
ui_font = "Legacy Font"
transparency = 12

[bar.workspaces]
count = 7
)");

  MissingDefaults missing;
  const ProductConfig config = parseConfigTable(table, missing);

  EXPECT_EQ(config.bar_workspaces.count, 7);
}

TEST(ShellConfigPackageTest, CanonicalWriterOmitsLegacyAppearanceTable) {
  QTemporaryDir directory;
  ASSERT_TRUE(directory.isValid());
  const QString path = directory.filePath(QStringLiteral("config.toml"));

  ASSERT_TRUE(ProductConfigWriter::write(ProductConfig{}, path));

  QFile file(path);
  ASSERT_TRUE(file.open(QIODevice::ReadOnly | QIODevice::Text));
  const QByteArray contents = file.readAll();
  EXPECT_FALSE(contents.contains("[appearance]"));
  EXPECT_FALSE(contents.contains("[theme]"));
  EXPECT_TRUE(contents.contains("[bar.workspaces]"));
}

}  // namespace

TEST(ShellConfigPackageTest, TaskbarDefaultsAndRoundTrip) {
  MissingDefaults missing;
  const auto defaults = parseConfigTable(toml::table{}, missing);
  EXPECT_TRUE(defaults.taskbar.enabled);
  EXPECT_TRUE(defaults.taskbar.grouped);
  EXPECT_TRUE(defaults.taskbar.overview_access);
  EXPECT_FALSE(defaults.taskbar.desktop_menu);
  auto config = defaults;
  config.taskbar = {.enabled = false, .grouped = false, .overview_access = false, .desktop_menu = true};
  QTemporaryDir directory;
  const auto path = directory.filePath("config.toml");
  ASSERT_TRUE(ProductConfigWriter::write(config, path));
  EXPECT_EQ(parseConfigTable(toml::parse_file(path.toStdString()), missing).taskbar, config.taskbar);
}

TEST(ShellConfigPackageTest, SchemaRejectsKnownInvalidValuesAndCollections) {
  const std::vector<std::string> invalid_documents{
      "[bar.workspaces]\ncount = 99\n",
      "[bar.taskbar]\nenabled = 1\n",
      "weather = false\n",
      "[weather]\nlatitude = 91.0\n",
      "[weather]\nprovider = 'unknown'\n",
      "[background]\nimages = ['one', 2]\n",
      "[calendar.caldav.work]\nurl = 'https://example.com'\n",
      "[tray.icon_overrides.app]\nicon = 'app'\n",
      "[[widget]]\ntype = 'clock'\nshow_seconds = 1\n",
      "[[widget]]\ntype = 'mpris'\npause_hide_minutes = 0\n",
      "[osd]\nposition = 'unknown'\n",
  };
  for (const auto& bytes : invalid_documents) {
    SCOPED_TRACE(bytes);
    const auto snapshot = HoloNight::Config::parseDocument(bytes);
    ASSERT_TRUE(snapshot);
    EXPECT_FALSE(HoloNight::ShellConfig::decodeDocument(*snapshot.value));
    EXPECT_FALSE(
        HoloNight::Config::validateDocument(*snapshot.value, HoloNight::ShellConfig::documentSchema()).empty());
    MissingDefaults missing;
    EXPECT_THROW(static_cast<void>(parseConfigTable(toml::parse(bytes), missing)), std::invalid_argument);
  }
}

TEST(ShellConfigPackageTest, SparseEditingPreservesUnknownContentAndResetUsesDefaults) {
  using namespace HoloNight::Config;
  const auto snapshot = parseDocument("# keep\n[bar.workspaces]\ncount = 7 # explicit\n[future]\nvalue = 'kept'\n");
  ASSERT_TRUE(snapshot);
  const auto reset = patchDocument(
      *snapshot.value, {{.key = {"bar", "workspaces", "count"}, .baseline = std::int64_t{7}, .pending = std::nullopt}},
      HoloNight::ShellConfig::documentSchema());
  ASSERT_EQ(reset.status, SaveStatus::Success);
  ASSERT_TRUE(reset.snapshot);
  EXPECT_NE(reset.snapshot->revision.bytes.find("# explicit"), std::string::npos);
  EXPECT_NE(reset.snapshot->revision.bytes.find("value = 'kept'"), std::string::npos);
  const auto config = HoloNight::ShellConfig::decodeDocument(*reset.snapshot);
  ASSERT_TRUE(config);
  EXPECT_EQ(config.value->bar_workspaces.count, ProductConfig{}.bar_workspaces.count);
}

TEST(ShellConfigPackageTest, ExportedMetadataSharesDefaultAndRangeDeclarations) {
  const auto& fields = HoloNight::ShellConfig::settingMetadata();
  const auto field = std::ranges::find_if(
      fields, [](const auto& item) { return item.key == HoloNight::Config::KeyPath{"bar", "workspaces", "count"}; });
  ASSERT_NE(field, fields.end());
  ASSERT_TRUE(field->default_value);
  EXPECT_EQ(std::get<std::int64_t>(*field->default_value), ProductConfig{}.bar_workspaces.count);
  EXPECT_EQ(field->minimum, HoloNight::ShellConfig::BarWorkspacesConfig::kMinCount);
  EXPECT_EQ(field->maximum, HoloNight::ShellConfig::BarWorkspacesConfig::kMaxCount);
}

TEST(ShellConfigPackageTest, TemperatureMetadataRetainsTheSettingsKelvinChoice) {
  const auto snapshot = HoloNight::Config::parseDocument("[weather]\ntemp_unit = 'kelvin'\n");
  ASSERT_TRUE(snapshot);
  const auto decoded = HoloNight::ShellConfig::decodeDocument(*snapshot.value);
  ASSERT_TRUE(decoded);
  EXPECT_EQ(decoded.value->weather.temp_unit, QStringLiteral("kelvin"));
}

TEST(ShellConfigPackageTest, BackgroundConnectorResolutionAndRoundTrip) {
  MissingDefaults missing;
  auto config = parseConfigTable(toml::parse(R"(
[background]
images = ["first", "fallback"]
monitor_images = [{connector="DP-3",path="~/wall.jpg"}, {connector="eDP-1",path=""}]
)"),
                                 missing);
  auto& bg = config.background;
  for (const QStringList& screens :
       {QStringList{"eDP-1", "DP-3"}, QStringList{"eDP-1"}, QStringList{"DP-3", "eDP-1"}}) {
    for (int i = 0; i < screens.size(); ++i)
      EXPECT_EQ(bg.resolveImage(screens[i], i), screens[i] == "DP-3" ? QDir::homePath() + "/wall.jpg" : QString{});
  }
  EXPECT_EQ(bg.resolveImage("dp-3", 0), "fallback");
  bg.images.clear();
  EXPECT_TRUE(bg.resolveImage("HDMI-1", 0).isEmpty());
  bg.monitor_images["quote\""] = "a\\b\n\t\"";
  QTemporaryDir dir;
  const auto path = dir.filePath("wall.toml");
  ASSERT_TRUE(ProductConfigWriter::write(config, path));
  EXPECT_EQ(parseConfigTable(toml::parse_file(path.toStdString()), missing).background, bg);
}

TEST(ShellConfigPackageTest, RejectsMalformedBackgroundMappings) {
  MissingDefaults missing;
  for (const auto* value :
       {"1", "[1]", "[{connector='',path='a'}]", "[{connector=1,path='a'}]", "[{connector='X'}]", "[{path='a'}]",
        "[{connector='X',path=1}]", "[{connector='X',path='a'},{connector='X',path='b'}]"}) {
    EXPECT_THROW((void)parseConfigTable(toml::parse(std::string("background.monitor_images=") + value), missing),
                 std::invalid_argument);
  }
}

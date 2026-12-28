#include <IcsProvider.h>
#include <holonight_shell_config/config_schema.h>

int main() {
  IcsProvider feed({.account_name = "fixture", .url = "https://example.org", .label = {}});
  if (feed.providerType() != "ics") return 1;
  const auto snapshot = HoloNight::Config::parseDocument(
      "bar.workspaces.count = 7\nbackground.monitor_images = [{connector='DP-3',path='wall'}]\n");
  if (!snapshot) {
    return 1;
  }
  const auto config = HoloNight::ShellConfig::decodeDocument(*snapshot.value);
  return config && config.value->background.resolveImage("DP-3", 1) == "wall" &&
                 config.value->bar_workspaces.count == 7 && !HoloNight::ShellConfig::settingMetadata().empty()
             ? 0
             : 1;
}

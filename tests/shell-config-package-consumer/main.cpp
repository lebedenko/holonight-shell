#include <IcsProvider.h>
#include <holonight_shell_config/config_schema.h>

int main() {
  IcsProvider feed({.account_name = "fixture", .url = "https://example.org", .label = {}});
  if (feed.providerType() != "ics") return 1;
  const auto snapshot = HoloNight::Config::parseDocument(
      "bar.workspaces.count = 7\nbackground.monitor_images = [{connector='DP-3',path='wall'}]\n"
      "[calendar.ics.fixture]\nhostname='example.org'\nurl_keyring_key='fixture'\ncolors=['default=#123456']\n");
  if (!snapshot) {
    return 1;
  }
  const auto config = HoloNight::ShellConfig::decodeDocument(*snapshot.value);
  return config && config.value->calendar.ics_accounts.size() == 1 &&
                 config.value->calendar.ics_accounts.first().url.isEmpty() &&
                 config.value->calendar.ics_accounts.first().url_keyring_key == "fixture" &&
                 CalendarColors::resolve("ics:fixture", "default", {},
                                         config.value->calendar.ics_accounts.first().colors) == "#123456" &&
                 config.value->background.resolveImage("DP-3", 1) == "wall" &&
                 config.value->bar_workspaces.count == 7 && !HoloNight::ShellConfig::settingMetadata().empty()
             ? 0
             : 1;
}

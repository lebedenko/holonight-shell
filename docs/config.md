# Configuration

HoloNight uses two independent TOML documents below `$XDG_CONFIG_HOME/holonight` (or `~/.config/holonight` when
`XDG_CONFIG_HOME` is unset):

- `appearance.toml` owns global toolkit appearance and is read-only to Shell. `HOLONIGHT_APPEARANCE_FILE` may
  replace its path for tests and controlled launches.
- `config.toml` owns Shell product behavior. Appearance and legacy theme tables in this file are inert.

Missing appearance uses shared defaults without creating a file. A present invalid appearance is rejected as a
complete document; during live reload Shell retains its last-known-good appearance.

```toml
version = 1

[theme]
scheme = "holonight-dark"
accent = "blue"

[typography]
ui_family = "Inter"
ui_size = 12
monospace_family = "JetBrains Mono"
monospace_size = 12
title_family = "Audiowide"
title_size = 10
display_family = "Rajdhani"
display_size = 24

[icons]
theme = "HoloNight"
fallback = "Papirus"
cursor = "default"

[layout]
scale = 1.0

[shape]
style = "inherit"
scale = 1.0
# base_radius and base_chamfer are optional
```

All displayed fields except the two shape base overrides are required in a persisted v1 appearance document.
Unknown, missing, duplicate, incorrectly typed, and out-of-range fields reject the whole document.
Sparse v2 documents are also supported: missing known values use defaults, unknown fields are preserved and
reported as warnings, and invalid known values reject the document. Version metadata does not alter the effective
appearance model. Unsupported versions remain read-only. Settings first-save upgrades are coordinated separately.

Shell uses sparse product overrides. Missing values use typed defaults without creating a file or writing keys.
Invalid known values reject the whole document with diagnostics; the running Shell retains its last valid values.
At startup, errors use defaults. Removing an assignment resets its override. Unknown fields remain inert.

Changes are watched and reloaded after a 200 ms debounce. If the file contains invalid TOML or known invalid values, the previous valid
configuration remains active.

Use **Settings → Bar → Sections** to arrange the same bar on every output.
Each section defaults to enabled. Use `[bar.<id>]` with `enabled = false` to hide
one, except for Weather, which uses `weather.show_in_bar`, and Spacer, which
cannot be disabled. The example shows the default order. Unknown and duplicate
IDs are logged and skipped. Missing IDs follow in default order.

Set `fill_width` to `active_window`, `taskbar` (labwc), or `spacer`. Hyprland
uses Active Window for a saved Taskbar preference. If the resulting section
is hidden or unavailable, Spacer expands in its saved position. A
non-filling window section uses up to 320 logical units. Disabling all sections
keeps the bar's screen reservation.

```toml
[bar]
order = ["logo", "workspaces", "taskbar", "active_window", "spacer",
         "player", "weather", "statuses", "systemtray", "clock"]
fill_width = "active_window"

[bar.logo]
enabled = true
```

Expand **Statuses** in Settings to arrange its widgets separately. The same
order rules apply within the group. All nine widgets default to enabled in
the order below. The example hides Bluetooth while leaving its service
available elsewhere. The frame disappears when no enabled widget is available.

```toml
[bar.statuses]
enabled = true
order = ["package_updates", "network", "bluetooth", "storage", "headset",
         "audio", "battery", "notifications", "keyboard_layout"]

[bar.statuses.bluetooth]
enabled = false
```

```toml
[bar.workspaces]
count = 5 # accepted: 3-10

[bar.systemtray]
max_items = 3 # accepted: 2-5

[tray.icon_overrides]
# [tray.icon_overrides.slack]
# id = "Slack_status_icon_1"
# icon = "slack-indicator"
# attention_icon = "slack-indicator"

[background]
images = [] # ordered paths, empty = solid surfaceVariant fill
monitor_images = [] # optional, e.g. [{ connector = "DP-3", path = "~/Pictures/external.jpg" }]

[logo]
# file = "~/my-logo.svg" # overrides the topbar logo; ignored with a warning if unreadable
generic = false           # true = always show the generic tux logo instead of the distro logo

[weather]
provider = "open-meteo" # or openweathermap, which requires api_key
location_source = "manual" # or auto, which requires geo_api_key
city = "Lviv"
country = "Ukraine"
api_key = "" # required only for OpenWeatherMap
geo_api_key = "" # ipgeolocation.io key required for automatic mode
# latitude = 49.83968 # uncomment to pin location and skip IP geolocation
# longitude = 24.02972
units = "metric" # metric | imperial | standard
lang = "en"
refresh_interval = 600 # seconds; must be > 0

[notifications]
default_timeout_ms = 5000 # auto-dismiss delay for normal/low urgency; must be > 0
max_visible = 3 # concurrent on-screen toast groups per monitor; accepted: 1-10

[osd]
enabled = true            # master switch for the on-screen display
timeout = 1500            # ms the OSD stays visible after the last update; accepted: 300-10000
position = "center-bottom" # same nine anchors as desktop widgets

[osd.volume]
enabled = true

[osd.brightness]
enabled = true

[osd.keyboard_layout]
enabled = true

[widgets]
margin = 32 # logical px between widgets and screen edges; top adds the bar height

[[widget]]
type = "time-to-event"
title = "New Year"
deadline = "2027-01-01T00:00:00" # ISO 8601 date or datetime, interpreted in local time
position = "center-bottom"       # one of the nine anchors; default center-center
monitors = []                    # output names, e.g. ["DP-1"]; empty = all monitors
show_seconds = true              # tick every second; false = per-minute, no seconds field
enabled = true                   # false = defined but not shown (applies to any widget type)

[[widget]]
type = "clock"
position = "center-center"
show_seconds = true              # false = HH:mm only, ticks per minute
date_format = ""                 # Qt date pattern; empty = "dddd, d MMMM yyyy"
locale = ""                      # BCP-47 tag, e.g. "de_DE"; empty = system locale
```

Tray icon overrides replace D-Bus-provided tray pixmaps with theme icons. Match by stable SNI `id` when available;
`service`, `object_path`, and `title` are optional fallbacks. `icon` must resolve through the current icon theme or the
override is ignored. `attention_icon` is optional and is used when the item reports `NeedsAttention`.

With no named assignments, `background.images` follows Qt screen order. Extra monitors repeat the last
path and extra paths stay unused. With any `background.monitor_images` entries, Shell first looks up
the exact, case-sensitive Qt connector name. Every unmatched display uses the last path in `images`
regardless of screen order. Each record requires a unique nonempty connector and a string path.

```toml
[background]
images = ["~/Pictures/default.jpg"]
monitor_images = [
  { connector = "eDP-1", path = "~/Pictures/laptop.jpg" },
  { connector = "DP-3", path = "" }
]
```

Use absolute paths or `~/` and formats supported by `QImageReader`. An empty path explicitly selects
the solid `surfaceVariant` color, as does a missing fallback or an image that fails to load. Shell
refreshes on monitor changes and crossfades wallpaper changes at runtime. Invalid edits leave the
last valid configuration active.

The topbar logo is resolved once at startup, in order: `logo.file` (if it exists and is readable; otherwise a
warning is logged and this step is skipped) > `logo.generic` (shows the bundled generic tux logo) > a static
distro-ID alias table mapped against `/etc/os-release` > the pre-existing `/usr/share/pixmaps` / icon-theme
fallback. Bundled and distro-mapped logos are tinted to the active theme color; a `logo.file` override renders
as-is, untinted. Unlike every other section, `[logo]` is not watched for live reload — changes only take effect
on the next shell restart.

Weather settings reload after Settings **Save** or external document edits. Set `provider` to
`"open-meteo"` (no weather key) or `"openweathermap"` (`api_key` required). In `location_source = "manual"`,
set both optional coordinates (zero is valid), or a city with optional country for geocoding. Settings
searches cities on Enter and stages a selected result's name, country and coordinates; entering a
validated `latitude, longitude` pair stages coordinates directly. In `location_source = "auto"`,
`geo_api_key` from ipgeolocation.io is required and inactive manual values are ignored and retained.

`temp_unit` accepts `celsius`, `fahrenheit`, `kelvin`; `wind_unit` accepts `kmh`, `ms`, `mph`, `knots`;
`pressure_unit` accepts `hpa`, `mmhg`, `inhg`, `bar`. These and `show_in_bar`, `compact_mode`,
`show_feels_like`, `show_location` apply immediately without fetching again. Compact mode displays
only the bar icon and temperature. `refresh_interval` reschedules polling; provider, location,
credentials and language changes cancel and replace requests. Idle/lid pauses remain effective.

Legacy documents without `provider` use OpenWeatherMap. Without `location_source`, a coordinate
pair takes precedence over IP fallback. Missing individual unit fields inherit `units`: metric =
Celsius/km/h, imperial = Fahrenheit/mph, standard = Kelvin/m/s. Pressure defaults to hPa.
`lang` localizes geocoding names and OpenWeatherMap conditions; Open-Meteo conditions use English.
Versioned, provider/location-specific caches support offline startup; old incompatible caches are
ignored. Open-Meteo AQI is unavailable; moon presentation uses the existing moon calculator.
See the [design](sdd/weather-settings-sync.md).

Notifications are served by the in-process freedesktop notification daemon. `notifications.default_timeout_ms`
sets the auto-dismiss delay for normal/low urgency notifications; critical notifications stay until dismissed.
`notifications.max_visible` limits concurrent on-screen toast groups per monitor and must be in the accepted range.

Notifications from the same app share a live toast on each monitor. The shell uses the
normalized `desktop-entry` hint when present, then the trimmed app name. Notifications
without either identifier have their own toast. The collapsed toast shows the newest
critical entry if there is one, or the newest entry otherwise. Use the count button to
expand the group and scroll through its live entries. Each entry has its own actions,
close button, and expiry time. The collapsed close button dismisses the group. Hovering
over the toast pauses every member's timer, including for entries that arrive during hover.

The on-screen display is a transient overlay that reports volume, brightness, and keyboard-layout changes. It is
event-driven: no surface exists until the first displayable change, so nothing appears at login. `osd.enabled = false`
is a master switch — no surface is ever created. Each channel can be turned off independently with
`[osd.volume]`, `[osd.brightness]`, or `[osd.keyboard_layout]`; a disabled channel is not observed at all, and
disabling one does not affect the others. `osd.timeout` is the delay after the *last* update, so a rapid series of
changes keeps the OSD on screen and hides once, `osd.timeout` ms after the series ends. `osd.position` uses the same
nine anchor names as desktop widgets; an unrecognized name rejects the document.
Out-of-range `osd.timeout` values reject the document. All `[osd]` keys are
watched and applied live.

The OSD opens on the focused monitor, resolved per event — moving focus between outputs routes the *next* event
without any teardown — and falls back to the primary monitor when nothing is focused yet. It sets an empty input
region, so clicks pass through to the window underneath. Two suppression rules avoid redundant overlays: no volume
OSD while the topbar audio popup is open, and no brightness OSD while the sidebar's Quick Settings tab is open,
because both already display the value being changed. Keyboard-layout changes are never suppressed. For the first
two seconds after startup the OSD stays silent, so services settling into their initial state do not flash an
overlay.

Desktop widgets are declared as a TOML array of tables — one `[[widget]]` entry each — plus the shared
`[widgets]` table. Each widget is targeted by monitor *output name* (`monitors = ["DP-1"]`); an empty or omitted
list means all monitors, and a configured name that is not currently connected is honored on hotplug (warned once).
With a connected compositor that supports occupancy (including Hyprland and Sway), widget content renders only
while its monitor's visible workspace has no windows. Its presentation timer stops when occupancy hides all of
that widget's surfaces, and content refreshes before reveal. On labwc and other backends without occupancy, or
when compositor integration is disconnected or absent, content stays visible on the bottom layer and application
windows naturally cover it. Unknown occupancy is not treated as an empty workspace; capability recovery restores
occupancy-based visibility. Covered widgets may continue updating, since window coverage does not suspend timers.
The surface is cached across these transitions, so toggling is instant. `position` is one of nine anchors and is
global across a widget's monitors;
top-anchored positions are offset below the bar by `margin`. `enabled = false` (any widget type) keeps the
definition but creates no surface, and such a widget does not block a position. If two widgets claim the same
`(monitor, position)`, the one earlier in config order wins on that monitor and the other is dropped there
(warned once). The document is rejected if a widget type, position, field type or range is invalid. Enabled `time-to-event`
widgets require a non-empty title and valid deadline; disabled countdowns may retain incomplete drafts.

`time-to-event` deadlines parse as ISO 8601: a date-only value means `00:00:00`; the event-date label shows the
time only when the deadline carried one. `clock` shows a 24-hour `HH:mm` with smaller inline seconds (omitted, and
ticking per minute, when `show_seconds = false`) over a date row; `date_format` is a Qt date pattern (empty =
`dddd, d MMMM yyyy`) and `locale` is a BCP-47 tag (empty = system locale). An unrecognized `locale` or an empty
`date_format` result falls back (system locale / default pattern) with a one-time warning. Widget changes rebuild
live; new monitors are picked up on hotplug.
On labwc, use the existing native `ToggleShowDesktop` action (Super+D) to reveal widgets; no shortcut or session
configuration changes are needed. Countdown completion and media player availability/pause-timeout rules still apply.

| Key | Default | Accepted values |
|---|---:|---|
| `bar.workspaces.count` | `5` | Integer from `3` to `10` |
| `bar.systemtray.max_items` | `3` | Integer from `2` to `5` |
| `tray.icon_overrides.<name>.id` | unset | Stable SNI item id |
| `tray.icon_overrides.<name>.icon` | unset | Existing theme icon name |
| `tray.icon_overrides.<name>.attention_icon` | unset | Existing theme icon name for `NeedsAttention` |
| `background.monitor_images` | `[]` | Array of connector and path records |
| `background.images` | `[]` | Array of image paths (absolute or `~/`-prefixed) |
| `logo.file` | unset | Path to an image (absolute or `~/`-prefixed); ignored with a warning if unreadable |
| `logo.generic` | `false` | Boolean; `true` = always show the generic tux logo |
| `weather.provider` | `"open-meteo"` in new files | `"open-meteo"` or `"openweathermap"`; absent legacy key infers OpenWeatherMap |
| `weather.location_source` | `"manual"` in new files | `"manual"` or `"auto"`; absent legacy key uses coordinates first |
| `weather.temp_unit` | `"celsius"` | Temperature display; legacy units fallback when absent |
| `weather.wind_unit` | `"kmh"` | Wind display; legacy units fallback when absent |
| `weather.pressure_unit` | `"hpa"` | Pressure display |
| `weather.show_in_bar` | `true` | Bar visibility with width animation |
| `weather.compact_mode` | `false` | Bar icon and temperature only |
| `weather.show_feels_like` | `true` | Feels-like in popup and tooltip |
| `weather.show_location` | `true` | Location in popup and tooltip |
| `weather.api_key` | `""` | OpenWeatherMap API key; required only for that provider |
| `weather.geo_api_key` | `""` | IP geolocation API key required in automatic mode |
| `weather.latitude` | unset | Optional floating-point latitude |
| `weather.longitude` | unset | Optional floating-point longitude |
| `weather.city` | unset | Manual city to resolve when coordinates are absent |
| `weather.country` | unset | Optional display country |
| `weather.units` | `"metric"` | `"metric"`, `"imperial"`, or `"standard"` |
| `weather.lang` | `"en"` | Geocoding and OpenWeatherMap language code |
| `weather.refresh_interval` | `1800` | Positive integer seconds |
| `notifications.default_timeout_ms` | `5000` | Positive integer milliseconds |
| `notifications.max_visible` | `3` | Integer from `1` to `10` |
| `osd.enabled` | `true` | Boolean; `false` = no OSD surface is ever created |
| `osd.timeout` | `1500` | Integer milliseconds from `300` to `10000` (validated) |
| `osd.position` | `"center-bottom"` | One of the nine anchor names |
| `osd.volume.enabled` | `true` | Boolean; `false` = volume changes show no OSD |
| `osd.brightness.enabled` | `true` | Boolean; `false` = brightness changes show no OSD |
| `osd.keyboard_layout.enabled` | `true` | Boolean; `false` = layout changes show no OSD |
| `widgets.margin` | `32` | Non-negative integer (logical px) |
| `widget[].type` | required | `"time-to-event"`, `"clock"` or `"mpris"` |
| `widget[].position` | `"center-center"` | One of the nine anchor names |
| `widget[].monitors` | `[]` | Array of output names; empty = all monitors |
| `widget[].enabled` | `true` | Boolean; `false` = defined but not shown |
| `widget[].title` | required (`time-to-event`) | String (non-empty) |
| `widget[].deadline` | required (`time-to-event`) | ISO 8601 date or datetime (local time) |
| `widget[].show_seconds` | `false` (`time-to-event`) / `true` (`clock`) | Boolean |
| `widget[].date_format` | `""` (`clock`) | Qt date pattern; empty = `dddd, d MMMM yyyy` |
| `widget[].locale` | `""` (`clock`) | BCP-47 tag; empty = system locale |

## AI chat keybind

The shell control socket can toggle the standalone `holonight-chat` quick panel.
An empty monitor argument targets the currently focused monitor:

```ini
bind = SUPER, A, exec, printf 'chat:toggle:' | nc -N -U "$XDG_RUNTIME_DIR/holonight-shell/control.sock"
```

Use an explicit output name when fixed routing is preferred:

```ini
bind = SUPER, A, exec, printf 'chat:toggle:DP-5' | nc -N -U "$XDG_RUNTIME_DIR/holonight-shell/control.sock"
```

The `holonight-chat` D-Bus service file must be installed so the first toggle can
activate the application when it is not already running.

# HoloNight Shell

For current build, test, container acceptance and provider workflows, see [DEVELOPMENT.md](DEVELOPMENT.md).

A dark, holographic Wayland shell for Hyprland. Built with C++23 and Qt6/QML.

HoloNight is designed around TokyoNight Storm colors, thin HUD geometry, and restrained neon. Dark structure first — glow communicates state, not decoration.

## Implemented

### Top bar

| Section | Description |
|---|---|
| Distro logo | Reads `/etc/os-release`, resolves icon from XDG theme |
| Workspaces | `ext-workspace-v1` protocol + Hyprland IPC sync; per-state glow (active, urgent, occupied) |
| Active window | Per-monitor tracking via Hyprland IPC; category icon from XDG desktop files; gradient fade on truncated titles |
| Media (MPRIS) | Now-playing pill for any `org.mpris.MediaPlayer2.*` player — app icon, artist—title (gradient fade on truncation), and play/pause/next/previous controls gated by the active player's reported capabilities. Auto-selects the most recently active Playing player, falling back to Paused; collapses to zero width when no player is present. Commands are fire-and-forget over D-Bus — controls reflect the real player state only after it reports back, never optimistically |
| Network | Wi-Fi strength, wired and disconnected icons. The VPN indicator appears only for active NetworkManager connections of type `vpn` or `wireguard`. Hover for SSID and signal strength. In the popup, Ethernet shows IP address and link speed side by side. Wi-Fi also shows signal strength and band. The password prompt stays tied to the selected access point. If it disappears, select a network again. Select **Rescan** to refresh nearby networks. The refresh icon rotates beside **Scanning…** while existing results stay visible. If the scan fails or times out, the popup shows the error and you can retry. |
| Headset | Battery and device controls for powered or charging [HeadsetControl devices](#headset-control) |
| Audio | Low, medium, high and muted volume icons via PipeWire/PulseAudio-compatible control (libpulse). Hover for the exact percentage or scroll to adjust by 5%. |
| Battery | Vertical charge icon in 10% steps and a charging variant via UPower D-Bus. Hover for the exact percentage. The bar icon pulses once when charging or discharging begins or when the low or critical warning changes, then holds its status glow. |
| Keyboard layout | Select a layout on Hyprland with a click or arrow keys and Enter or Space. Configured Vim navigation also works. Sway and labwc show the current layout read-only. |
| System tray | StatusNotifierItem (SNI) protocol with support for app-provided icon directories; violet attention badge pulses once when a visible item becomes urgent, then holds steady |
| Weather | Open-Meteo or OpenWeatherMap current/details/hourly/daily forecasts and graphs. Saved/external settings update live. Manual city/coordinates or explicit IP geolocation; provider/location-specific offline cache |
| Clock | Time (`HH:mm`) and date (`ddd d MMM`) with Rajdhani font; click opens the right sidebar |
| Session | Canvas-drawn power button (top bar); session actions (lock, log out, sleep, reboot, shut down) are in the right sidebar |
| Status popups | Click a status widget such as Weather, Network, or Audio to open a positioned popup below the widget (notch aligned to widget center, per-id sizing) via `StatusPopupSurface`; Left-click empty bar space or another bar control to dismiss the popup. The clicked control still acts, so the clock opens the sidebar and another status widget opens its popup. Re-click the active widget, click below the bar outside the popup, or press Esc to dismiss it. The Audio popup is a mini-pavucontrol (Output / Input / Applications tabs with per-row mute + volume slider, click-row-to-set-default, and a Master Volume bar). The Battery popup shows charge percentage, a fill bar, charging state, time to empty or full, and health and cycle count when available. |
| Tooltips | 450 ms hover-delay tooltips on every widget via `TooltipSurface` |
| Notifications | In-process freedesktop notification daemon (owns `org.freedesktop.Notifications`); HUD-styled toasts grouped by app on the focused monitor with actions, body markup (`<b>/<i>/<u>/<a>`), toast accents (critical red, HoloNight agent blue, chat violet, otherwise cyan), hover-pause timeouts, replace semantics, and a per-monitor critical-priority overflow queue (`max_visible`, default 3). Critical notifications (urgency=2) are persistent until dismissed and always bypass DND. Configurable via `[notifications]`. The topbar bell switches to its unread icon until all notifications are read. Hover for the unread count and application names. Click the bell to open the sidebar. History is persisted to `~/.local/state/holonight/notifications/history.json` (XDG_STATE_HOME). Dismissed notifications are never stored. Configurable via `[notifications.history]`. If another notification daemon already owns the bus name at startup, a diagnostic appears in Settings → Notifications |

Expand **Settings → Bar → Sections → Statuses** to reorder or hide widgets on
all monitors. The [bar configuration](docs/config.md) preserves preferences
for disconnected devices and hides the frame when no widgets are visible.

Status widgets occupy 44 × 44 slots with a 2 px gap between them. The icon or layout code grows on hover and compresses on press.
The frame stays selected while its popup is open. A violet outline and glow fade in over 300 ms and out over
900 ms when the unread count rises or the number of connected Bluetooth devices, removable drives or pending
package updates changes. Bluetooth uses separate disabled, enabled and connected icons.

Tray menus fit their visible rows and scroll when the available display space is too short. Submenus fade in
beside the parent menu when the display has room.

### Headset control

Install [HeadsetControl](https://github.com/Sapd/HeadsetControl) 4.3.0 or a compatible version on the shell's PATH and restart the shell. This dependency is optional. Install the package's udev rules and reconnect the receiver if your desktop user lacks HID access. Run `headsetcontrol --timeout 1500 -o json` as that user to check access.

The headset icon appears before Audio when a device reports an available or charging battery. The shell checks every 15 seconds. Hover for battery life or click to select a headset, see charging estimates and adjust supported settings. Sidetone applies on release. Auto-off accepts 1–90 minutes or Never. Choose a named preset or expand the custom equalizer and click Apply. Reset draft discards pending band edits.

Devices without read-back, including the Logitech G PRO X 2 LIGHTSPEED, show Unknown until a command succeeds. Last sent values are forgotten on disconnect or restart and are never reapplied. Custom EQ requires known band limits. Devices sharing a USB vendor and product ID appear as one target.

### Wallpaper

A full-screen surface on the `wlr-layer-shell` background layer, behind the bar. Use [`background.monitor_images`](docs/config.md) to assign wallpapers by connector. Unassigned connectors use the last path in `background.images`. Without named assignments, paths follow Qt screen order and the last path repeats for extra monitors. Images are cropped to fill (`PreserveAspectCrop`), and runtime config changes crossfade to the new wallpaper. With no image (or a path that fails to load) the surface falls back to the `surfaceVariant` theme color.

### Desktop widgets

Non-interactive widgets on the `wlr-layer-shell` `bottom` layer (above the wallpaper, below windows), configured as `[[widget]]` entries. Each widget is anchored to one of nine positions (`left-top`, `center-top`, `right-top`, `left-center`, `center-center`, `right-center`, `left-bottom`, `center-bottom`, `right-bottom`) with a uniform `[widgets] margin`; top-anchored widgets clear the bar automatically. Target specific monitors by output name (`monitors = ["DP-1"]`) or leave the list empty for all monitors — unknown names are honored on hotplug. With a connected compositor that supports occupancy (including Hyprland and Sway), widget content is shown only while its monitor's visible workspace is empty. On labwc and other backends without occupancy, or while compositor integration is disconnected or absent, content stays visible on the bottom layer so application windows naturally cover it. Surfaces are cached across visibility changes and content refreshes before reveal. If two widgets claim the same position on the same monitor, the earlier one in config order wins (the loser is dropped on that monitor with a single warning). Any widget can be turned off in place with `enabled = false` (it creates no surface and no longer blocks a position). Three widget types exist today:

- `time-to-event` — a title, a glowing adaptive countdown (`12d 04h 37m`, or with `show_seconds`, `…37m 12s`; `Now` once reached), and the event date below.
- `clock` — a large 24-hour `HH:mm` with smaller inline glowing seconds (`HH:mm:ss`, the seconds at half size) over a localized date row (`Sunday, 8 June 2026` by default). Optional `date_format` (Qt date pattern) and `locale` (BCP-47) keys; `show_seconds = false` drops the seconds and ticks per minute.
- `mpris` — a large "now playing" panel (artwork, title/artist/album, progress bar, elapsed/duration, player icon) mirroring whichever player the topbar Media pill shows. Artwork uses a bundled media placeholder when empty or unresolvable (`file://`, `http(s)://`, and inline base64 `data:` artwork URLs are supported); the player identity remains a separate icon badge. Dims when the player pauses and fades out entirely after `pause_hide_minutes` (default 10) of continuous pause; resuming playback or switching the active player resets that timer.

Occupancy loss enables the visible fallback; recovery restores occupancy-based visibility. Covered widgets may continue updating: window coverage does not suspend timers. On labwc, the existing native `ToggleShowDesktop` action (Super+D) reveals the widgets without any shortcut changes.

### On-screen display (OSD)

A transient overlay on the `wlr-layer-shell` `overlay` layer that reports volume, brightness, and keyboard-layout changes. Level channels (volume, brightness) render an icon, a channel label, a progress bar, and a percentage; the keyboard-layout channel renders the short layout code large (`EN`) with the full name below it and no bar. Muted audio dims the bar and reads `Muted` while the fill stays at the real volume, so unmuting does not look like a jump from zero.

The overlay is purely event-driven — no surface exists until the first change, so nothing appears at login, and a two-second startup grace period keeps services settling into their initial state from flashing an overlay. It opens on the focused monitor (resolved per event, falling back to the primary output) and sets an empty input region, so clicks pass through to the window underneath. Repeat changes on the same channel update the value in place and restart the hide timer; a change on a *different* channel replaces the content immediately rather than hiding first.

Redundant overlays are suppressed: volume changes show no OSD while the topbar audio popup is open, and brightness changes show none while the sidebar's Quick Settings tab is open, since both already display the value. Keyboard-layout changes are never suppressed.

Configurable via `[osd]` — master switch, timeout (default 1500 ms after the last change), one of the nine widget anchors (default `center-bottom`), and a per-channel opt-out for each of volume, brightness, and keyboard layout.

### AI chat integration

HoloNight Shell can toggle the standalone `holonight-chat` quick panel through
its session D-Bus service without loading chat code or QML into the shell
process. The shell forwards the focused monitor name, so a Hyprland keybind can
open the panel on the output where the user is currently working:

```ini
bind = SUPER, A, exec, printf 'chat:toggle:' | nc -N -U "$XDG_RUNTIME_DIR/holonight-shell/control.sock"
```

The `holonight-chat` D-Bus activation service must be installed. The first
toggle starts the application when necessary; later toggles collapse the
workspace into the panel or restore it. See
[`docs/config.md`](docs/config.md#ai-chat-keybind) for fixed-output routing.

### Right sidebar

Click the clock or notification bell to open the right drawer on that output. It slides in at 500 logical pixels wide, shrinks on narrow outputs, and fills the usable height below the bar with 10-pixel insets. The title, icon rail, and footer stay fixed while the page scrolls. Click outside or press Escape to close it.

The footer shows the live account avatar and offers Screenshot, Settings, and Session. Screenshot closes the drawer before launching area capture and is disabled when `holonight-screenshot` is unavailable. Settings opens HoloNight Settings over D-Bus. Session opens a centered overlay on the same output with Lock, Log out, Suspend, Restart, and Shut down. Log out, Restart, and Shut down require confirmation.

Open **System** and **Quick Settings** from **More**. Applications are available through the launcher. Enabled [sidebar extensions](docs/sdd/sidebar-extension-registration/README.md) start pinned in manifest order. Use **More** to pin, unpin, or reorder them.

Open **Resources** from **More**, or run `holonight-shell --open-sidebar resources`.
Use the star in **More** to pin it to the rail. Resources shows two minutes
of CPU and memory history, expandable per-core usage, swap when configured,
and available space for System and a separate local Home filesystem.

To include extra local mount points, edit
`${XDG_CONFIG_HOME:-~/.config}/holonight/shell-preferences.ini` and restart the shell.

```ini
[resources]
mounts=/mnt/archive, ~/Media
```

Each entry must be an absolute path or start with `~/` and match a currently
mounted local filesystem. Rows follow the configured order.

**System tab** (implemented): default application role pickers and KDE environment diagnostics.
- *Default Applications* — six inline `ComboBox` rows (Browser, Terminal, File Manager, Image Viewer, Text Editor, Video Player). Each picker lists only installed apps that declare the relevant MIME type in their `.desktop` file; reads and writes via `xdg-mime` (async, non-blocking). Both the candidate list and the selected default update live (within ~500ms) when apps are installed/removed or when `mimeapps.list` / `mimeinfo.cache` changes — no shell restart required.
- *KDE cache diagnostics* — detects `kbuildsycoca6` present in PATH but `XDG_MENU_PREFIX` unset (the root cause of Dolphin not opening files on Arch). Shows a warning row with a "Rebuild caches" button that runs `update-desktop-database` then `kbuildsycoca6 --noincremental`; hidden entirely on non-KDE systems.

**Quick Settings tab** (implemented):
- *Keep Awake* — toggle that acquires a logind idle inhibitor; see the Idle management section below.
- *Power profile* — switch between Power Saver, Balanced, and Performance on desktops and laptops, including machines without a battery. Unsupported profiles are disabled. The caption shows the active profile and previews a button's name on hover or keyboard focus.
- *Brightness* — slider (0–100%) backed by `SysfsBackend`; hidden automatically when no backlight device is present (`/sys/class/backlight/` is empty). Writes via `org.freedesktop.login1.Session.SetBrightness`; tracks external Fn-key changes via inotify with a drag-guard so in-flight drags are not interrupted.
- *Charge limit* — read-only row showing the hardware charge-limit percentage (e.g. "80%"); hidden when the device does not expose `ChargeEndThreshold` via UPower or sysfs (`charge_control_end_threshold`).
- *Sleep inhibitors* — list of processes currently holding a logind sleep inhibitor (who + why), polled every 5 seconds; hidden when there are none. Useful for diagnosing why the system refuses to suspend.

**Background power behaviors** (automatic, no UI toggle needed):
- *Low battery notifications* — fires a desktop notification at 20 % (warning) and 10 % (critical) while discharging; each threshold fires at most once per discharge cycle and resets on charging, full charge, or battery re-insertion. Thresholds are configurable via `holonight/power/warningThreshold` and `holonight/power/criticalThreshold` in QSettings.
- *Lid-close activity gating* — pauses background activity (e.g. suspend-inhibitor polling) when the laptop lid is closed; resumes when opened. Desktop systems without a lid are detected and skipped automatically.

**Overview** shows all timed events in progress, ordered by end time, then the next three events when calendars are configured and the three most recent individual notifications, including repeats from the same app, with links to Calendar and Notifications.

**Calendar** shows a month grid with up to three calendar colors per day, a Today shortcut, and an agenda for the selected day. Without accounts, only the month and selected date appear. Add subscriptions or CalDAV accounts in **Settings → Calendar**. Both tabs show live countdowns and progress for ongoing meetings, including cached events while offline. Ongoing all-day events stay in the selected date’s agenda. Timed reminders announce the time remaining within 15 minutes of the start and say “starts now” at the start. The upcoming list covers the next seven days of cached CalDAV and ICS events. The first calendar view opened in the drawer refreshes the cache when sync is overdue.

**Notifications** groups stored history by app within Today and Earlier. Each heading counts individual notifications. Today’s entries show the local time. Older entries add Yesterday, the weekday for entries two to six days old, or the date. Dates outside the current year include the year. Hover over a timestamp for the full date and time.

Hover over a card or use Tab to reveal **×**. On a collapsed card it clears all entries for that app in that section. Expand the card to clear individual rows or use **Clear group**. Removal is immediate.

Do Not Disturb mutes non-critical toasts, and Clear all erases stored history while active toasts stay visible. Use the gear beside the title to open **Settings → Notifications** for per-app rules and notification daemon conflict details.

Desktop toast colors follow this priority, including the visible notification in a collapsed group.

| First matching condition | Theme role |
|---|---|
| Critical urgency from any source | `error` |
| HoloNight agent activity (`x-holonight.agent.activity`) | `accentBlue` |
| Chat app or notification category `im`, `im.*`, `call.*` or `presence.*` | `accentViolet` |
| Other notifications | `accentCyan` |

Chat apps declare `Chat`, `InstantMessaging` or `IRCClient` in their desktop file’s `Categories` list.
Without a `desktop-entry` hint, the shell uses the application name only if it identifies one desktop file.
An explicit notification category still applies when the name is ambiguous.

## Planned

- App launcher — keyboard-first with search, pinned apps, recent files.
  With HolonightSearch installed at build time, the launcher also matches
  abbreviated application names and unordered terms after literal results.
- Dynamic accent extraction — wallpaper-driven accent colors blended with HoloNight defaults

### Idle management

The shell owns `org.freedesktop.ScreenSaver` on the session bus and implements `GetSessionIdleTime()` / `Inhibit()` / `UnInhibit()` / `ActiveChanged` — the interface Teams, Zoom, and Slack use to detect user idle and transition to "Away". A Keep Awake toggle in the sidebar acquires a logind idle inhibitor while enabled. Calendar and weather polling are paused automatically while idle.

Requires **hypridle ≥ 0.2.0** (or swayidle) to track idle time via `ext-idle-notify-v1`. If neither is running, a persistent notification appears at startup. With hypridle < 0.2.0, `GetSessionIdleTime` / `ActiveChanged` are unavailable because hypridle 0.1.x claims the bus name without `AllowReplacement`.

## Clipboard history

Open the launcher and choose **Clipboard** from the mode button, or open the
same menu with **Alt+Down**. Search for copied text or filenames. Press Enter
or click an entry to restore it to the clipboard, then paste in your target
app with its usual shortcut.

The existing `holonight-shell --toggle-launcher` binding opens **Apps**. To
open **Clipboard** directly, bind `holonight-shell --toggle-clipboard` in
your Hyprland configuration. For example, in Hyprland Lua:

```lua
hl.bind("SUPER + V", hl.dsp.exec_cmd("holonight-shell --toggle-clipboard"))
```

Either command switches modes if the launcher is already open in the other
mode. Repeating the command in its own mode closes the launcher.

History uses the regular Wayland clipboard and supports UTF-8 text, PNG,
JPEG, WebP, and local file references. Image rows show the original pixel
dimensions when available and the clipboard format. Each row shows how long
ago the item was copied or restored, starting with “Just now” for the first
minute. Cut files are restored as copies.
The shell keeps up to 100 entries and 128 MiB of payload in memory, with a
32 MiB limit per entry. History ends when the shell exits. Offers marked
with `x-kde-passwordManagerHint` are skipped. Passwords copied without this
marker can appear in history.

### Optional clipboard persistence

Use `wl-clip-persist` if you also want ordinary paste to work after the
source app exits, without first recalling an entry. Configure one session
autostart command with the password-manager MIME filter:

```sh
wl-clip-persist --clipboard regular --all-mime-type-regex '^(?!x-kde-passwordManagerHint).+'
```

For an existing XDG autostart entry, edit its `Exec=` line. Desktop entries
use double quotes around the regular expression:

```ini
Exec=wl-clip-persist --clipboard regular --all-mime-type-regex "^(?!x-kde-passwordManagerHint).+"
```

If your compositor or a user service starts the helper, replace the command
there. Disable any duplicate autostart entries and sign out and back in to
apply the change. Marked clipboard content remains under the source app's
control. HoloNight history works independently of the helper.

## Requirements

- Qt ≥6.11 (`Core`, `Gui`, `Quick`, `Qml`, `QuickControls2`, `WaylandClient`, `DBus`, `Network`, `Concurrent`, `Sql`, `Xml`)
- CMake 3.25+
- **hypridle ≥ 0.2.0** or swayidle — recommended; shell runs without them but idle detection and Teams/Zoom "Away" status are disabled
- Ninja
- `wayland-client`, `wayland-protocols`, `xkbcommon`
- `tomlplusplus`
- `libpulse`
- `libsecret-1` (for CalDAV password lookup from the system keyring)
- Polkit agent development files and polkit-qt6 0.200.0+
- Installed GTest ≥1.14 with GMock and Qt Test/QuickTest (for tests)
- `wayland-server` and `xkeyboard-config` (for the labwc keyboard protocol test)
- Python 3, bubblewrap, D-Bus and Sway for isolated test acceptance (no live session required)

See [`docs/dev-setup.md`](docs/dev-setup.md) for the qualified Arch CI environment.

## Building

All workflows go through [`task`](https://taskfile.dev):

See [DEVELOPMENT.md](DEVELOPMENT.md) for current native and container commands.

**Without `task`:**

See [DEVELOPMENT.md](DEVELOPMENT.md) for current native and container commands.

```bash
task install:system  # Release build, install to /usr using sudo
task install:local   # Release build, install to ~/.local; task install is an alias
```

These tasks use separate `build/system-install/` and `build/local-install/`
directories, with tests and coverage disabled. They reload the current user's
systemd unit files after installation. Existing services are not restarted.

To inspect a system installation without changing `/usr`:

```bash
task install:stage   # builds in build-install-stage/, stages under build-stage/usr/
```

For a direct CMake installation:

```bash
cmake -S . -B build-install-system -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_TESTS=OFF -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build-install-system -j$(nproc)
sudo cmake --install build-install-system
systemctl --user daemon-reload
```

Integration files are generated at installation time, so `cmake --install
--prefix <prefix>` also updates their paths. `DESTDIR` stages files without
embedding the staging directory in launchers or units. Askpass aliases resolve
to the installed helper executable; the test automation executable is never
installed.

Uninstall uses the corresponding dedicated install manifest and asks for
confirmation:

```bash
task uninstall         # local installation
task uninstall:system  # system installation
```

To preview the files without removing them:

```bash
python3 scripts/uninstall.py --manifest build-install-system/install_manifest.txt --prefix /usr
```

Reinstall once with the updated task before using these uninstall commands for
an older installation. Manifests are validated against the selected prefix
before any file is removed; user configuration and dependency packages are
outside the shell's install manifest.

The standalone `xdg-desktop-portal-holonight` package owns the Settings and FileChooser
descriptor and activation service. The shell installs routing configurations:

```text
share/xdg-desktop-portal/holonight-portals.conf
share/holonight/xdg/xdg-desktop-portal/hyprland-portals.conf
share/holonight/xdg/xdg-desktop-portal/sway-portals.conf
```

After installing or updating these files, log out and back in, or restart the
user portal broker after `holonight-shell` is running:

```bash
systemctl --user restart xdg-desktop-portal
```

Check the installed version:

```bash
holonight-shell --version    # -> holonight-shell 0.1.0
```

### Desktop session entry

Installing also provides `HoloNight (Hyprland)`, `HoloNight (Sway)`, and `HoloNight (labwc)` Wayland
login entries. Use `task install:system` to make them available to the display
manager; display managers generally do not discover entries under `~/.local`.

Select the matching entry in the display manager. `holonight-session` requires
UWSM and a working systemd user manager in both `auto` (default) and `uwsm` mode.
There is no automatic fallback to unmanaged startup. Install the chosen compositor
(Hyprland with `start-hyprland`, Sway, or labwc) and UWSM before logging in.
One graphical session per user manager is supported.

Managed identities are `HoloNight-Hyprland:HoloNight:Hyprland`,
`HoloNight-Sway:HoloNight:sway`, and `HoloNight-Labwc:HoloNight:labwc`.
Labwc sessions use compositor keybindings for global shortcuts and disable
the app-facing GlobalShortcuts portal by default.
The installed `share/uwsm/env-holonight` hook prepares Qt, cursor, askpass and
installation paths. It prepends `~/.local/bin` if absent, even before that directory
exists; existing PATH entries retain their order. Interactive shell configuration
is not sourced. Put environment overrides in `~/.config/uwsm/env` or
`~/.config/uwsm/env-holonight` (or the equivalent under `$XDG_CONFIG_HOME`). User
files run after installed defaults. UWSM propagates and cleans up activation
environments; the shell service inherits its manager's PATH.

The session sets `QT_QPA_PLATFORMTHEME=holonight` by default. The Qt platform
theme supplies automatic Quick Controls styling to compatible apps. Leave
`QT_QUICK_CONTROLS_STYLE` unset for automatic selection or set it in a UWSM
environment file for an explicit override.

Managed compositor defaults live in `share/holonight/session`. Each login composes
a private configuration under `$XDG_RUNTIME_DIR/holonight/`. Optional overrides:

- `$XDG_CONFIG_HOME/holonight/session/hyprland.lua`
- `$XDG_CONFIG_HOME/holonight/session/sway.conf`
- `$XDG_CONFIG_HOME/holonight/session/labwc/rc.xml`, `menu.xml`, and `themerc-override`

`XDG_CONFIG_HOME` defaults to `~/.config`. Hyprland automatically loads
`$XDG_CONFIG_HOME/hypr/hyprland.lua` as its base when present, preserving personal
monitor scales, shortcuts and startup callbacks. Its directory is prepended to
Lua's module search path (`?.lua` and `?/init.lua`); the entrypoint and required
modules are tracked for automatic reload. Errors appear in Hyprland's diagnostics
without replacing the personal configuration with defaults. When the entrypoint
is absent, Hyprland uses the shipped monitor and keybinding defaults.
For personal Labwc bindings, use `$XDG_CONFIG_HOME/labwc/rc.xml`. Managed startup
selects that file as the base when present. Labwc's bundled configuration keeps
its native keyboard and mouse defaults. Both managed labwc sessions inherit
the HoloNight decorations, icon theme and UI font. Override individual fields
in your XML. Shell watches the selected file and keeps the last valid copy
during invalid edits. A first personal file takes effect at next login.

The managed Hyprland default `misc.disable_xdg_env_checks = true` acknowledges
HoloNight's desktop identity before user settings load. Overrides follow the base
configuration, then HoloNight installs its readiness callback. Shipped
Hyprland and Sway configurations provide basic focus, close, and workspace bindings.
Both bind Super+E to launch HoloNight Files through `uwsm app` and Super+Shift+Tab
to open the [workspace overview](docs/sdd/workspace-overview.md).
Use the arrow keys or H/J/K/L to navigate, Tab to switch between workspaces and
windows, and Enter to activate. Escape or a click outside closes the overview.
The command-line equivalent is `holonight-shell --toggle-workspace-overview`.

On HoloNight Desktop with membership v3, drag a preview or list entry to
another workspace. With a window selected, press M, choose a workspace with
the arrows or H/J/K/L, then press Enter to move or Escape to cancel. The
overview stays open and the active desktop stays in place.
On HoloNight Desktop, Hyprland and Sway, workspace cards show live window previews when the
compositor provides capture. Icons and titles remain available as a fallback.
On HoloNight Desktop, buttons indicate occupied workspaces and cards group
windows by workspace, including minimized windows. Pinned and unresolved
windows appear once under Other windows. Standard labwc keeps a global list.

#### Optional Shell shortcuts

The compositor can run these commands against the active Shell instance even
when the session has no GlobalShortcuts portal. Pick chords that fit your own
configuration. The chords below are optional examples.

In Hyprland Lua, add to `$XDG_CONFIG_HOME/hypr/hyprland.lua`:

```lua
hl.bind("SUPER + SPACE", hl.dsp.exec_cmd("holonight-shell --toggle-launcher"))
hl.bind("SUPER + V", hl.dsp.exec_cmd("holonight-shell --toggle-clipboard"))
hl.bind("SUPER + SHIFT + TAB", hl.dsp.exec_cmd("holonight-shell --toggle-workspace-overview"))
hl.bind("SUPER + SHIFT + W", hl.dsp.exec_cmd("holonight-shell --toggle-window-overview"))
hl.bind("SUPER + SHIFT + S", hl.dsp.exec_cmd("holonight-shell --open-sidebar"))
```

In Labwc, add these entries inside the existing `<keyboard>` element of your
personal `rc.xml`. Keep its `<default/>` entry to load Labwc's native bindings.

```xml
<keybind key="W-space"><action name="Execute" command="holonight-shell --toggle-launcher"/></keybind>
<keybind key="W-v"><action name="Execute" command="holonight-shell --toggle-clipboard"/></keybind>
<keybind key="W-S-Tab"><action name="Execute" command="holonight-shell --toggle-workspace-overview"/></keybind>
<keybind key="W-S-w"><action name="Execute" command="holonight-shell --toggle-window-overview"/></keybind>
<keybind key="W-S-s"><action name="Execute" command="holonight-shell --open-sidebar"/></keybind>
```


Use `holonight-shell --toggle-window-overview` to open or close the searchable
window switcher. Type to filter windows and press Enter to activate the selection.
The switcher can open independently of the taskbar on compositors that provide
window listing. Set `overview_access = false` in `[bar.taskbar]` to disable it.

The compositor calls `holonight-session-finalize` with its display and compositor
marker. UWSM waits for `HOLONIGHT_SESSION_READY` before graphical-session activation;
its bounded timeout handles incomplete startup. Finalization then queues the shell
and session-specific Polkit agent. Both stop with the graphical session. Restarting
the shell leaves applications running; logging out through UWSM stops managed apps.
No services are globally enabled at login.

Portal defaults live in `share/xdg-desktop-portal/holonight-<compositor>-portals.conf`.
Settings and FileChooser prefer `holonight;gtk`. Both activate the standalone
backend independently of the shell. Hyprland or wlr supplies compositor capabilities. Install
`xdg-desktop-portal`, `xdg-desktop-portal-gtk`, and the selected compositor backend
(`xdg-desktop-portal-hyprland` or `xdg-desktop-portal-wlr`); missing components warn
without blocking login. User and administrator portal overrides retain standard
[search precedence](https://flatpak.github.io/xdg-desktop-portal/docs/portals.conf.html).
Managed mode does not inject the legacy portal directory into `XDG_CONFIG_DIRS`.
Legacy configuration files remain installed for direct integration.

For manual integration, set `HOLONIGHT_SESSION_MODE=direct`. This explicitly imports
PATH and the desktop environment, uses the compositor's native configuration, and
leaves shell startup to you. Standalone `holonight-shell` inherits its host session.

Hyprland uses your existing native Lua configuration automatically; personal files
are never edited. For Sway and labwc, move desired settings into the optional
HoloNight overrides. Remove duplicate shell/finalization startup commands from
personal startup settings when using managed sessions.
Install changes, then log out and choose a HoloNight entry on the next login. Do not
restart the current desktop to apply this change. See the
[managed session design](docs/sdd/managed-wayland-sessions.md) for acceptance steps.

#### Developing in labwc

Install with `task install:system`, then log out yourself and select **HoloNight
(labwc)** in the display manager. The managed session requires `labwc` and `uwsm`
(including the UWSM labwc plugin). labwc 0.20.2
exports `WAYLAND_DISPLAY` and `LABWC_PID` on DRM startup; the UWSM plugin waits
for that marker before declaring the graphical session ready. The shell wrapper
also waits for both variables. No user labwc configuration or autostart file is
replaced; output scaling, theme, key bindings and terminal commands remain yours.

The bar uses labwc's actual named `ext-workspace-v1` workspaces and shows the focused
window title and application icon on each output where that window is visible. Other
outputs show Desktop. Window updates use `wlr-foreign-toplevel-management-unstable-v1`
without polling. Windows excluded by labwc's `skipTaskbar` rule are absent from this
protocol (see the [configuration manual](https://labwc.github.io/labwc-config.5.html)). This
integration does not provide numbered workspace slots, keyboard layout controls,
private widgets, or compositor-specific window activation.

Open a terminal with your existing labwc binding or the shell launcher. Inspect
startup and restart the installed shell with:

```bash
journalctl --user -u holonight-shell.service -b
journalctl --user -u wayland-wm@labwc.service -b
systemctl --user restart holonight-shell.service
```

For a development build, stop the installed shell and run the checkout:

```bash
systemctl --user stop holonight-shell.service
task run
# After stopping the development shell, restore the installed one:
systemctl --user start holonight-shell.service
```

Rebuilding or exiting the shell leaves labwc running. In explicit `direct` mode,
start `holonight-shell` or `task run` yourself from a terminal inside labwc.
Logout uses `uwsm stop` for a managed session and `labwc --exit` with a validated
inherited `LABWC_PID` for a direct session, as described in the
[labwc manual](https://labwc.github.io/labwc.1.html).

`task labwc-runtime-smoke` checks startup, real workspace listing and activation,
plugin isolation, and shell restart using temporary headless labwc configuration
and a private D-Bus. It disables labwc activation-environment updates and hides
the active desktop's runtime directory from the test.

The opt-in Hyprland GlobalShortcuts smoke uses the Hyprland Lua dispatcher,
a private D-Bus session, and disposable XDG directories. It requires a parent Wayland
session, a Hyprland build whose Lua `global` dispatcher accepts an explicit
boolean press/release argument, Python with PyGObject, and the installed
`xdg-desktop-portal` and `xdg-desktop-portal-hyprland` executables. Pass the
managed Hyprland preference file from a staged Shell installation and the
absolute parent Wayland socket path.

```bash
python3 scripts/run-isolated-test.py /usr/bin/python3 scripts/hyprland-global-shortcuts-smoke.py \
  /path/to/stage/usr/share/xdg-desktop-portal/holonight-hyprland-portals.conf \
  "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY"
```

Use `--portal-libexec` if the portal executables live outside `/usr/lib`.
The smoke registers a temporary test app, checks shortcut registration and listing,
verifies press and release delivery, and checks removal when the portal session
closes. The removal check fails with backends that retain the shortcut after
`Close`, including
[xdg-desktop-portal-hyprland 1.5.0](https://github.com/hyprwm/xdg-desktop-portal-hyprland/blob/v1.5.0/src/portals/GlobalShortcuts.cpp).

After relogin, check automatic shell startup, terminal and launcher access,
popups, named workspace switching, locking, logout, and shell restart. To return
to Sway, log out and select **HoloNight (Sway)** at the display manager. Installation
and automated checks do not log out your current session.

After login, verify desktop integration:

```bash
holonight-session-doctor --check-executable hn-files
task compositor-smoke-check
```

The doctor compares selected caller, manager, shell, compositor, and portal broker
environments, executable resolution, readiness, configured portal routing
preferences, and running providers. It also checks whether the running broker advertises
GlobalShortcuts. The interface-specific preference takes precedence over
`default`. Backend processes can serve several interfaces, so the running
provider list alone cannot establish how each interface was routed. It never
imports variables, restarts services, or activates providers. Exit codes are
0 for healthy checks, 1 for problems or incomplete checks, and 2 for invalid
arguments. Restricted process access is reported explicitly.
The source-tree `scripts/check-desktop-integration.sh` includes these checks alongside
its broader MIME, menu and cache audit.

Shell checks the installed Qt build versions before starting. In a managed
graphical session, a timer repeats the check every five minutes. The session
doctor also reports mismatches. If the host Qt version has changed, rebuild and
reinstall the named components before restarting the affected services. If an
existing process still maps an older Qt library, restart the named service after
any active portal work finishes. The startup check and timer log warnings and
show each warning once when a notification service is available.

The session-keyed Polkit startup wrapper supports UWSM compositors outside their
logind session scope. It verifies the Wayland socket's peer process against the
requested session before starting the agent. This discovery requires Python 3
and its standard library. Conflicting session/display state or multiple matching
compositors cause startup to fail rather than route a prompt to an uncertain
session. Existing authentication agents are never replaced automatically.

After choosing HoloNight as the Polkit agent and stopping the previous agent,
start the instance for the active session:

```bash
auth_session="${XDG_SESSION_ID:-$(loginctl show-seat seat0 -p ActiveSession --value)}"
systemctl --user start "holonight-polkit-agent@${auth_session}.service"
systemctl --user status "holonight-polkit-agent@${auth_session}.service"
```

The Polkit template is started by the HoloNight session launcher in UWSM mode;
it has no global `enable` step. Direct compositor sessions must start their
session's instance from their own startup configuration.

## Keyboard layout indicator

On HoloNight Desktop, open the top bar keyboard indicator to see all configured
layouts and select one for the current application, window or session. Change
the order, default and switching mode in **Settings → Keyboard**.

The top bar and layout OSD follow switches configured in labwc, Sway, or
Hyprland. On labwc, the indicator can first appear after a modifier change
when multiple layouts are configured. On Sway, the shell follows the keyboard
with the most configured layouts among keyboards reporting an active layout.
The generic Wayland integration leaves the indicator hidden. See the
[keyboard layout provider contract](docs/sdd/keyboard-layout-reporting/README.md).

## Releases

Versions follow [Semantic Versioning](https://semver.org/); the version is the
single source of truth in `CMakeLists.txt` (`project(... VERSION ...)`) and is
plumbed into the binary's `--version` output. Notable changes are recorded in
[`CHANGELOG.md`](CHANGELOG.md). Maintainers cut releases with
`scripts/release.sh` — see [`RELEASING.md`](RELEASING.md) for the full process.
Each release publishes a source tarball; build from source as above.

## Architecture

This repository builds `holonight-shell` and owns the independently installable `HoloNightShellConfig::Config`
product-configuration package. The standalone Settings GUI consumes that package rather than defining Shell's
schema. Global appearance is a separate contract supplied by `HoloNight::Config`.

`holonight_platform` owns low-level Wayland, Hyprland IPC, and D-Bus helpers; `holonight_core` owns shared models,
the product-configuration service, and workspace/keyboard integration; `holonight_services` owns service adapters
exposed to QML; `holonight_surfaces` owns layer-shell surfaces, tray UI plumbing, and narrow presentation
orchestration over service state; `holonight_app` wires the shell runtime together from `apps/shell/app/`.
`apps/shell/main.cpp` remains the shell executable entry point, and tests link the smallest target that covers each
behavior.

QML is registered as the `HolonightShell` module with resource paths under `qrc:/HolonightShell/`. Shell QML files live under `apps/shell/qml/` and are registered by `apps/shell/CMakeLists.txt`. Compatibility QML components live under `qml/HoloNight/` and are registered as the `Holonight.Components` module — import with `import Holonight.Components`.

Qt Quick standard controls use `import QtQuick.Controls as Controls`, including enums and attached properties.
Use `Holonight.Core` for palette/primitives and `Holonight.Controls` for composites. Graphical executables
embed an overridable Holonight default; do not import a concrete style or select one imperatively.

Wayland client code is generated from XML files in `protocols/` plus the system `xdg-shell` protocol. Runtime integration expects Hyprland IPC, NetworkManager D-Bus, UPower D-Bus, PipeWire or PulseAudio (via libpulse), and StatusNotifierItem-compatible tray clients. The standalone `holonight-chat` application is optional; when installed, its D-Bus activation service backs the shell's AI quick-panel command. power-profiles-daemon D-Bus is optional — its profile selector in Quick Settings is hidden when the daemon is not running. xdg-desktop-portal is optional — `PortalService` probes for it at startup and exposes availability diagnostics and system color-scheme/accent-color settings to QML; the shell runs normally without it.

## Configuration

Shell product behavior lives in `$XDG_CONFIG_HOME/holonight/config.toml`; global appearance lives independently in
`$XDG_CONFIG_HOME/holonight/appearance.toml`. Both fall back below `~/.config` when `XDG_CONFIG_HOME` is unset and
reload live without coupling their failure or save domains. Missing overrides use typed defaults; reads never create
configuration files or insert defaults. Invalid known values reject the document and preserve the running values;
startup errors use defaults with diagnostics. Remove an assignment to reset it. See [`docs/config.md`](docs/config.md) for both schemas.

Abbreviated example:

```toml
[bar.workspaces]
count = 5  # accepted: 3-10

[bar.systemtray]
max_items = 3  # accepted: 2-5

[background]
images = []  # ordered paths, empty = solid surfaceVariant fill
monitor_images = []  # e.g. [{ connector = "DP-3", path = "~/Pictures/external.jpg" }]

[logo]
# file = "~/my-logo.svg"  # overrides the topbar logo; ignored with a warning if unreadable
generic = false            # true = always show the generic tux logo instead of the distro logo

[calendar]
week_start_day = "Mon"  # first day of each week column; accepted: "Mon" (default), "Sun"

# CalDAV accounts — one [calendar.caldav.<name>] section per account
[calendar.caldav.work]
url = "https://dav.example.com/calendars/user/default/"
username = "user@example.com"
password_keyring_key = "caldav-work"  # key name in the system keyring (libsecret)
# include = ["Work", "Team"]   # if set, only sync these calendar names (exact match)
# exclude = ["Birthdays"]      # calendar names to skip (applied after include)

# ICS feed accounts — one [calendar.ics.<name>] section per feed
[calendar.ics.holidays]
hostname = "calendar.google.com"
url_keyring_key = "holonight-settings/ics/..."  # generated by Settings
# label = "Holidays"  # optional display label (defaults to section name)

[notifications]
default_timeout_ms = 5000  # auto-dismiss delay for normal/low urgency; must be > 0
max_visible = 3            # concurrent on-screen toast groups per monitor; accepted: 1-10

[notifications.history]
enabled = true
max_items = 100            # oldest entries evicted when this count is exceeded
max_age_days = 14          # entries older than this are dropped on startup and after each write
persist_body = true        # set false to omit notification body from the JSON file (privacy)

[osd]
enabled = true             # master switch for the on-screen display
timeout = 1500             # ms visible after the last change; accepted: 300-10000
position = "center-bottom" # same nine anchors as desktop widgets

[osd.volume]
enabled = true             # false = volume changes show no OSD

[osd.brightness]
enabled = true

[osd.keyboard_layout]
enabled = true

[widgets]
margin = 32  # logical px between widgets and screen edges (top adds the bar height)

[[widget]]
type = "time-to-event"
title = "New Year"
deadline = "2027-01-01T00:00:00"  # ISO 8601 date or datetime (local time)
position = "center-bottom"        # one of the nine anchors; default center-center
monitors = []                     # output names, e.g. ["DP-1"]; empty = all monitors
show_seconds = true               # tick every second; false = per-minute, no seconds field
enabled = true                    # false = defined but not shown (any widget type)

[[widget]]
type = "clock"
position = "center-center"
show_seconds = true               # false = HH:mm only, ticks per minute
date_format = ""                  # Qt date pattern; empty = "dddd, d MMMM yyyy"
locale = ""                       # BCP-47 (e.g. "de_DE"); empty = system locale

[[widget]]
type = "mpris"
position = "center-bottom"
pause_hide_minutes = 10           # fades out after this many minutes continuously paused (1-60)

[weather]
provider = "open-meteo" # or openweathermap, which requires api_key
location_source = "manual" # or auto, which requires geo_api_key
city = "Lviv"
country = "Ukraine"
api_key = ""          # required only for OpenWeatherMap
geo_api_key = ""      # ipgeolocation.io key for automatic mode
# latitude = 49.83968  # uncomment to pin location and skip IP geolocation
# longitude = 24.02972
units = "metric"      # metric | imperial | standard
lang = "en"
refresh_interval = 600  # seconds; must be > 0
```

Paths may be absolute or start with `~/`. Any format `QImageReader` supports is accepted.

`[logo]` is read once at startup only — unlike every other section, editing it while the shell is running has no
effect until restart. Resolution order: `logo.file` (if readable) > `logo.generic` > known distro logo > the
pre-existing `/usr/share/pixmaps` / icon-theme fallback.

## Development

### Debug workspace state

Set `HOLONIGHT_DEBUG=1` to print live workspace state to stdout on every `applyBatchUpdate` call:

```bash
HOLONIGHT_DEBUG=1 task run
```

Output format (one line per workspace entry):

```
[ws rev=1] id=1 state=Active on_monitor=true
[ws rev=1] id=2 state=Occupied on_monitor=false
```

Status popups use one constant layer surface per session, sized to the screen's usable
area. The panel, its input region, and its content change together inside that surface:
resizing a layer surface is not atomic, and compositors can stretch stale buffers into
the new size. Screen limits activate each popup's existing scrolling and pinning rules.

### Trace status popup layout

From the repository root, run the shell with `HOLONIGHT_STATUS_POPUP_TRACE=1` to write
geometry-only JSONL to `build/popup-resize-trace/geometry-<pid>.jsonl`. Stop the running
shell service before starting a diagnostic instance; restore it after capture. Tracing
is disabled by default and leaves sizing and scrolling behavior unchanged.

The trace includes open/close, content-surface configure notifications, panel frame
bounds, GUI snapshots before polish, and timestamped `frameSwapped` markers. Each popup view
has its own frame sequence, latched at render synchronization. Item bounds are relative
to the popup, with instance/parent identities, header/hero/body/footer geometry,
viewport offsets and content height, and pinned state. Model values, network names,
and device names are excluded.

`frameSwapped` timestamps are captured on the render thread; its geometry snapshot is
read later on the GUI thread (`snapshot_phase: "swap-delivery"`). Those bounds may
already reflect a subsequent configure. These markers are not compositor presentation
feedback. Compare the recording before deciding whether a transient GUI state was
visible. On Wayland, Qt window and cursor coordinates need not be global compositor
coordinates. Capture actual compositor positions separately with `hyprctl layers -j`. Store recordings and analysis
in the same ignored directory; recordings can contain visible personal information.

### Pixel-level visual testing

`scripts/check-pill.sh` samples a single screen pixel and compares it to an expected color:

```bash
scripts/check-pill.sh --x 42 --y 8 --color 7dcfff --tolerance 5
```

Coordinates are compositor-space (use `hyprctl monitors` to find monitor offsets). Requires `grim` and `imagemagick`.

## License

GPL-3.0-or-later — see [LICENSE](LICENSE).

## Storage devices

Storage uses the independently instantiated `HoloNightSystem::Storage` component and UDisks2 on the system bus.
Install the `udisks2` runtime package and retain an existing polkit agent for authorization prompts.
Operations are manual: no automatic mounting, encrypted-volume unlocking or disk administration is provided.
The drive’s eject icon requests safe removal immediately, even when nothing is mounted. The controller
unmounts affected volumes before powering off the device, including sibling drives that share the same
physical device. If power-off is unsupported, the shell requests eject when available. A failed unmount
stops removal. Busy devices and authorization failures are reported without forced unmounts or automatic retries.

The topbar, tooltip, popup header and empty state share the theme’s removable-device icon. Drive headers use the most specific artwork available for the reported media, including USB sticks, memory cards, optical drives, floppy disks, HDDs and SSDs. A USB connection alone does not identify a stick. Multi-format readers with no identified card use generic flash artwork. If the theme lacks SSD artwork, the shell tries a hard-disk icon. Unidentified drives use the storage status icon. Icons follow theme changes while the popup is open.

The Storage topbar icon stays hidden until a removable device is connected. It uses the same normal color as the audio icon regardless of mount state and shows no device-count badge. The Removable Storage popup shows the connected device count and one row per physical drive. A drive icon uses the accent color whenever at least one visible volume is mounted, even when the drive is collapsed. Empty readers and fixed volumes are hidden.

- Click a single-volume drive to open it in Files. The shell mounts it first if needed.
- Click a multi-volume drive to expand or collapse its partitions. Each drive starts collapsed when the popup opens. Click a partition to mount and open it, or use its eject icon to unmount just that partition.
- Mounted volumes show used and total space when available. The bar turns amber below 10% free and red below 5%. Hover over a row to see its mount path or a truncated name in full.
- Keyboard navigation scrolls focused drives, partitions, removal buttons and retry actions into view.
- Operations show progress inline and disable conflicting actions. **Try Again** repeats a failed action, including opening Files after a successful mount.

Connecting a drive or inserting media shows **Drive connected**. Unplugging a drive or removing media shows **Drive disconnected** once per drive, even with multiple partitions. A successful eject or power-off from the shell shows only **Safe to remove** for the affected drives. Each notification shows the drive name and device icon for five seconds, bypasses Do Not Disturb and stays out of notification history. Startup discovery, UDisks reconnection, mounting and unmounting are silent. If the last device disappears while the popup is open, the popup shows an empty state.

### Sharing Sway finalization with regular UWSM sessions

If the same native Sway configuration serves regular UWSM and HoloNight sessions,
replace its unconditional `exec uwsm finalize` with
`exec sh ~/.config/sway/finalize-regular.sh`. Save this exact helper recipe there:

```sh
#!/bin/sh
case ":${XDG_CURRENT_DESKTOP:-}:" in
    *:HoloNight:*) exit 0 ;;
esac
exec uwsm finalize
```

Preflight recognizes this complete helper (blank lines and comments are allowed).
The colon-delimited identity must contain the exact `HoloNight` component. Other
helper bodies are inspected normally; merely mentioning HoloNight is not an exemption.
HoloNight supplies its own finalization after including the native configuration.

Preflight inspects literal commands, environment assignments, native includes, and
identifiable shell scripts in command position without executing personal code.
Shell launcher/overview control commands, window rules, socket arguments, and
command-valued settings are not service startup. Native executables and referenced
assets are not decoded as configuration. Dynamic constructs are reported as unchecked;
a successful check is not a guarantee about arbitrary Lua or shell code. Inspection
is limited to 128 referenced files, 1 MiB per file, and 16 nested command wrappers.

Bluetooth controls use the installed `HoloNightSystem::Bluetooth` client and BlueZ.
The bar widget opens connection and pairing controls; Bluetooth Settings opens the
independent Settings page. Opening the popup scans; closing releases this client's
scan after two seconds. Stop scan persists until Start or reopening. Dismissal
cancels pairing. Pairing prompts show the requesting device’s name and address when available, even on another adapter. Default-agent conflicts appear as diagnostics; Blueman may coexist.

Connected and paired Bluetooth rows expand into a bordered card containing their
connection action; nearby devices keep an inline Pair button. Discovery grows the
Available section to five rows before scrolling, preserving existing row order.
On short screens the whole popup scrolls so pairing controls and device actions remain reachable.
Full device names appear on hover only when the row label is truncated.

## Navigation style

Choose **Settings → Keyboard → Navigation style** to use Standard (the default) or
Vim navigation in Files, the standalone file chooser, and the Bluetooth popup. The preference
applies live, independently of Shell; text editing remains conventional. Standard
keeps arrow, Home/End, Page Up/Down and Tab navigation. Vim adds h/j/k/l, gg/G,
counts, Ctrl+U/D half pages and Ctrl+H/J/K/L panel focus where supported. In file
lists h/l go to parent/open; in grids they move horizontally. `.` toggles hidden
files; Alt+D edits the location. Text fields and modal dialogs isolate navigation.

The shared preference is in `$XDG_CONFIG_HOME/holonight/config.toml`, or
`~/.config/holonight/config.toml` when XDG_CONFIG_HOME is unset:

```toml
[input]
navigation = "vim-navigation"
```

Use `navigation = "standard"` or remove the key to restore Standard. Missing files
are never created by readers. Valid replacement/deletion applies live; invalid
updates retain the last valid setting and expose reader diagnostics. Settings Save,
Discard, reset and conflict resolution apply to this preference. Edits preserve
Shell sections, comments and unknown keys; appearance stays in its own document.

For manual migration from the unreleased `input.toml` contract, copy its `profile`
value into `[input].navigation` in `config.toml`. The old `version` and `profile`
keys are no longer read. Old files are never deleted automatically. There are no
application-specific navigation overrides.

### Weather artwork troubleshooting

Start the shell with `HOLONIGHT_TROUBLESHOOT=true` to expose the weather popup header's **Test**
toggle. Only the exact lowercase value `true` enables it, read once at startup.
Enable Test to browse OpenWeather then Open-Meteo conditions using the previous/next
buttons; navigation wraps and includes day/night variants where artwork differs.
The caption identifies provider, native code, variant, and canonical condition.
Only the hero artwork changes; live data and forecasts continue updating. Disable Test
to restore the latest live icon. Reopening the popup starts with Test off.

The weather popup uses the approved PNG collection. The topbar retains its existing SVG artwork. Precipitation, thunderstorms and fog use neutral
artwork; clear and dry cloud conditions use daylight where available, and overcast remains
neutral. Unknown conditions show unavailable artwork. Cache version 4 preserves provider
codes and daylight availability; older caches are ignored and weather is fetched normally.
See [selection details](docs/sdd/weather-artwork-browser.md).

Popup condition descriptions retain provider wording and meaning: OpenWeather response text,
or Open-Meteo's documented description for its numeric weather code. Long descriptions wrap.
Only the topbar applies its local short-description mapping to fit the available space.

By default, the Packages indicator sits before Network. It appears when updates, package problems,
or an active check need attention. Shell requests activation of the installed
`holonight-packaged` session service once at startup; the service owns online scheduling.
The indicator stays hidden when the service is absent or no updates/problems remain.
Hover for exact counts, download size, timestamps and diagnostics; click to open
HoloNight Packages. A `99+` badge still shows the exact count in the tooltip.

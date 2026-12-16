#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
build_dir="${BUILD_DIR:-build/dev}"
binary="${repo_root}/${build_dir}/holonight-shell"
mode="${1:---checklist}"

usage() {
  cat <<'EOF'
Usage: scripts/hyprland-smoke-check.sh [--checklist|--probe]

Print a live Hyprland compositor smoke checklist for holonight-shell.

Modes:
  --checklist  Check basic prerequisites and print the manual checklist.
  --probe      Also send safe probe commands for launcher and notifications.

Run from a live Hyprland session after starting the shell with `task run`
or `./build/holonight-shell`.
EOF
}

if [[ "${mode}" == "--help" || "${mode}" == "-h" ]]; then
  usage
  exit 0
fi

if [[ "${mode}" != "--checklist" && "${mode}" != "--probe" ]]; then
  echo "ERROR: unknown mode: ${mode}" >&2
  usage >&2
  exit 1
fi

status() {
  printf '[%s] %s\n' "$1" "$2"
}

have_command() {
  command -v "$1" >/dev/null 2>&1
}

require_or_warn() {
  local command_name="$1"
  local reason="$2"

  if have_command "${command_name}"; then
    status OK "${command_name} (${reason})"
  else
    status WARN "missing ${command_name} (${reason})"
  fi
}

control_socket="${XDG_RUNTIME_DIR:-/tmp}/holonight-shell/control.sock"
monitor_name=""
if have_command hyprctl; then
  hyprctl_monitors="$(hyprctl monitors 2>/dev/null || true)"
  monitor_name="$(printf '%s\n' "${hyprctl_monitors}" | awk '/^Monitor / { print $2; exit }')"
fi

echo "Holonight live compositor smoke check"
echo

if [[ -n "${WAYLAND_DISPLAY:-}" ]]; then
  status OK "WAYLAND_DISPLAY=${WAYLAND_DISPLAY}"
else
  status FAIL "WAYLAND_DISPLAY is not set"
fi

if [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
  status OK "Hyprland session detected"
else
  status WARN "HYPRLAND_INSTANCE_SIGNATURE is not set"
fi

if [[ -S "${control_socket}" ]]; then
  status OK "control socket: ${control_socket}"
else
  status WARN "control socket missing: ${control_socket}"
fi

if [[ -x "${binary}" ]]; then
  status OK "shell binary: ${binary}"
else
  status WARN "shell binary not found or not executable: ${binary}; run task build"
fi

if have_command hyprctl; then
  if [[ -n "${monitor_name}" ]]; then
    status OK "hyprctl monitor query: first monitor is ${monitor_name}"
  else
    status WARN "hyprctl is installed, but monitor query failed; run hyprctl monitors manually"
  fi
else
  status WARN "missing hyprctl (monitor/workspace setup checks)"
fi
require_or_warn notify-send "notification smoke probes"
require_or_warn busctl "notification daemon ownership checks"
require_or_warn dbus-monitor "notification signal observation"
require_or_warn socat "manual sidebar control-socket probe"
require_or_warn pactl "audio popup live-update checks"
require_or_warn grim "optional screenshots and pixel checks"
require_or_warn convert "optional scripts/check-pill.sh pixel checks"

echo
cat <<EOF
Manual checklist

Start:
  1. Stop other notification daemons such as mako, dunst, swaync, or a desktop environment daemon.
  2. Run: task run
  3. In another terminal, run this checklist: scripts/hyprland-smoke-check.sh
  4. Optional D-Bus trace: dbus-monitor "interface='org.freedesktop.Notifications'"

Topbar surfaces:
  1. Open Weather, Network, and Audio in turn. Check notch alignment and click a panel control.
     Check that only the panel control receives that click and the popup stays open.
  2. With a popup open, click empty bar space with the left and right buttons. It closes.
  3. Reopen it and click the clock, bell, launcher, or another status widget. The replacement
     opens on the same click. Clicking its active trigger again closes it.
  4. Repeat with launcher, clipboard, sidebar, a tray menu, and a taskbar window popup as the
     original surface. From the window popup, verify its input strip still routes clicks to the bar.
  5. Click below the bar outside the surface. Check that the surface closes and the underlying
     application or desktop does not receive the click. Reopen and press Escape with keyboard focus.
  6. On two outputs, click the same status trigger on the other output. The popup moves there.
     Click empty bar space on the first output. The popup closes.
  7. With a delayed tray D-Bus reply outstanding, open another surface, click outside, or remove
     the tray's output. The old reply must not open a shell menu or dispatch an app fallback.
  8. Open a tray submenu. Verify it stays in the parent menu and interacts normally.

Tooltips:
  1. Click the clock and bell once before and once after the 450 ms hover delay. Check the
     sidebar opens and the tooltip disappears or never appears. Close with Escape and keep
     the pointer stationary. The next hover requires leaving and re-entering.
  2. Repeat while another widget's tooltip is visible. Check stale leave and content events
     do not affect a newer tooltip.
  3. Hover near each end of the active-window widget. Check the tooltip anchors under the
     pointer and clamps at output edges. Move at most 4 logical pixels from the reveal point,
     then beyond that radius, including diagonally. Check it disappears beyond the radius
     and stays hidden until leaving and re-entering. Repeat on a scaled output.
  4. Change the active window title with the pointer inside the radius. Check the text updates
     in place and the original movement origin still applies. Check compact widgets stay
     centered and tray icons keep their pointer anchor.

Sidebar:
  1. Click the clock widget and the notification bell.
  2. The sidebar opens on the matching monitor, then closes on outside click or Esc.
  3. Opening the sidebar on another monitor closes the previous sidebar.
  4. Open the sidebar from the clock and leave the pointer over the topbar. Use a
     workspace keyboard shortcut to switch to an occupied workspace. Verify the
     sidebar animates closed, the destination stays active, and its window gets
     keyboard focus. Repeat with an empty destination.
  5. Reopen the sidebar from the clock and use the same topbar toggle to close it.
  6. Open the sidebar from the control socket and check Escape and outside click
     after separate opens:
     printf 'sidebar:toggle:${monitor_name:-<monitor-name>}' | socat - UNIX-CONNECT:${control_socket}
  7. Run holonight-shell --open-sidebar resources from a closed drawer and from Overview.
     Check the CPU and memory charts, expand Per-core usage, and scroll to Storage.
     Pin Resources from More, check its first position below the rail divider, and
     verify More still opens Resources on a drawer too short for the pinned entry.
     Close and reopen Resources. Check that the disclosure resets and the charts
     leave a gap across the closed interval.

Workspace overview:
  1. Focus a second output and press Super+Shift+Tab. Check that one overlay opens on the focused output and shows workspaces from both outputs.
  2. Use Tab to enter the window list. Activate one of two windows with the same title and verify that the selected client receives focus.
  3. Check focus restoration after Escape and outside click. Remove the focused output while the overlay is open, then reopen it on a remaining output.

Launcher:
  1. Run: ${binary} --toggle-launcher
  2. The launcher opens on the focused monitor.
  3. Type a query, move selection with keyboard, launch an app, then reopen and verify recent-app ordering.
  4. Run the same toggle command again and verify it closes.

Window menus:
  1. Click All windows and verify a compact menu opens 4 px beneath its button without dimming the screen.
  2. Click a grouped app icon and verify its window list opens beneath that icon.
  3. Right-click a window row and verify actions open beside it, flipping left near the right screen edge.
  4. Right-click a single-window app icon and verify actions open beneath the icon, showing only supported operations.
  5. Search, move selection with Up/Down, keep typing, and press Enter to activate; check long lists scroll to selection.
  6. Press Escape and click outside (including right-click) to dismiss; close the target window while its actions are open.
  7. Repeat on monitors with positive and negative origins and verify each menu stays within screen edges.

Tray:
  1. Start at least one StatusNotifierItem client, for example nm-applet, blueman-applet, keepassxc, or another tray app.
  2. Verify the item appears in the topbar tray, keeps its icon stable, and shows attention styling when the app requests attention.
  3. Right-click the tray item. Check that one panel opens and a submenu opens beside it when there is room.
     With compositor animations enabled, check both submenu directions. The parent stays still
     while the submenu fades in. In a Wayland trace, check that submenu opening sends no size or margin updates.
  4. Reopen the menu for each probe. Click just outside each panel edge, in the submenu gap,
     in the unused submenu column, below the shorter panel, and on the opening monitor's bar. Each click should dismiss the menu.
     Repeat with another mouse button. Check that Escape dismisses the menu after it receives keyboard focus.
  5. Check that menu rows activate and long menus scroll. With a menu open, right-click another
     tray item and verify the replacement opens with one panel and stays open.
  6. Quit the tray app and verify the item disappears without leaving an empty slot.

Notifications:
  1. Run: busctl --user list | grep Notifications
  2. Run: notify-send "Holonight smoke" "normal toast"
  3. The toast appears on the focused monitor with the default accent and times out.
  4. Run: notify-send -t 0 -u critical "Holonight critical" "sticky toast"
  5. The critical toast stays until dismissed and uses the critical accent.
  6. Send sticky notifications with distinct --app-name values and verify queue overflow
     respects notifications.max_visible.
  7. Click the notification bell and verify the sidebar history reflects unread notifications.
  8. Keep a terminal focused with a floating application on the same workspace. Type continuously
     while sending notifications from another terminal. Verify typing stays in the terminal through
     first appearance, subsequent arrivals, replacement (notify-send -p, then notify-send -r ID),
     expiration, and recreation after the stack empties. Repeat with the pointer over the floating app.
     Record Hyprland focus events and confirm the running shell binary when investigating focus loss.
  9. Verify hover pauses the timeout, moving away resumes it, and dismiss and action buttons work.
     An explicitly clicked action may activate its destination application.
  10. Verify notifications layers already exist before the first toast, stay mapped when the stack
      empties, and do not emit openlayer/closelayer events during normal toast lifecycles. With an
      empty stack, click through its former area to the application underneath. Repeat after hotplug.
  11. Send a same-app burst while a terminal has focus:
      for i in \$(seq 1 25); do notify-send --app-name "Toast burst" -t 0 "Message \$i"; done
      Verify there is one toast with a count of 25. Expand it, verify the surface stays within
      the output, and scroll to the oldest entry. Dismiss one entry, scroll back up, and collapse
      the group. Dismiss it with the collapsed close button. Check that terminal focus survives resizing
      and scrolling, and that clicks pass through the former toast area when the stack empties.

Widgets (connected Hyprland or Sway with occupancy support):
  1. Move to an empty workspace and verify desktop widgets appear above the wallpaper and below normal windows.
  2. Open a normal window on that workspace and verify widgets hide.
  3. Close the window and verify widgets reappear without a visible rebuild flash.
  4. Edit ~/.config/holonight/config.toml widget entries and verify live rebuild behavior.

Widgets (labwc or another backend without occupancy support):
  1. Enable a clock and verify it appears after startup and live configuration reload.
  2. Cover it with ordinary, maximized, and fullscreen windows; uncovered portions should remain visible.
  3. Minimize windows or use labwc's native Super+D (ToggleShowDesktop); verify the revealed clock is current
     and advances, then restore windows and verify they cover it again.
  4. Switch between empty and occupied workspaces; widget content should not disappear due to occupancy.
  5. Verify countdowns reach Now and media widgets retain their player availability and pause-timeout rules.
  6. Check monitor targeting and hotplug; verify widgets capture neither clicks nor keyboard focus.
  7. Covered widgets may continue updating; this fallback does not detect coverage or suspend timers.

On-screen display:
  1. Change the volume (pactl set-sink-volume @DEFAULT_SINK@ +5%) and verify an OSD appears with icon, bar, and percentage.
  2. Toggle mute (pactl set-sink-mute @DEFAULT_SINK@ toggle) and verify the bar dims and the text reads Muted while the fill stays at the real volume.
  3. Change brightness and verify the brightness OSD appears with the same layout.
  4. Switch keyboard layout and verify the large short code plus full layout name appear with no bar.
  5. Change volume repeatedly and verify the value updates in place without replaying the entrance animation, and the hide timer restarts.
  6. Change volume, then immediately change the layout, and verify the content is replaced without a hide-then-show gap.
  7. Verify the OSD hides osd.timeout ms after the last change (1500 ms by default).
  8. Click through the OSD while it is visible and verify the window underneath receives the click.
  9. Move focus to another monitor and verify the next OSD opens there.
  10. Open the Audio topbar popup, change the volume, and verify no OSD appears; close it and verify the next change shows one again.
  11. Open the sidebar Quick Settings tab, change brightness, and verify no OSD appears; verify a layout change still does.
  12. Set osd.position and osd.timeout in ~/.config/holonight/config.toml and verify both apply live.
  13. Set osd.enabled = false and verify no OSD appears on any channel; set a per-channel enabled = false and verify only that channel is silent.
  14. Restart the shell and verify no OSD appears at login or during the first two seconds.

Optional visual probes:
  1. Use hyprctl monitors to find compositor-space coordinates.
  2. Use scripts/check-pill.sh --x X --y Y --color RRGGBB --tolerance 5 for targeted pixel checks.
EOF

if [[ "${mode}" == "--probe" ]]; then
  echo
  echo "Running safe probes"
  if [[ -x "${binary}" ]]; then
    "${binary}" --toggle-launcher || status WARN "launcher toggle probe failed"
  fi
  if have_command notify-send; then
    notify-send "Holonight smoke probe" "notification daemon probe from scripts/hyprland-smoke-check.sh" || \
      status WARN "notify-send probe failed"
  fi
fi

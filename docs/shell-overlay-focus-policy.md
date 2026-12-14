# Shell overlay and tooltip behavior

## Interactive surfaces

The shell allows one interactive surface across all outputs. This applies to the
sidebar, launcher, clipboard, status popups, tray menus, and window surfaces.
Tray submenus stay within their parent menu. Topbar actions, keyboard shortcuts,
and sidebar control-socket and extension requests share the same ownership rules.

Clicking an active toggle on its output closes it. A different trigger or the
same trigger on another output opens the requested surface and retires the previous
one before mapping the replacement. A normal dismissal preserves the sidebar and
launcher close animations.

An outside click on the surface's output dismisses it and consumes the click.
Clicking an exposed bar runs the bar action once. If that action leaves the
previous request active, the bar dismisses it. Taskbar window popups leave the
bar's input strip accessible. The workspace overview captures the full output.

Escape closes the active surface when it has keyboard focus. A visible-workspace
change also dismisses the active surface. Moving between monitors without changing
the visible workspaces leaves the surface open.

On Hyprland with layer-shell v4 or later, the sidebar uses on-demand keyboard
focus so Hyprland can focus the destination workspace during a keyboard switch.
The sidebar uses exclusive keyboard focus on other backends and older
layer-shell versions.

A tray menu owns the active request while the shell waits for its D-Bus reply.
Replacement, dismissal, failure, or removal of the requesting output invalidates
that request. When the shell dispatches an app-owned menu fallback, the app
takes responsibility for its menu.

## Topbar tooltips

A tooltip appears after 450 ms of hover. A bar press hides it and cancels any
pending reveal. Tooltips stay suppressed while an interactive surface is opening,
open, or closing. A hover interrupted by a press or a surface has to leave and
re-enter before starting another delay. The tooltip surface is pointer-transparent.

Compact widgets center their tooltips. The active-window widget and tray icons
anchor horizontally at the pointer position when the tooltip appears. Placement
clamps to the output edges. For the active-window tooltip, motion within 4
logical pixels of the reveal position keeps it visible, including motion on
scaled outputs. Motion beyond that radius dismisses it until the pointer leaves
and re-enters. Content changes update the text and icons in place and preserve
the anchor and movement origin. Each hover owns its tooltip, so events from
another widget cannot update or dismiss it.

## Ownership and lifecycle

`ShellApplication` coordinates opening requests at the surface managers' entry
points. The managers retain their Wayland hosts, QML content, and normal dismissal
paths. The coordinator uses the trigger and output to resolve toggles and the
request generation to guard dismissal queued behind a bar action. The tray model
checks its request before processing asynchronous results or dispatching a fallback.

Run the [Hyprland smoke checklist](../scripts/hyprland-smoke-check.sh) for compositor
stacking, keyboard focus, and input routing. The Qt suites cover request replacement,
stale D-Bus replies, bar input and tooltip hover behavior.

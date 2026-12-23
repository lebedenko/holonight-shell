# Workspace overview

Super+Shift+Tab in the supplied Hyprland, Sway and Labwc session configs opens the workspace overview. The equivalent control command is `holonight-shell --toggle-workspace-overview`. The separate window switcher keeps `--toggle-window-overview`.

The overview uses one transient layer surface and lists workspaces across outputs. On HoloNight Desktop, Launcher, Window overview and Workspace overview open on the monitor under the pointer when invoked by shortcut. If the compositor lacks the pointer query, Shell uses the focused output. Labwc identifies the focused output when its active window reports a single output. The shell uses the primary output when the compositor cannot identify the focused output. Arrow keys or H/J/K/L move the selection, Tab switches between workspaces and windows, Enter activates, and Escape or an outside click closes the overlay. Clicking a workspace or window activates it directly.

Numbered backends provide the IDs mapped to their numeric slots. The shell fills gaps from 1 through 10 and keeps additional reported workspaces. Named backends keep compositor order. Hyprland and Sway cards scale validated logical rectangles against the workspace's output. Missing rectangles use equal-sized tiles. The selected workspace also has a list for small or overlapping windows, including windows in Sway tabbed or stacked containers. Windows with unknown membership have their own section. On standard labwc all windows use a global grid and workspace buttons leave unknown occupancy blank.

The overview uses the compositor snapshot and catalog independently of the taskbar policy. Exact activation uses Hyprland addresses, Sway container IDs and Labwc toplevel handles. The shell validates selections against the latest snapshot, and Hyprland and Sway recheck queued exact commands after refresh. Selection follows stable workspace and window IDs across updates.

Build the shell and its integration plugins against the provider revision that publishes
`CompositorWindow::foreign_toplevel_identifier`. Integration interface 5.0 guards the
snapshot layout. See the [umbrella contract and dependency order](../../../docs/initiatives/workspace-overview.md).

## Spatial cards in HoloNight Desktop

[Membership v4](../../../docs/sdd/workspace-spatial-layout.md) supplies a
separate layout while the overview is open and unlocked. A card preserves the
aspect ratio of the whole desktop, including gaps. Output and window coordinates
are already logical. Each monitor clips a copy of the full window at the same
desktop position. Each monitor with no intersecting window preview shows
its own Empty label. A spanning window occupies both monitors. Only miniature delegates follow compositor stacking so a
click or drag targets the top exposed window. The selected workspace list
retains catalog order for keyboard navigation and access to covered windows.

Minimized windows and windows without visible geometry use the symbolic strip.
Pinned windows stay in the separate list. If capture is unavailable, the icon
and title still occupy the reported rectangle. Layout changes leave capture
requests and selection intact.

## Move a window in HoloNight Desktop

With membership v3, drag a preview or a window in the selected workspace list
onto another card. Empty cards accept drops. Hold the pointer near the top or
bottom to scroll. Escape or dropping outside a destination cancels the drag.
A click below the platform drag threshold still activates the window.

For keyboard moves, press Tab to select windows, choose one, press M, then
use arrows or H/J/K/L and press Enter. Escape cancels targeting. The source
uses the primary outline, the destination uses the focus ring, and Active
labels the current desktop. Pinned and unresolved windows cannot move.

The overview stays open and selects the moved window once the compositor
confirms its new workspace. The active desktop and window state are preserved.
Capture permission is optional. See the [M4 contract](../../../docs/sdd/workspace-window-moves.md).

## Live previews

On Hyprland, the shell joins the full address from `hyprland-toplevel-mapping-v1` to
the window catalog. On Sway, the provider supplies the optional
`foreign_toplevel_identifier` from `GET_TREE`, and the shell joins it to
`ext-foreign-toplevel-list-v1` by exact string equality. Sway activation still uses
the container ID. HoloNight Desktop uses the same exact join with the paired
ID from membership v2. Version 1 retains grouped icon tiles.

A dedicated Wayland connection starts when the overview opens on a supported
backend. The shell gives the selected workspace priority among workspace cards
in the viewport, with at most eight capture sessions and one request every
200 ms per window. It negotiates 32-bit shared-memory buffers through
`ext-image-copy-capture-v1` and shares downscaled images by window ID. A new
frame updates the preview without changing the workspace model or selection.

Tiles show their icon and title while a preview is unavailable. The compositor
may wait for new damage indefinitely, in which case the last good frame stays
visible. A closed handle, lost source, or capture failure clears the preview.
Dismissing the overview or locking the session releases the capture connection
and clears all frames.

## Acceptance

- Run provider CTest, including the compositor install-consumer test.
- Run `task test`, `task qml-lint`, `task qmltypes-check` and `task architecture-check`.
- On each compositor, open the overlay on a focused second output, switch to a workspace on another output and activate one of two windows with the same title. Remove the output while the overlay is open, verify that it closes, then reopen it and verify that Escape and outside click restore client focus.
- Check Hyprland and Sway with tiled and floating windows, including a fractionally scaled output. On Sway also check that tabbed and stacked windows remain accessible from the selected workspace's list. On Labwc verify that the workspace buttons omit unknown occupancy and that native Alt+Tab is still available.

- Open two same-title windows with different content. Verify both previews and activate one by exact ID.
  Resize or close a window during capture. Verify that the preview clears on closure or dismissal and that missing
  capture protocols leave icon tiles available.
- On Hyprland and Sway, change a test window's content while its workspace stays inactive. Check for distinct
  preview frames or document compositor stalls. On Sway, include hidden tabbed and stacked windows and check
  physical-output sharpness at fractional scale.


## Verified preview behavior

- Live Hyprland and headless Sway 1.12 showed different previews for two same-title
  windows, activated the chosen ID, and delivered a second color from a deliberately
  changing client while its workspace stayed inactive.
- Both compositors cleared a closed window's preview and stopped requesting frames
  after dismissal. Sway resized a live shared-memory buffer to 700 × 400 and
  delivered a new frame. Hidden tabbed and stacked Sway windows returned frames for
  their exact identifiers.
- With the copy-capture global withheld, the Sway overview opened with icon tiles.
  Nested Sway at scale 1.25 also rendered previews and passed the resize and
  dismissal checks. Native Sway physical-output sharpness at fractional scale
  remains unverified. See [Sway issue #9113](https://github.com/swaywm/sway/issues/9113).

## Interactive overview in HoloNight Desktop

The overview uses 85% of the invoking screen. The inspection pane sits below
the grid on portrait screens. Pause over a workspace for 200 ms to browse
its list, then hover a window to inspect it. The list gives access to
covered windows. Pointer inspection leaves keyboard selection intact.
The inspected preview has first claim on the eight capture streams and a
1280-pixel limit. Other thumbnails follow displayed size up to 640 pixels.

Press Tab to browse windows. Up and Down select a window. Left and Right
cycle through activation, minimize or restore, and normal close. Enter
applies the highlighted action. Management leaves the overview open.
The application handles any save prompt.

With membership v5, drag onto a monitor to place a window there. A thumbnail
retains the grab point and a list row uses the center. Drop on another
workspace's header for a workspace-only move, including minimized windows.
The M key still selects a workspace destination. Escape, monitor gaps and
output changes cancel a drag. Tiled, maximized and fullscreen windows keep
their state. The compositor enforces placement rules and confirms moves.

Run the WorkspaceOverview Quick tests and the coordinated labwc smoke test
to check input, fallback behavior and the compositor round trip.

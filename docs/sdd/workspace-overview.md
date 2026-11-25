# Workspace overview

Super+Shift+Tab in the supplied Hyprland, Sway and Labwc session configs opens the workspace overview. The equivalent control command is `holonight-shell --toggle-workspace-overview`. The separate window switcher keeps `--toggle-window-overview`.

The overview uses one transient layer surface on the focused output and lists workspaces across outputs. Labwc identifies the focused output when its active window reports a single output. The shell uses the primary output when the compositor cannot identify the focused output. Arrow keys or H/J/K/L move the selection, Tab switches between workspaces and windows, Enter activates, and Escape or an outside click closes the overlay. Clicking a workspace or window activates it directly.

Numbered backends provide the IDs mapped to their numeric slots. The shell fills gaps from 1 through 10 and keeps additional reported workspaces. Named backends keep compositor order. Hyprland and Sway cards scale validated logical rectangles against the workspace's output. Missing rectangles use equal-sized tiles. The selected workspace also has a list for small or overlapping windows, including windows in Sway tabbed or stacked containers. Windows with unknown membership have their own section. On Labwc all windows use a global grid and workspace buttons leave unknown occupancy blank.

The overview uses the compositor snapshot and catalog independently of the taskbar policy. Exact activation uses Hyprland addresses, Sway container IDs and Labwc toplevel handles. The shell validates selections against the latest snapshot, and Hyprland and Sway recheck queued exact commands after refresh. Selection follows stable workspace and window IDs across updates.

Build the shell against the provider revision containing the workspace overview snapshot fields. Integration interface 4.0 rejects plugins built against the previous snapshot layout. See the [umbrella contract and dependency order](../../../docs/initiatives/workspace-overview.md).

## Acceptance

- Run provider CTest, including the compositor install-consumer test.
- Run `task test`, `task qml-lint`, `task qmltypes-check` and `task architecture-check`.
- On each compositor, open the overlay on a focused second output, switch to a workspace on another output and activate one of two windows with the same title. Remove the output while the overlay is open, verify that it closes, then reopen it and verify that Escape and outside click restore client focus.
- Check Hyprland and Sway with tiled and floating windows, including a fractionally scaled output. On Sway also check that tabbed and stacked windows remain accessible from the selected workspace's list. On Labwc verify that the workspace buttons omit unknown occupancy and that native Alt+Tab is still available.

Live previews are a follow-up gated on verified identity and repeated frame delivery for the same window.

# Sidebar session overlay

The sidebar footer opens Session on its own output. The shell coordinator retires the sidebar before creating the overlay. The overlay uses all four anchors, the Overlay layer, exclusive keyboard focus, and a full input region. Its exclusive zone of -1 lets it cover the bar without reserving desktop space.

The QML backdrop composites 60% black over the live desktop. Compositors can optionally apply blur to the `session-overlay` layer namespace. The centered panel wraps tiles and scrolls vertically on constrained outputs. Its identity header uses the local account data and authentication avatar artwork.

Lock and Suspend commit directly. Log out, Restart, and Shut down move focus to Cancel in an inline confirmation view. Keyboard activation ignores auto-repeat, and the surface accepts only one commit. The surface retires before the application invokes SessionService, which continues to report command failures through its existing notification path.

Ordinary dismissal fades the overlay out. Replacement, session lock, output removal, and layer-shell loss retire it immediately. Each opening creates a fresh QML root. A queued commit is tied to the current surface generation.

Acceptance covers footer monitor routing, input and confirmation with fake commands, and layer policy offscreen. In Hyprland, open from the sidebar on a secondary output, verify the overlay covers that output and focus moves into it, exercise confirmation through Cancel, and verify dismissal restores ordinary desktop input.

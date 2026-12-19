# Configurable top bar

The [configuration contract](../config.md) lives in the installed shell config
library. BarLayoutConfig supplies IDs, order and fill targets. The parser appends
missing IDs, logs unknown or repeated IDs, and rejects malformed arrays and
unsupported fill targets during schema validation. Weather and Taskbar retain
their existing visibility keys and notifications.

ConfigService publishes valid layout changes through BarLayoutPresentation.
Each output positions the same persistent section instances by their current
availability. This preserves transient state and lets data services serve
other surfaces while sections are hidden. A signed overlap describes the two
edges of each join. A missing neighbor or expanded spacer creates a cut end.
The selected window section takes free space while available. Otherwise the
movable spacer takes it. Bounded window sections shrink to their content
minimums before the row scales down on very narrow displays.

Regression coverage includes the package writer and validator, ConfigService
reload, QML composition, animated transitions, empty tray, paused playback,
window management and the empty bar. Check popup anchors and both output
layouts in a compositor after changing join or width rules.

Statuses positions persistent slots in normalized widget order. Each slot
reports availability independently of its inherited visibility so the last
device can disappear and return while the section is hidden. The layout
uses animated widths and excludes disabled widgets from spacing. The bar
omits the frame and both joins when the row is empty. Composition tests
cover recovery, reordering and popup coordinates.

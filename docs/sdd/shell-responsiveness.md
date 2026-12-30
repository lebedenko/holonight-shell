# Shell responsiveness

## Deferred icons

Shell sets `holonightDeferredIcons` on the application before creating
engines. Install the corresponding Holonight.Core and Holonight.Controls
modules together. The setting covers icons inside shared delegates.
Legacy icon URLs request asynchronous pixmaps. Storage and the system
logo supply ordered exact candidates. Keep the size reserved and use
`resolvedName` for the actual choice. The primary storage item must stay
visible on failure because hiding it cancels the request and clears its
error state.

Exercise a delayed search spanning toast dismissal, unread changes,
sidebar teardown and a new notification. Check the loaded module hashes,
watch for main-thread icon probes and time view deletion separately.

## Surface and model publication

The [SR6 measurements](../../../docs/sdd/ecosystem-performance.md#sr6--repeated-surface-creation)
identified repeated QML loading as the dominant part of opening several
surfaces. Each of the launcher, sidebar, window overview and status popup
managers now creates a private QQmlEngine on first use. The engine retains
compiled components and image providers across opens. Views, root objects,
initial properties, output selection and layer roles remain per open.
The status popup and its dismiss overlay share one engine. Both window
overview modes need their providers installed whichever mode opens first.

`SurfaceEngine::prepare` consumes the manager's provider setup once.
Keep per-open work out of this callback. The engine is application-owned
and the manager queues its deletion on destruction, after its hosts have
queued view deletion. Exercise close and immediate reopen, a different
monitor or tab, both overview modes, clipboard images, popup replacement
and quit during a pending sidebar load. Check idle CPU and retained memory
after exercising all managers. Engine reuse trades memory for lower
repeated setup costs.

Keep the drawer geometry, rail, focus and keyboard handlers available
while the selected page incubates. Switching tabs replaces the loader
source. Closing cancels unfinished work and keeps completed content
through the slide-out. Coalesce repeated history changes on the QML event
loop. The sidebar opens Settings for per-application rules.

The launcher keeps search and keyboard routing in the root. Only the
visible mode observes the results model. The browse side panel incubates
separately. A repeated show on the same output preserves the open view.
Search delegates synchronously load just the selected row type, keeping
the row available for immediate pointer input and keyboard selection.
The sidebar and launcher sample loader readiness when closing begins.
Binding `active` to the same loader's `status` caused a binding loop when
an unfinished page was cancelled. Reopening clears cancellation.

LauncherModel scores a private snapshot on the GUI thread. Before
publishing it signals `resultsChanging`, then removes obsolete ranges,
remaps surviving desktop files and actions, inserts new ranges, moves
retained rows and reports changed roles. `resultsPublished` allows the
service to restore selection once. Catalog changes retain desktop file
and desktop action ID, falling back to the command for actions without
IDs. Typing selects the first match. An identical catalog skips row
publication. Check persistent indices, action changes, duplicate paths,
empty results and selection while typing with QAbstractItemModelTester.

## SR7 — Launcher mode changes

The [SR7 measurements](../../../docs/sdd/ecosystem-performance.md#sr7--launcher-mode-changes)
showed that the search list still contained the new browse rows during
selection restoration. In the first 31-clear probe it held 177–183 rows.
The median time spent emitting `selectedIndexChanged` was 5.28 ms, versus
0.31 ms publishing rows. The extra work came after publication.

`LauncherService::setQuery` stores the trimmed query before updating the
model. At `resultsChanging`, read that value to determine which mode the
model is about to publish. The visible mode follows `queryChanged`, sent
after the service restores selection. Bind each list only while both
modes agree. This detaches the outgoing list before the first row change
and leaves the incoming one detached until selection is ready. Typing
within search, refreshing the catalog and changing categories retain
their active observer and incremental updates.

Keep the search field, keyboard routing, results and filter state in the
fresh view. Hide search details as soon as clearing starts. A hidden
panel skips filter and desktop action delegates, selected item lookups,
recent-use formatting and icon requests. Create empty states only when
needed. The first request for the mode menu creates it synchronously
and subsequent requests reuse it until the view closes.

Check immediate typing, Backspace and Escape, selection after a catalog
refresh, empty results, desktop actions, filter restoration, pointer
movement and clipboard recall. Compare the first keystroke separately
from the full typing sequence. A cheaper open can mask slower first
input.

Across the final 93 rounds per build, clear-event p95 fell from 13.84
to 10.41 ms and typing p95 from 14.64 to 12.73 ms. Repeat dispatch p95
fell from 21.55 to 16.35 ms. Already-focused acknowledgement p95 was
27.23 and 19.48 ms in the two candidate boots. Overlapping launcher
dispatch still delayed receipt of activation requests. Keep M13g
qualification paused.

## Shutdown

Session diagnostics copy the environment, application directories and
cursor theme at refresh time. Each worker retains the runner and bus
probe. Destroying the service disconnects publication while the inputs
remain valid until the last job finishes. Exercise this with a blocked
probe and release it only after service destruction.

Relink the shell against the staged HolonightQt::Wayland static library
after changing layer teardown. Check that Qt-initiated quit releases
each role before its native surface and that a retired view cannot
deliver errors to a reopened host. Check the protocol trace even when
the process exits successfully.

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

Keep the drawer geometry, rail, focus and keyboard handlers available
while the selected page incubates. Switching tabs replaces the loader
source. Closing cancels unfinished work and keeps completed content
through the slide-out. Coalesce repeated history changes on the QML event
loop. The sidebar opens Settings for per-application rules.

The launcher keeps search and keyboard routing in the root. Only the
visible mode observes the results model. The browse side panel incubates
separately. A repeated show on the same output preserves the open view.

LauncherModel scores a private snapshot on the GUI thread. Before
publishing it signals `resultsChanging`, then removes obsolete ranges,
remaps surviving desktop files and actions, inserts new ranges, moves
retained rows and reports changed roles. `resultsPublished` allows the
service to restore selection once. Catalog changes retain desktop file
and desktop action ID, falling back to the command for actions without
IDs. Typing selects the first match. An identical catalog skips row
publication. Check persistent indices, action changes, duplicate paths,
empty results and selection while typing with QAbstractItemModelTester.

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

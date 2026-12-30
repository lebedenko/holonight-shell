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

## SR7b — Launcher dispatch and activation overlap

See the [SR7b measurements](../../../docs/sdd/ecosystem-performance.md#sr7b--launcher-dispatch-and-activation-overlap)
for both activation series and the cold samples. The launcher starts
lazily, reuses its engine and creates a fresh view for each new surface.
The field, key routing, selection and active result list stay synchronous.

The first component load can block without consuming GUI CPU. In the
baseline activation trace, resolving the component took 35.83 ms wall
and 0.39 ms on the GUI thread. Runnable delay did not increase. A
separate syscall trace showed 24.95 ms in futex calls during the first
source load. Repeat component resolution took at most 0.03 ms in the
activation trace. Repeat construction and the first configured layout
both occupied the GUI thread.

Keep the existing asynchronous browse component. Prepare hidden search
details as the panel fades in. If a query arrives first, finish the
loader synchronously so filtering works immediately. Keep the loaded
panel across clears to preserve its filter. A clipboard switch resets
the filter. Closing cancels pending loaders and retains completed
content for the closing animation. Reopening clears the cancellation
flags. The loaders belong to the view, so replacement, output removal
and shutdown need no separate work queue.

Keep the footer synchronous. Completing it at the first nonzero size
reduced dispatch time but competed with layout and incubation before
activation receipt. The first swap alone cannot detect that regression.

The final KVM comparison reduced repeat dispatch p95 from 15.99 to
13.11 ms and command to first swap from 37.33 to 32.18 ms. First-key
p95 fell from 16.89 to 14.81 ms. Clear rose from 9.48 to 9.81 ms.
Already-focused acknowledgement p95 was 27.30 / 26.53 / 18.60 /
20.91 ms. In a separate candidate trace, receipt followed the end of
a 10.82 ms configure by 0.04 ms after a 15.26 ms source load.
Keep SR8 and M13g qualification paused. M13h remains deferred.

## SR7c — Launcher activation overlap

See the [SR7c measurements](../../../docs/sdd/ecosystem-performance.md#sr7c--launcher-activation-overlap).
The first accepted launcher or clipboard request prepares the private
engine and image providers, then starts asynchronous component resolution.
The pending component identifies the request generation. It owns its
queued completion, which checks identity, mode, output and provider before
creating a surface. A pending request owns the interactive slot even
though no window exists. Hide, replacement, output removal and provider
loss retire it immediately. Destruction drops outstanding callbacks.
An error clears the failed unit after the loader callback returns and
releases ownership so a retry can resolve the URL again.

The ready path still creates a fresh view with exclusive keyboard
interactivity. Subsequent opens use synchronous creation in the same
engine. Only the compositor can deliver keys to the launcher once the
keyboard is routed to that surface. Shell never redirects keys from
the previously focused client.

The synchronous footer uses the column width and settles wrapping
before the column allocates the results viewport. Attach the browse
model when that viewport has positive height and reapply the service
selection on attachment. This removes the throwaway first row and
keeps navigation during initial sizing aligned with the launch target.
Search, shortcut hints, visible delegates and opening animations retain
their existing behavior.

Cold overlaps now pass 20 ms in all four qualification boots.
Already-focused p95 was 28.20 / 29.94 / 18.33 / 24.16 ms including
every sample. Repeat dispatch p95 improved from 16.98 to 13.81 ms
and command to swap from 36.84 to 33.75 ms. Combined dispatch and
configuration p95 remained above 27 ms. Keep SR8 on hold.

### Separate proposal for the initial Wayland configure

In the first qualification boot, repeat request 55 spent 12.16 ms
in socket dispatch. Wayland processing then took 10.58 ms. Activation
receipt followed 0.02 ms later. The diagnostic build separately
confirmed that configuration can include the entire first swap.
Shell's queued notification comes after `LayerSurfaceHost::handleConfigure`
has already applied the size and shown the view.

Prototype an opt-in setting in HolonightQt::Wayland for a launcher
experiment. Acknowledge the configure serial promptly, then queue the
first resize and show on the host's event loop. Retain the latest
acknowledged size if several configures arrive before presentation.
Check the role generation and output again before showing. Drop pending
presentation on close, failure or replacement. Publish `configured`
only after applying the size and showing the live view. Preserve
immediate presentation for existing consumers.

A queued presentation gives other events a chance to run. It cannot
guarantee D-Bus delivery order. Compare receipt, keyboard enter, early
typing, first swap and focus across the same sequential series before
adopting the setting. Reject it if keyboard routing or presentation
regresses, or the two operations still precede receipt. No shared
contract or activation change ships in SR7c.

## SR7d — Initial Wayland configuration

Keep SR7c. The [local measurements](../../../docs/sdd/ecosystem-performance.md#sr7d--initial-wayland-configuration)
show that moving presentation to a normal queued callback sometimes
lets activation run first. It did not meet the 20 ms gate in every boot.
The experiment and its tests remain in the disposable build tree.
There is no new HolonightQt option or change to launcher dismissal.

The prototype acknowledged each serial immediately. Only launcher and
clipboard deferred their first resize and show. While waiting, the host
kept the latest nonzero extent on each axis. The queued callback checked
the role generation, output and provider before applying the size,
publishing the configured state, showing the view and emitting
`configured()`. Later resizes stayed synchronous. Dismissing an unshown
view released ownership immediately.

Two qualification traces explain why this was insufficient. Times start
at dispatch-client launch. In candidate boot 1, request 49 ran the socket
handler from 0.53 to 13.46 ms, then the queued host callback from 14.37
to 24.60 ms. Activation reached the service at 24.68 ms. In boot 2,
request 37 reached it at 23.57 ms, **before** the host callback at
23.87 ms. A Qt Quick incubation event occupied 13.59–23.51 ms. Even
when activation wins the race with presentation, it can already be late.

### Proposal for a separate activation-dispatch experiment

Start with the disposable activation service and the existing bounded
[request contract](../../../docs/sdd/keyboard-shortcuts.md#m13f-opt-in-application-activation). Measure
client start, bus submission, service entry, dispatch to the catalog
owner, decision, reply, client exit and independently observed focus.
Correlate requests by sender and serial. Service entry alone cannot tell
us when the message first became available.

Compare the current path with a dedicated D-Bus receiver in a diagnostic
guest. Give it its own event loop and connection. It can validate the
request shape and post a single request to the owner. Keep profile and
desktop resolution, window selection and commands on their owning thread.
Measure the wait for that thread separately. If this only moves the
queue, stop before considering a production receiver.

An independent decision would require an authoritative stream of
committed compositor state with an enumeration fence, ordered updates
and invalidation on disconnect. A copy of the GUI catalog can be stale
while the GUI thread is busy. Never infer focus from that copy or read
QML models across threads. Preserve identity ranking and ambiguity
checks. Revalidate identity, activation, minimization and supported
operations before acting. Keep command validation and submission with
the backend owner. Reply `AlreadyFocused` only for a confirmed active,
non-minimized target and `FocusAccepted` only after command acceptance.
Preserve failure and timeout semantics without replay or fallback launch.

Race focus changes, close and ID reuse, restore, provider loss, profile
replacement and shutdown against receipt. Require one terminal result
per request, no wrong-window actions and no stale successes. Repeat the
two sequential activation series with all overlaps, the 20 ms per-boot
acknowledgement and 50 ms confirmed-focus gates, and the keyboard,
first-swap and idle checks before proposing adoption. Keep SR8 on hold.

## SR7e — Activation dispatch isolation

**Reject the dedicated receiver and retain SR7c.** The
[matched pilot](../../../docs/sdd/ecosystem-performance.md#sr7e--activation-dispatch-isolation)
failed both the per-boot acknowledgement gate and the repeat-miss
criterion. Keep SR8 on hold. The experiment lives entirely under
`build/shell-responsiveness/SR7e/` in the umbrella checkout.

Both variants used a separate connection owning `org.holonight.SR7e`
in the guest. The experimental path, three-string method, results,
15-second timeout and disabled autostart stayed unchanged. In A the
GUI thread received and decided directly. In B a dedicated QThread
validated the action and bounded strings, retained the delayed call
and queued one normal-priority operation. The GUI owner reread the
profile, resolved desktop identity and ambiguity, ranked live catalog
matches by identity and activation history, and handled restore and
activation. Only the result crossed back. A single completion guard
covered replies, peer loss, expiry and teardown. The receiver kept
the bus message and never accessed QML or compositor objects.

For repeat overlaps the median time from client submission to receiver
entry fell from 1.94 to 0.43 ms. The median wait from queue submission
to GUI execution rose from 0.02 to 9.36 ms. Median time from submission
to decision rose from 2.56 to 10.30 ms and to reply submission from
2.63 to 10.58 ms. These are separate medians over eight calls per build.

In B1 request 37 the monitor saw the call at 12.86 ms after client
start. The receiver entered at 12.87 ms and queued at 13.07 ms.
The GUI was inside show from 12.85 to 28.89 ms, consuming 15.64 ms
of thread CPU with no recorded increase in runnable delay. Execution
began at 28.97 ms, the decision finished at 29.20 ms and the reply
was submitted by 29.27 ms. The client exited at 30.49 ms. In A2
request 37, show ended at 22.60 ms but Qt Quick incubation occupied
22.72–30.88 ms before receiver entry at 33.51 ms. Both paths depend
on when the GUI can next run the decision.

### Separate proposal for committed compositor state

Investigate whether a backend owner can consume ordered compositor
updates independently of GUI dispatch. Start with a read-only shadow
experiment. Identify the enumeration fence, per-connection generation,
commit boundaries and ordering guarantees for focus, minimization,
identity and capabilities. Invalidate on gaps, disconnect, provider
replacement, close or identifier reuse. Compare shadow decisions with
the committed stream and independent fixture observations during GUI
stalls. A copy published by the blocked GUI cannot establish freshness.

Before considering a live decision, establish how the owner could
validate the current profile and desktop mapping without reading a
GUI model. Preserve ambiguity checks, ranking and history. Require
a complete current generation and confirmed active, non-minimized
identity for `AlreadyFocused`. Revalidate the target and operations
on the backend owner before restore and activation. Require command
acceptance for `FocusAccepted`. Fail closed on uncertainty without
replay or fallback launch. Race updates and cancellation against each
boundary and require one terminal outcome. If the provider cannot
establish independent ordering, return to reducing synchronous show
and incubation work. No ownership change was implemented in SR7e.

## SR7f — Independent compositor state

**Stop at the protocol check.** An independent connection can observe
the latest committed properties and still choose the wrong existing
window under the current Shell history rule. Keep SR7c and the GUI
decision owner. Resume work on synchronous show and incubation costs.

### What each observer knows

System Services binds the labwc foreign-toplevel manager and queues
`wl_display_sync` after binding. The manager has no enumeration-complete
event. The callback orders the bind and its resulting announcements
on this connection. Require the callback and a first `done` for every
live handle before trusting the inventory, including an empty one.
`LabwcBackend` can advertise listing sooner. Its enumeration check
guards workspace membership projection. Listing alone cannot establish
M13f readiness.

Title, app ID, outputs and state accumulate per handle. A state array
replaces the flags, including activated and minimized. `done` commits
that handle alone. Until a pending update commits, a conservative reader
must withhold decisions that depend on it. There is no shared focus
transaction across handles. Even a second sync cannot order another
connection's event dispatch, GUI publication or D-Bus request. A switch
can also follow the fence before the reply.

Treat each bind as a fresh generation. Retire a closed handle immediately,
including its history. Discard the generation and outstanding fences on
manager loss, disconnect or replacement and enumerate again. Reused wire
IDs and matching app IDs cannot establish continuity. LabwcWindow assigns
a fresh UUID per wrapper. The backend clears its wrappers on provider
loss and schedules a retry. A rebind supplies current properties without
prior activations.

The backend derives operations from protocol version. Activate, minimize,
restore, maximize, unmaximize and close are available from v1, fullscreen
and its inverse from v2. Actual activation also needs a live seat.
Only the command owner can revalidate the target and accept restore
and activation. A read-only observer cannot infer `FocusAccepted`.

### Same commits, different targets

`ForeignToplevelState` records activation edges for active-output
selection. Window selection uses a different history. A zero-delay
timer combines pending publications in `LabwcBackend`. CompositorService
replaces WindowCatalog with the published rows. The catalog increments
history only for newly active IDs at replacement and prunes missing IDs.
M13f rejects ambiguous desktop mappings, ranks exact desktop ID above
StartupWMClass above explicit alias, then uses that history and finally
catalog order.

The disposable probe used private wlroots v3 connections, the real
ForeignToplevelState and WindowCatalog, and identical M13f and SR7e
selection code. It modeled backend publication with a Qt zero timer.
Unique fixture titles identify A and B with the same exact app ID and
C with another. Starting at A, the provider switched to B and then C.
All clients received the same seven handle commits. Selection occurred
after dispatch settled with only C active and neither match minimized.

| Publication schedule | A history | B history | Selected |
| --- | ---: | ---: | --- |
| Publish A, B, C separately | 1 | 2 | B |
| Publish A, then drain both switches before publishing | 1 | 0 | A |
| Independent reader after each switch (S1) | 1 | 2 | B |
| Same reader after another sync (S2) | 1 | 2 | B |

The observer sees identical inputs whichever GUI schedule runs. Choosing
A instead would fail the separate-publication case. No change occurred
between selections. A control switching directly from A to C selected A
throughout. A fresh reader joining at C saw identical enumeration in both
runs, with neither match carrying history. Even preserving every commit
locally cannot recover a missed prefix.

This disproves general selection parity under the existing contract.
It does not demonstrate a false `AlreadyFocused` for a single window.
Abstaining on every uncertain history would leave stable multi-window
requests unclassified. Sharing GUI publication history would restore
the dependency under investigation. A different history authority would
require a separate contract decision. Do not advance SR7g.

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

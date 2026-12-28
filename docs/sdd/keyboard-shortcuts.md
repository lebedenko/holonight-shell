# Managed session shortcuts

The [umbrella design](../../../docs/sdd/keyboard-shortcuts.md) defines a single
profile across the four sessions. [Managed session startup](managed-wayland-sessions.md)
selects the native source exactly as before. Each new Hyprland or Sway wrapper
includes a private shortcut file immediately after that source. The file starts
empty when management is disabled, missing or unreadable. Shell leaves the
personal source intact. The marker `shortcuts.native` records the original
absolute path or `:bundled:` for a packaged baseline. Sway uses literal source inspection.

The personal Hyprland wrapper collects handles by temporarily forwarding
`hl.bind` while loading the entrypoint and its imports. Every reload starts
with a fresh collection. The wrapper restores the function even on a load
error, ignores removed and disabled handles and checks the effective keyboard
options. It can remove one ordinary matching handle with explicit approval.
The v2 wrapper also recognizes an ordinary Super+Return with the exact
description `HoloNight default: app.terminal`. With management enabled,
an absent override runs the terminal helper, while an explicit override
removes the marked binding and registers the requested alternatives.
Duplicate, flagged, device-specific and submap bindings retain ownership.
Registrations made later by callbacks, plugins or IPC are outside this guard.

UWSM exports the private session directory and, on labwc, the selected
`HOLONIGHT_LABWC_VARIANT`. Direct startup clears these markers. Shell watches
the keyboard and shortcut files in managed labwc sessions alongside existing
appearance inputs. The appearance adapter owns XML generation and reloads.

## Helper linkage

The launch observer and MIME service compile their Qt meta-objects in their
own translation units. Otherwise resolving either meta-object can pull the
entire services archive into the helper through the combined AUTOMOC object.
Link the helper with `--as-needed` so unused transitive desktop libraries stay
out of process startup. Keep profile reads and backend selection per request.
See the [M13d measurements](../../../docs/sdd/ecosystem-performance.md).

## Helper contract

* `holonight-shortcut terminal` queries `application/x-terminal-emulator` on
  each invocation independently of the profile. It scans the current desktop
  entries and submits the selected entry to ApplicationLaunchService. Before
  submission only, an unavailable selection falls back to an executable
  `$TERMINAL`, then `lab-sensible-terminal`. Launch errors are final.
* `holonight-shortcut applications` lists visible desktop entries as JSON with
  the launcher's desktop identifier and display name.
* `holonight-shortcut dispatch ACTION` reads a fresh, validated Config profile.
  A disabled profile, missing assignment, unknown action or missing application
  fails closed. Custom argument vectors and desktop entries use the existing
  [launch service](../application-launching.md). Only the action identifier
  enters compositor syntax. A stale binding cannot launch a deleted action.
* `holonight-shortcut render SESSION SOURCE` generates a startup fragment for
  Sway or Hyprland. It never dispatches actions.
* `holonight-shortcut apply SESSION` requires a finalized session. System Services
  validates the private Sway or Hyprland wrapper and handles reload and rollback.
  Personal Hyprland uses the same candidate fragment on startup and save.
  An older wrapper defers activation until a new managed login.
  Desktop and stock labwc require the adapter's `labwc-shortcuts` capability
  and `labwc-render --require-reload`. Exit status 0 indicates application,
  1 indicates failure, and 2 means live application is unavailable. Settings
  owns profile rollback. Starting a fresh managed session creates the required
  includes for sessions predating this feature.

## Local acceptance

Build against installed Config and System Services providers. Run CTest
`test_shortcuts` with `HOLONIGHT_SHORTCUT_SWAY_SMOKE=1` and
`HOLONIGHT_SHORTCUT_HYPRLAND_SMOKE=1` for actual key activation. Both require
wlrctl and private Wayland sockets. Hyprland runs inside GPU-rendered headless
labwc. Select a render node with `WLR_RENDER_DRM_DEVICE` if necessary. The tests
use temporary homes, private compositor sockets and a simulated session finalizer.
They cover both alternatives, live reassignment, disablement and Sway-to-Hyprland
persistence. Physical input, lock transitions and real UWSM login remain separate
acceptance checks.

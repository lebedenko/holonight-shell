# Launcher clipboard history

## Session behavior

The shell captures regular clipboard offers using Wayland ext-data-control v1
and falls back to wlr-data-control v1. Clipboard mode shows an unavailable
state if neither protocol can supply a data device. The service samples the
first advertised seat. Primary selection stays under the control of its
existing owner.

Clipboard offers advertise their MIME types before the selection event. The
data device uses this list to reject the entire offer if it includes
`x-kde-passwordManagerHint`. Each accepted offer requests one representation,
preferring local file references, then encoded images, then plain UTF-8. The
service takes ownership only on explicit recall. Clears leave the current
clipboard empty and keep previous history entries available for recall.

`wl-clip-persist` is an optional session helper for conventional paste after
source exit. A filtered helper's handoff deduplicates against the original
capture. Users control helper startup and configuration. See the
[setup guide](../../README.md#clipboard-history).

## Ownership and bounds

The executable owns the service, its private Wayland connection, and the
launcher thumbnail provider. Nonblocking socket and pipe notifiers integrate
with the application event loop. Transfers use a five-second deadline and
allow up to four concurrent reads and four writes. Reads that reach EOF with
data within the 32 MiB limit are eligible for history. Active source and
transfer buffers retain shared byte arrays as needed to finish serving paste
requests.

History orders completed captures by offer arrival and uses the same order
for user recalls. Equal normalized payloads share one entry, and promotion
keeps its identifier. Eviction starts at the oldest end whenever either the
100-entry or 128 MiB payload budget is exceeded. The history stores original
UTF-8 and image bytes. File references normalize to local URI lists and
round-trip through both URI-list and GNOME copied-files formats, with a
`copy` action on recall. Thumbnails are scaled from in-memory images off the
GUI thread and have a separate decode size limit. The shell writes no
clipboard payloads to logs or disk caches.

## Launcher integration

The existing surface owns the active mode. Apps and Clipboard commands open
their mode, switch an open launcher in place, or close the requested mode
when it is already active. The mode menu and Alt+Down use the same state.
Mode changes clear search and return keyboard focus to the field. Clipboard
rows use the launcher's shared result delegate and restore entries without
automating paste.

## Acceptance

Focused tests cover MIME rejection, exact recall formats, local Unicode file
references, search, duplicate promotion, eviction, command decoding, and
launcher keyboard interactions. Run the shell's QML lint, QML types, and
architecture checks.

In an isolated Hyprland session, verify text, a transparent image, and a
Unicode file reference can be recalled after the source exits. Repeat with
the filtered persistence helper and verify regular paste after source exit
and a single history entry after handoff. Use synthetic sensitive data with
`wl-copy --sensitive` and a dummy KeePassXC entry, then verify that history
excludes both and the clipboard remains empty after clearing.

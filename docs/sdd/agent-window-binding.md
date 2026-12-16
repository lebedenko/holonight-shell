# Agent window binding

The Active Window section needs stable identity even when several terminals
share a process and an agent replaces its title. Only the activity daemon may
bind a session. Resolve its ordered lineage against the window inventory with
the existing nearest-PID and exact-title rules. Retry pending matches every
25 ms for up to 350 ms so the compositor can publish the launch title.

Keep the opaque window ID in the compositor service. Route matching activation
descriptors through the existing validated window command. Older callers can
still use ordinary lineage activation. Remove bindings on session removal,
window loss or activity service owner change. A fresh shell can recover a
session only if the replayed descriptor still identifies a window.

For each bar output, match the active app and live title against the inventory
and prefer the activated window. Ambiguous matches and multiple agents in one
window keep the normal terminal presentation. Only identified Codex windows
lose a leading spinner and space. Tabs and splits have no independent identity.

Exercise shared PIDs, delayed updates, changed titles, multiple outputs,
focus by retained ID and cleanup with CompositorService and
WindowActivationServerTest. Run the ActiveWindow Quick tests offscreen.

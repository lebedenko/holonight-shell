# Notification settings

The sidebar keeps history and quick actions. Its gear closes the drawer and
requests the Notifications page through Settings activation. The existing
notification model remains authoritative for discovery, filtering and storage.

Shell exports `org.holonight.Shell.NotificationSettings1` at
`/org/holonight/Shell/NotificationSettings1` before claiming
`org.holonight.Shell` on the session bus.

- `Snapshot() → s` returns a JSON object with `daemonConflict`,
  `daemonConflictOwner` and `rules`. Each rule contains `appName`, `displayName`,
  `displayIcon`, `enabled` and `urgencyFilter`.
- `SetEnabled(s,b) → b` and `SetUrgencyFilter(s,i) → b` use the exact application
  name. Unknown names and filters outside 0–3 return false. A true result
  means the live model accepted the edit. Disk writes remain asynchronous.
- `Changed()` invalidates the snapshot on discovery, rule edits, metadata
  updates or daemon conflicts. Timestamp-only updates are silent.

Verify name validation, signal counts and conflict reporting in the app tests.
Use an isolated bus to test live filtering and restart persistence with
`$XDG_CONFIG_HOME/holonight/notification-rules.json`.

# Sidebar Resources

Resources is a built-in sidebar page that opens from More or
`holonight-shell --open-sidebar resources`. Its unpinned default preserves
the primary rail. Pinning puts it first below the rail divider and uses the
existing More overflow calculation. Extension order and pin preferences
have their own keys.

The shell owns a single ResourceMonitorService for all QML engines.
Each drawer registers demand while active on Resources. The service starts
its timers with the first consumer and stops them with the last. It reads
Linux accounting snapshots on activation and every second. CPU uses
successive snapshots. RAM uses MemAvailable, and swap uses
SwapFree. Chart points use elapsed milliseconds and expire after two minutes
of sampling time measured against the monotonic clock. Missing values and
new sampling sessions break the lines.

Storage refreshes on activation and every 30 seconds, with at most one
outstanding worker query. It filters
mountinfo before asking QStorageInfo for capacity. The service compares the
worker's session with current demand before publishing a result. If a drawer
reopens while a stale query finishes, the service immediately queues a fresh
query for the new session. Only read-only metric snapshots are exposed to QML.

The drawer uses its existing scroll viewport. Cards stack below 320 logical
pixels of content width. The per-core disclosure starts collapsed and uses a
keyboard-operable Qt Quick control. Unit and QML tests exercise the parsing,
sampling lifetime, worker handoff, pinning, and layout. Live compositor
acceptance covers CLI selection, overflow, scrolling, and closing/reopening.

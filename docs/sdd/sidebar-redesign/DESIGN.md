# Full-height sidebar drawer

The sidebar uses the compositor-configured dimensions of its per-output, zero-exclusive-zone layer surface. This observes reservations from the top bar and any other panels. The QML drawer applies 10 logical pixels of clearance to that rectangle and caps its width at 500. Horizontal translation animates the frame as a unit. The rail, title, and footer have fixed positions within the frame and each page scrolls within its body.

SidebarManager still owns surface lifetimes and popup handoffs. Area capture resolves the executable before closing and launches after closing the layer role. Reopening the drawer or retiring its host discards the pending capture. The settings shortcut activates the Settings application over the session bus.

The Calendar grid requests up to 42 days from the existing cache, including events that cross the start of the range. Timed events use local day boundaries and all-day events use their stored dates. The grid refreshes on month and cache changes. Overview limits the upcoming list presentation to three events.

The notification service publishes history changes independently of unread-count updates. Both pages share a preview row and the Notifications page can expand groups by app. Clear all queues an empty snapshot for disk persistence through the existing store while live toast state remains available.

Extension IDs continue to route through the startup manifest. Preferences store order and pinning by ID independently of the registry indices. The rail reserves space for the built-ins and More, then puts as many pinned extensions as fit beneath the divider. Outage Watch remains an extension page. An Overview card requires a provider contract.

Acceptance covers fixed geometry through built-in and extension changes, narrow widths, interrupted close, area capture ordering, calendar date boundaries, and persisted history clearing. Check the compositor’s reserved area and compare the title, right edge, and footer through Overview, Calendar, and Outage Watch at normal and fractional scales.

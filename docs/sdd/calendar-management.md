# Read-only calendar management

The calendar service owns the model for the session. Presence follows configured
accounts even while offline. Hidden agenda rows do not participate in tab order
or layout. The grid and date stay available without sources.

Key providers, reminders and cache metadata by provider type and stable table
name. Hash endpoint, user, secret reference and filters to detect changes across
restarts. Display-only edits keep the existing provider. Schema 6 replaces the
old single-name account index while retaining events. Startup also prunes
orphan event and sync rows. Retirement aborts HTTP requests on their worker,
and completion checks provider identity before changing the cache or status.

ICS keeps the hostname and a unique URL reference in preferences. The worker
checks the stored HTTPS host before fetching. Keyring errors leave the cache
intact. Plaintext entries keep their original fingerprint until replaced.

The standalone configuration build installs a separate `HoloNightCalendar::Client`
target for ICS checks, CalDAV discovery and Secret Service access. Follow
principal, home and collection links only on the original origin. Fetch events
using the same discovery code and existing name filters.

The session service `org.holonight.Shell` exports `org.holonight.Shell.Calendar1`
at `/org/holonight/Shell/Calendar1`. `Sources() → s` returns JSON keyed by
`type:account` with boolean busy and offline flags, last successful UTC ISO
timestamp (empty before success) and a sanitized error. Refresh on
`SourcesChanged()`. `SyncNow(s type, s account) → b` bypasses backoff while
respecting activity gates. No URLs, credentials or events cross this interface.

Schema 7 adds a collection key to events and stores collection names and remote
colors separately. Old CalDAV events retain an empty collection until the first
successful sync. Calendar1 Sources adds collections with id, name and remote.
CalDAV IDs hash normalized collection URLs, scoped by provider and account.
ICS uses default within its account. The colors array contains id=#RRGGBB
overrides. Accent bars and dots identify calendars. The client resolves overrides,
remote colors and deterministic palette hues in order and adjusts markers to
3:1 contrast on the current surface. Colors never enter sync fingerprints.

The start-based reminder query remains independent of the active and future
models. Deduplicate each reminder phase by account, collection, UID and start.
For timed cards use start <= now < end, ordered by end. A local timer revisits
the models at midnight and at the next timed start or end even while offline.
Resume and opening the sidebar also refresh them. The shared event card updates
its progress from the visible section clock. Check overlapping, overnight,
duration-only and expired events with fixed times and a live cache transition.

Verify with the installed client consumer, calendar service and HTTP tests,
and the offscreen sidebar transition test. Recurrence expansion remains separate.

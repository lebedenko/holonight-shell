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

Verify with the installed client consumer, calendar service and HTTP tests,
and the offscreen sidebar transition test. Recurrence expansion remains separate.

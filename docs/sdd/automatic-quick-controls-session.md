# Quick Controls selection in the session environment

The shared session defaults keep the platform theme and the installed plugin
and QML search paths. They leave `QT_QUICK_CONTROLS_STYLE` unset. First-party
executables keep their embedded defaults. An explicit selector continues
through session startup and activation.

In direct mode, an absent selector follows the existing stale-environment
cleanup path. The systemd user manager can remove it. A standalone D-Bus
daemon's activation API can only replace it with an empty string, which Qt
treats as unconfigured. D-Bus Broker delegates activation to systemd and
uses the manager environment.

UWSM merges login and manager environments. When the login launcher has no
selector, it passes a flag to the installed UWSM hook so the hook removes a
stale manager value before administrator and user overrides are loaded.
UWSM exports an explicit selector and removes a stale manager value. The
finalizer also clears a D-Bus-only stale selector before readiness. A selector
present in the login environment is treated as explicit.

The session diagnostics report automatic selection as normal and warn when the
systemd selector differs from the session. The managed session tests exercise
the real UWSM environment preloader for fresh and upgraded inputs and verify
that login and user-file overrides survive.

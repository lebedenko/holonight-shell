# Audio popup routes

Use the installed Audio model's device labels and application keys for the popup. Device rows and default
summaries retain the selection marker and expose full details on focus and hover. An unavailable jack cannot
be selected. The pinned master controls and existing level meter remain in place.

The recording row follows the active routes from the controller. A single recording shows the application
and actual microphone. Multiple recordings show the count and distinct microphones. A difference from
the current default is explicit. The row opens audio-applications and the gear opens audio.

Verify the popup and shared controls with Qt Quick Test, application grouping with the service tests and
the settings action with the navigation tests.

# HeadsetControl status popup

## Intent

Show headset power and supported settings independently of audio routing, Bluetooth pairing and system battery state. Keep the shell usable without HeadsetControl or HID access.

## Decisions and interface

ShellApplication registers one HeadsetService for all outputs. It discovers the executable once and polls every 15 seconds. Opening the popup requests a refresh. A single asynchronous QProcess runs discovery or one explicit write with a 1500 ms device timeout and a five-second process deadline. An in-flight query satisfies concurrent refreshes. Writes trigger a fresh query and are never retried. One retry covers failed reads before removing unavailable devices.

Only CAP_BATTERY_STATUS with BATTERY_AVAILABLE or BATTERY_CHARGING qualifies. The service groups by VID/PID because the CLI cannot target identical devices separately. The selected ID survives reordering. The last disconnect collapses the widget and closes the headset popup.

QML reads devices, selected, busy and error. The selected map separates reported and sent values. Reported values take precedence. Only a successful action matching the requested capability and device updates session memory. Selecting a preset supersedes a sent curve and vice versa. Disconnect discards that device's memory.

The service validates sidetone (0–128), inactivity (0–90 minutes), preset index and every EQ gain before targeting a write with `-d VID:PID`. JSON preset order defines numeric indices. Use reported band count, step and limits, with a five-band −12 to +12 dB integer fallback for 046d:0af7. Unknown limits disable custom EQ. Draft changes stay local until Apply.

## Acceptance

Use the service fixtures and offscreen Headset QML test to check filtering, selection, timeouts, command arguments, action failures, sizing and disconnect. With a physical headset, check each output's popup anchor and power-cycle with the receiver attached. Confirm disappearance and return on polling, with no settings sent on open or reconnect.

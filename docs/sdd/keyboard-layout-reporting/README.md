# Keyboard layout reporting

The shell observes the compositor's native layout selection. An integration plugin
can return an instance-owned `KeyboardLayoutProvider` from `createKeyboard()`.
Start observation with `start()` and publish the compositor's full layout name.
An empty name means the current layout is unavailable. The shared named provider
offers deduplication and uses the same short-code formatter as
`KeyboardLayoutService`. The service commits the full name and short code
together, then emits one layout update to the OSD. The OSD compares both labels
so a switch between English variants can show the new variant.

- HoloNight Desktop exposes the full list from the seat keymap and identifies
  the active row by group index, including variants with the same short code.
  Version 2 of the keyboard interface enables selection through the installed
  System Services Compositor client. The bar and OSD still follow seat events.
- labwc uses a separate Wayland connection with no surfaces. It selects the
  keyboard-capable seat named `seat0`, or the first keyboard-capable seat in
  registry order. For a multi-layout keymap, it waits for a valid group after
  startup and after each keymap replacement. The indicator may first appear
  after a modifier change. Keyboard removal and connection loss clear the
  current layout.
- Sway uses the installed system-services Compositor component's
  `SwayInputObserver`. The observer refreshes the reported layout from Sway IPC
  after subscription, keyboard changes, and reconnect.
- Hyprland starts with the main keyboard reported by `j/devices` and accepts
  `activelayout` events from any keyboard.
- The generic Wayland integration leaves the indicator unavailable.

Acceptance covers labwc Wayland events, Sway IPC selection and reconnect,
Hyprland startup and event regressions, plugin factories, the top bar, and OSD
switches between variants. In compositor smoke checks, switch labwc layouts
with Super+Space while an application has focus, and compare the Sway top bar
with `swaymsg -t get_inputs` after `xkb_switch_layout`.

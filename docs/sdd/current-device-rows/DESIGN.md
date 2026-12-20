# Current devices in shell popups

[ShellCurrentRow](../../../apps/shell/qml/Controls/ShellCurrentRow.qml) extends
`HnListDelegate`. A device remains current while users inspect other rows,
adjust volume or navigate with the keyboard. Only the network's `connected`
or the input or output device's `isDefault` supplies `current`. The delegate
binds checked state and ignores the ListView cursor for selection. Consumers
own labels, connection and device actions, accessibility and nested controls.

Rest shows the popup through the row. Pointer hover uses surfaceHover and
press uses surfaceElevated. Current rows use surfaceSelected, then
surfaceSelectedHover on hover, with another layer of surfaceSelected on
press. A thin selectionIndicator sits inside the control corners and clears
the focus border. The marker identifies the active device. The independent
borderFocus ring identifies the keyboard target. Disabled rows suppress
both without changing device state. Use primary and secondary text on tint.

Wi-Fi cyan, blue and urgent indicate strong (75% or better), intermediate
(40–74%) and weak signal alongside the percentage and bars. Wi-Fi keeps
the system selection accent. Audio sets `selectionAccent` to cyan for
output, blue for applications and violet for input. The marker and tint
follow the section color while the theme supplies each state's opacity.
Application rows follow the list cursor without checking a device. Their
sliders and symbolic icons use blue. Full-color artwork keeps its colors.

Verify all three signal tiers, both audio directions, pointer and keyboard
activation, nested mute and volume controls, disabled state and a cursor away
from the current device. Change appearance with a popup open and check that
the marker and tint update together without moving focus or changing devices.

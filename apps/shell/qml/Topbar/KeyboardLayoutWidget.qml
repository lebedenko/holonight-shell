import QtQuick
import QtQuick.Controls as Controls
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root
    popupId: "keyboard-layout"
    implicitWidth: KeyboardLayoutService.layoutCode.length > 0 ? 44 : 0
    available: implicitWidth > 0
    enabled: KeyboardLayoutService.layoutCode.length > 0

    Behavior on implicitWidth {
        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
    }

    iconName: "input-keyboard"
    tooltipTitle: "Keyboard layout"
    tooltipDescription: "Current input layout: " + KeyboardLayoutService.layoutCode.toUpperCase() + "."

    Controls.Label {
        anchors.centerIn: parent
        text: KeyboardLayoutService.layoutCode
        color: HoloniightPalette.textPrimary
    }
}

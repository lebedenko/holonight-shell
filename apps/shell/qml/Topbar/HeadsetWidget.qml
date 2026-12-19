import QtQuick
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root
    popupId: "headset"
    readonly property var device: HeadsetService.selected
    available: HeadsetService.devices.length > 0
    iconName: "audio-headset"
    tooltipTitle: root.device.name ?? ""
    tooltipDescription: [root.device.charging ? qsTr("Charging") : qsTr("Connected"),
                  root.device.level >= 0 ? root.device.level + "%" : "",
                  root.device.time ? (root.device.charging ? qsTr("%1 to full") : qsTr("%1 remaining")).arg(root.device.time) : ""]
                 .filter(text => text.length).join(" · ")

    HnIcon {
        id: icon
        anchors.centerIn: parent
        name: root.iconName
        size: 24
        normalColor: root.device.charging ? HoloniightPalette.primary
                   : root.device.level >= 0 && root.device.level < 20 ? HoloniightPalette.warning
                   : HoloniightPalette.textPrimary
    }
}

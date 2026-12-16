import QtQuick
import QtQuick.Effects
import HolonightShell
import Holonight.Core
import Holonight.Components

BarSection {
    id: root

    required property string barMonitorName
    readonly property var device: HeadsetService.selected
    visible: HeadsetService.devices.length > 0
    implicitWidth: visible ? 44 : 0

    scale: hoverHandler.hovered ? 1.04 : 1.0
    transformOrigin: Item.Center

    Behavior on scale {
        NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
    }

    MultiEffect {
        source: hoverFrame
        anchors.fill: hoverFrame
        visible: hoverHandler.hovered || popupTrigger.isActivePopup
        shadowEnabled: true
        shadowColor: HoloniightPalette.accentCyan
        shadowBlur: 0.58
        shadowOpacity: 0.26
        shadowScale: 1.02
        shadowHorizontalOffset: 0
        shadowVerticalOffset: 0
        autoPaddingEnabled: true
    }

    Rectangle {
        id: hoverFrame
        anchors.centerIn: parent
        width: parent.width + 16
        height: 34
        radius: 7
        color: Qt.rgba(HoloniightPalette.surface.r, HoloniightPalette.surface.g,
                       HoloniightPalette.surface.b,
                       popupTrigger.isActivePopup ? 0.6 : (hoverHandler.hovered ? 0.5 : 0.0))
        border.color: popupTrigger.isActivePopup
            ? HoloniightPalette.borderActive
            : hoverHandler.hovered
                ? Qt.rgba(HoloniightPalette.borderActive.r, HoloniightPalette.borderActive.g,
                          HoloniightPalette.borderActive.b, 0.1)
                : "transparent"
        border.width: 1

        Behavior on color {
            ColorAnimation { duration: 120; easing.type: Easing.OutCubic }
        }

        Behavior on border.color {
            ColorAnimation { duration: 120; easing.type: Easing.OutCubic }
        }
    }

    HoverHandler { id: hoverHandler }

    MultiEffect {
        source: icon
        anchors.fill: icon
        visible: hoverHandler.hovered
        shadowEnabled: true
        shadowColor: HoloniightPalette.accentCyan
        shadowBlur: 0.55
        shadowOpacity: 0.2
        shadowScale: 1.08
        shadowHorizontalOffset: 0
        shadowVerticalOffset: 0
        autoPaddingEnabled: true
    }

    ExternalIcon {
        id: icon
        opacity: hoverHandler.hovered ? 1.0 : 0.92
        Behavior on opacity {
            NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
        }
        anchors.centerIn: parent
        iconSize: 22
        iconName: "audio-headset-symbolic"
        tintColor: root.device.charging ? HoloniightPalette.primary
                   : root.device.level >= 0 && root.device.level < 20 ? HoloniightPalette.warning
                   : HoloniightPalette.textPrimary
    }
    BarTooltipArea {
        barMonitorName: root.barMonitorName
        title: root.device.name ?? ""
        description: [root.device.charging ? qsTr("Charging") : qsTr("Connected"),
                      root.device.level >= 0 ? root.device.level + "%" : "",
                      root.device.time ? (root.device.charging ? qsTr("%1 to full") : qsTr("%1 remaining")).arg(root.device.time) : ""]
                     .filter(text => text.length).join(" · ")
    }
    StatusPopupTriggerArea {
        id: popupTrigger
        popupId: "headset"
        barMonitorName: root.barMonitorName
    }
}

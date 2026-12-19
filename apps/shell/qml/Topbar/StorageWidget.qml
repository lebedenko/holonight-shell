import QtQuick
import HolonightShell
import Holonight.Core
import Holonight.Controls

// REQ-F-003/004/005: hidden (deviceCount == 0) / subdued (devices present, none mounted) /
// active+badge (at least one mounted) states.
StatusSlot {
    id: root

    readonly property int deviceCount: StorageService.deviceCount
    readonly property bool active: root.deviceCount > 0 && StorageService.hasMounted

    available: root.deviceCount > 0
    popupId: "storage"
    iconName: "drive-removable-media"
    trackedCount: StorageService.available ? StorageService.deviceCount : -1
    onCountTransition: pulseAttention()
    tooltipTitle: qsTr("Storage")
    tooltipDescription: qsTr("Manage removable storage")

    HnIcon {
        id: storageIcon
        anchors.centerIn: parent
        size: 24
        name: root.iconName
        normalColor: root.active ? HoloniightPalette.primary : HoloniightPalette.textMuted

        Behavior on normalColor {
            ColorAnimation { duration: 200; easing.type: Easing.OutCubic }
        }
    }

    Rectangle {
        id: badge
        visible: root.active
        width: Math.max(15, badgeLabel.implicitWidth + 8)
        height: 15
        radius: height / 2
        color: HoloniightPalette.primary
        anchors {
            right: storageIcon.right
            top: storageIcon.top
            rightMargin: -6
            topMargin: -4
        }

        HnLabel {
            id: badgeLabel
            anchors.centerIn: parent
            rawText: root.deviceCount.toString()
            role: HnTypographyRole.Caption
            color: HoloniightPalette.onPrimary
        }
    }
}

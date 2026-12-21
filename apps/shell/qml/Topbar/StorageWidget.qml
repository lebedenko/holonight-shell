import QtQuick
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root

    available: StorageService.deviceCount > 0
    popupId: "storage"
    iconName: "drive-removable-media"
    trackedCount: StorageService.available ? StorageService.deviceCount : -1
    onCountTransition: pulseAttention()
    tooltipTitle: qsTr("Storage")
    tooltipDescription: qsTr("Manage removable storage")

    HnIcon {
        anchors.centerIn: parent
        size: 24
        name: root.iconName
        normalColor: HoloniightPalette.textPrimary
    }
}

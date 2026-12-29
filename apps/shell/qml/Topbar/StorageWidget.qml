import QtQuick
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root

    available: StorageService.deviceCount > 0
    popupId: "storage"
    iconName: icon.resolvedName
    trackedCount: StorageService.available ? StorageService.deviceCount : -1
    onCountTransition: pulseAttention()
    tooltipTitle: qsTr("Storage")
    tooltipDescription: qsTr("Manage removable storage")

    HnIcon {
        id: icon
        anchors.centerIn: parent
        size: 24
        names: StorageService.statusIconCandidates()
        normalColor: HoloniightPalette.textPrimary
    }
}

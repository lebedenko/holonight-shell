import QtQuick
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root
    popupId: "bluetooth"
    available: BluetoothService.adapters.length > 0
    trackedCount: BluetoothService.available ? BluetoothService.connectedCount : -1
    onCountTransition: pulseAttention()
    iconName: BluetoothService.connectedCount > 0 ? "bluetooth-connected"
        : BluetoothService.selectedAdapter.powered ? "bluetooth-enabled" : "bluetooth-disabled"
    tooltipTitle: qsTr("Bluetooth")
    tooltipDescription: BluetoothService.tooltip

    HnIcon {
        id: icon
        anchors.centerIn: parent
        name: root.iconName
        size: 24
        normalColor: BluetoothService.connectedCount > 0 ? HoloniightPalette.primary
            : BluetoothService.selectedAdapter.powered ? HoloniightPalette.textPrimary : HoloniightPalette.textMuted
    }

    function registerAnchor() {
        const position = root.mapToGlobal(0, 0);
        BluetoothService.registerAnchor(root.barMonitorName, Math.round(position.x), Math.round(root.width));
    }
    onWidthChanged: Qt.callLater(registerAnchor)
    Component.onCompleted: Qt.callLater(registerAnchor)
    Component.onDestruction: BluetoothService.unregisterAnchor(root.barMonitorName)
    Timer {
        interval: 1000
        repeat: true
        running: root.visible
        onTriggered: root.registerAnchor()
    }
}

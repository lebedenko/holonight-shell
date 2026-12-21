import Holonight.Core
import HolonightShell
import QtQuick
import QtQuick.Controls as Controls

PopupHeader {
    function focusControl(): void {
        trailingItem.forceActiveFocus(Qt.TabFocusReason);
    }

    readonly property int count: BluetoothService.devices.filter(device => device.connected).length
    title: qsTr("Bluetooth")
    iconSource: "bluetooth-symbolic"
    subtitleObjectName: "bluetoothSummary"
    subtitle: !BluetoothService.available ? qsTr("Service unavailable") : !BluetoothService.adapters.length ? qsTr("No adapter") : !BluetoothService.selectedAdapter.powered ? qsTr("Bluetooth is off") : count === 1 ? qsTr("1 device connected") : qsTr("%1 devices connected").arg(count)
    trailingContent: Controls.Switch {
        id: powerSwitch
        objectName: "bluetoothPower"
        Accessible.name: qsTr("Bluetooth power")
        enabled: BluetoothService.available && BluetoothService.adapters.length > 0 && !BluetoothService.selectedAdapter.busy
        checked: BluetoothService.selectedAdapter.powered || false
        onToggled: BluetoothService.power(checked)
        Binding {
            target: powerSwitch
            property: "sizeRole"
            value: HnControlSize.Hero
            when: "sizeRole" in powerSwitch
        }
    }
}

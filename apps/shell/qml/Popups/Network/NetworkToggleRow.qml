import QtQuick
import QtQuick.Controls as Controls
import Holonight.Core
import HolonightShell
import "NetworkIcons.js" as NetworkIcons

PopupHeader {
    asynchronousIcon: true
    title: qsTr("Network")
    subtitle: !NetworkService.available || !NetworkService.wifiHardwareEnabled ? qsTr("Wi-Fi unavailable")
              : NetworkService.wifiEnabled ? qsTr("Wi-Fi enabled") : qsTr("Wi-Fi disabled")
    iconSource: NetworkIcons.current(NetworkService)
    trailingContent: Component {
        Controls.Switch {
            id: wifiSwitch
            Binding {
                target: wifiSwitch
                property: "sizeRole"
                value: HnControlSize.Hero
                when: "sizeRole" in wifiSwitch
            }
            objectName: "wifiSwitch"
            enabled: NetworkService.available && NetworkService.wifiHardwareEnabled
            checked: NetworkService.wifiEnabled
            Accessible.role: Accessible.CheckBox
            Accessible.checked: checked
            Accessible.name: qsTr("Wi-Fi")
            onClicked: NetworkService.setWifiEnabled(!NetworkService.wifiEnabled)
        }
    }
}

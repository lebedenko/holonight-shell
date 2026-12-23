pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Holonight.Core
import Holonight.Components
import Holonight.Controls
import HolonightShell
import "NetworkIcons.js" as NetworkIcons

import "../../Controls"

ShellCurrentRow {
  id: root

  required property int index
  required property string accessPointPath
  required property string devicePath
  required property string ssid
  required property int strength
  required property bool secured
  required property bool known
  required property bool connected
  required property int networkCount

  property int row: root.index
  readonly property bool showSeparator: !root.connected && root.index < root.networkCount - 1
  readonly property color signalQualityColor: root.strength >= 75
                                               ? HoloniightPalette.accentCyan
                                               : root.strength >= 40
                                                 ? HoloniightPalette.accentBlue
                                                 : HoloniightPalette.borderUrgent
  signal passwordRequested(var target)

  width: ListView.view ? ListView.view.width : 560
  implicitHeight: 64
  title: root.ssid
  subtitle: root.connected
            ? qsTr("Current")
            : (root.known ? qsTr("Known") : (root.secured ? qsTr("Secured") : qsTr("Open")))
  current: root.connected
  sizeRole: HnControlSize.Large
  dividerVisible: root.showSeparator
  onClicked: {
    if (root.connected) {
      NetworkService.disconnectActive()
    } else if (root.secured && !root.known) {
      root.passwordRequested({ ssid: root.ssid, secured: root.secured,
                               accessPointPath: root.accessPointPath, devicePath: root.devicePath })
    } else {
      NetworkService.connectNetwork(root.row)
    }
  }

  leadingContent: Component {
    HnIcon {
      objectName: "wifiNetworkIcon"
      size: 32
      name: NetworkIcons.wireless(root.strength)
      normalColor: root.signalQualityColor
    }
  }

  trailingContent: Component {
    RowLayout {
      spacing: 8

      HnLabel {
        objectName: "strengthText"

        Layout.preferredWidth: 44
        rawText: qsTr("%1%").arg(root.strength)
        role: HnTypographyRole.Body
        color: root.signalQualityColor
        horizontalAlignment: Text.AlignRight
        font.weight: root.connected ? Font.Medium : Font.Normal
      }

      SignalStrengthIcon {
        objectName: "signalIcon"

        Layout.preferredWidth: 20
        Layout.preferredHeight: 16
        signalStrength: root.strength
        activeColor: root.signalQualityColor
      }

      NetworkPopupIcon {
        objectName: "securityIcon"

        Layout.preferredWidth: 20
        Layout.preferredHeight: 20
        visible: root.secured
        name: "lock"
        iconColor: root.connected ? HoloniightPalette.textPrimary : HoloniightPalette.textSecondary
        strokeWidth: 1.6
      }
    }
  }
}

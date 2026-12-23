pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls

import HolonightShell

ColumnLayout {
  id: root

  property bool infoOpen: false

  signal settingsRequested()
  signal infoRequested()

  spacing: 6

  component NetworkAction: HnActionDelegate {
    id: action

    property bool expanded: false

    Layout.fillWidth: true
    sizeRole: HnControlSize.Normal
    leadingContentAlignment: Qt.AlignVCenter
    trailingContent: HnIcon {
      name: action.expanded ? "chevron-down" : "chevron-right"
      normalColor: action.secondaryForeground
      size: HnMetrics.iconSize(action.resolvedSizeRole)
      Accessible.ignored: true
    }
  }

  NetworkAction {
    objectName: "networkSettingsAction"

    title: qsTr("Network Settings")
    description: qsTr("Open NetworkManager settings")
    iconSource: "qrc:/HolonightShell/common/network-settings.svg"
    onClicked: root.settingsRequested()
  }

  NetworkAction {
    objectName: "networkInfoAction"

    title: qsTr("Connection Information")
    description: qsTr("Details about this connection")
    iconSource: "qrc:/HolonightShell/common/network-info.svg"
    expanded: root.infoOpen
    enabled: NetworkService.activeConnectionName.length > 0
             || NetworkService.activeIp4Address.length > 0
    onClicked: root.infoRequested()
  }
}

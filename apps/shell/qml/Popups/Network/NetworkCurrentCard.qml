import QtQuick
import QtQuick.Layouts
import Holonight.Core
import HolonightShell
import "../Status/PopupMetrics.js" as PopupMetrics
import "NetworkIcons.js" as NetworkIcons

import "../../Controls"

Item {
  id: root

  readonly property bool ethernet: NetworkService.type === 2
  readonly property string activeBandText: formatBand(NetworkService.activeFrequencyMhz)
  readonly property string activeLinkSpeedText: formatLinkSpeed(NetworkService.activeLinkSpeedMbps)

  Layout.fillWidth: true
  Layout.minimumWidth: 0
  implicitHeight: content.implicitHeight
  implicitWidth: 3 * Math.max(ipTile.implicitWidth, speedTile.implicitWidth, bandTile.implicitWidth) + 16

  // Keep the same three-column width budget across wired and wireless connections.
  TextMetrics {
    id: addressMetrics
    font.family: HolonightTheme.uiFont
    font.pointSize: HolonightTheme.microSize
    text: "000.000.000.000"
  }

  TextMetrics {
    id: statMetrics
    font.family: AppearanceService.uiFont
    font.pointSize: HolonightTheme.bodySize
    text: "000.000.000.000       "
  }

  function formatBand(frequencyMhz) {
    if (frequencyMhz >= 2400 && frequencyMhz <= 2500) return qsTr("2.4 GHz")
    if (frequencyMhz >= 4900 && frequencyMhz <= 5900) return qsTr("5 GHz")
    if (frequencyMhz >= 5925 && frequencyMhz <= 7125) return qsTr("6 GHz")
    if (frequencyMhz > 0) return qsTr("%1 MHz").arg(frequencyMhz)
    return qsTr("Unavailable")
  }

  function formatLinkSpeed(speedMbps) {
    return speedMbps > 0 ? qsTr("%1 Mbps").arg(speedMbps) : qsTr("Unavailable")
  }

  function connectionSubtitle() {
    if (!NetworkService.available) return qsTr("NetworkManager unavailable")
    if (NetworkService.type === 2) return NetworkService.vpnActive ? qsTr("Ethernet, VPN secured") : qsTr("Ethernet connected")
    if (NetworkService.type === 1) {
      const connectedText = NetworkService.activeFrequencyMhz > 0
                            ? qsTr("Connected · %1").arg(root.activeBandText)
                            : qsTr("Connected")
      return NetworkService.vpnActive ? qsTr("%1 · VPN secured").arg(connectedText) : connectedText
    }
    return NetworkService.connectionStatus.length > 0 ? NetworkService.connectionStatus : qsTr("Disconnected")
  }

  ColumnLayout {
    id: content
    anchors.fill: parent
    spacing: 10

    PopupSectionLabel {
      Layout.fillWidth: true
      rawText: qsTr("CURRENT CONNECTION")
      color: HoloniightPalette.accentBlue
      elide: Text.ElideRight
    }

    RowLayout {
      Layout.fillWidth: true
      Layout.preferredHeight: 68
      spacing: 14

      Rectangle {
        Layout.preferredWidth: 68
        Layout.preferredHeight: 68
        radius: 7
        color: Qt.rgba(HoloniightPalette.surface.r, HoloniightPalette.surface.g,
                       HoloniightPalette.surface.b, 0.26)
        border.width: 1
        border.color: NetworkService.online ? HoloniightPalette.borderActive : HoloniightPalette.borderPassive

        HnIcon {
          objectName: "currentNetworkIcon"
          anchors.centerIn: parent
          size: 40
          name: NetworkIcons.current(NetworkService)
          normalColor: !NetworkService.online ? HoloniightPalette.textSecondary
                       : NetworkService.vpnActive ? HoloniightPalette.accentViolet : HoloniightPalette.accentCyan
        }
      }

      ColumnLayout {
        Layout.fillWidth: true
        spacing: 5

        HnLabel {
          Layout.fillWidth: true
          rawText: NetworkService.activeConnectionName.length > 0
                ? NetworkService.activeConnectionName
                : (NetworkService.online ? qsTr("Connected") : qsTr("No active connection"))
          role: HnTypographyRole.Subheading
          color: NetworkService.online ? HoloniightPalette.textPrimary : HoloniightPalette.textSecondary
          font.weight: Font.Medium
          elide: Text.ElideRight
        }

        HnLabel {
          objectName: "connectionSubtitle"

          Layout.fillWidth: true
          rawText: root.connectionSubtitle()
          role: HnTypographyRole.Body
          color: NetworkService.vpnActive ? HoloniightPalette.accentViolet : HoloniightPalette.textMuted
          elide: Text.ElideRight
        }
      }

      Item {
        objectName: "signalGroup"
        visible: !root.ethernet
        Layout.preferredWidth: signalPercent.implicitWidth + 4 + 22
        Layout.preferredHeight: 28
        Layout.alignment: Qt.AlignRight | Qt.AlignVCenter

        SignalStrengthIcon {
          id: cardSignalBars
          anchors {
            right: signalPercent.left
            rightMargin: 4
            verticalCenter: parent.verticalCenter
          }
          width: 22
          height: 18
          signalStrength: NetworkService.online ? NetworkService.strength : 0
        }

        HnLabel {
          id: signalPercent
          objectName: "signalPercent"
          anchors {
            right: parent.right
            verticalCenter: parent.verticalCenter
          }
          rawText: qsTr("%1%").arg(NetworkService.strength)
          role: HnTypographyRole.Subheading
          color: NetworkService.online ? HoloniightPalette.accentCyan : HoloniightPalette.textSecondary
          font.weight: Font.Medium
        }
      }
    }

    Item {
      id: stats
      objectName: "connectionStats"
      readonly property int columns: root.ethernet ? 2 : 3
      Layout.fillWidth: true
      readonly property real spacing: 8
      readonly property bool stacked: width < root.implicitWidth - 1
      readonly property real originX: PopupMetrics.restingOrigin(stats).x
      readonly property real dpr: Screen.devicePixelRatio
      implicitHeight: stacked ? (root.ethernet ? speedTile.y + speedTile.height : bandTile.y + bandTile.height)
                              : Math.max(ipTile.height, speedTile.height, root.ethernet ? 0 : bandTile.height)

      // Divide the complete physical span before rounding individual boundaries.
      function edge(index: int): real {
        const left = Math.round(originX * dpr)
        const right = Math.round((originX + width) * dpr)
        const pixels = right - left - (columns - 1) * spacing * dpr
        return (left + Math.round(index * pixels / columns)) / dpr - originX + index * spacing
      }

      StatTile {
        id: ipTile
        column: 0
        icon: "ip"
        label: qsTr("IP ADDRESS")
        value: NetworkService.activeIp4Address.length > 0 ? NetworkService.activeIp4Address : qsTr("Resolving")
      }

      StatTile {
        id: speedTile
        column: 1
        y: stats.stacked ? ipTile.height + stats.spacing : 0
        icon: "speed"
        label: qsTr("LINK SPEED")
        value: root.activeLinkSpeedText
      }

      StatTile {
        id: bandTile
        column: 2
        y: stats.stacked ? speedTile.y + speedTile.height + stats.spacing : 0
        visible: !root.ethernet
        icon: "band"
        label: qsTr("BAND")
        value: root.activeBandText
      }
    }
  }

  component StatTile: Rectangle {
    id: tile

    property string icon: ""
    property string label: ""
    property string value: ""

    required property int column
    x: stats.stacked ? 0 : stats.edge(column)
    width: stats.stacked ? stats.width : stats.edge(column + 1) - stats.spacing - x
    height: implicitHeight
    implicitHeight: Math.max(54, tileText.implicitHeight + 16)
    implicitWidth: 56 + Math.max(statLabel.implicitWidth, NetworkService.online
                                 ? addressMetrics.advanceWidth : Math.min(statValue.implicitWidth, statMetrics.advanceWidth))
    radius: 6
    color: Qt.rgba(HoloniightPalette.surface.r, HoloniightPalette.surface.g,
                   HoloniightPalette.surface.b, 0.22)
    border.width: 1
    border.color: Qt.rgba(HoloniightPalette.borderPassive.r, HoloniightPalette.borderPassive.g,
                          HoloniightPalette.borderPassive.b, 0.5)

    Canvas {
      id: statIcon
      readonly property color strokeColor: HoloniightPalette.accentCyan
      onStrokeColorChanged: requestPaint()
      anchors {
        left: parent.left
        leftMargin: 12
        verticalCenter: parent.verticalCenter
      }
      width: 24
      height: 24

      onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.strokeStyle = statIcon.strokeColor
        ctx.lineWidth = 1.8
        ctx.lineCap = "round"
        ctx.lineJoin = "round"

        if (tile.icon === "ip") {
          ctx.beginPath()
          ctx.arc(12, 12, 9.5, 0, Math.PI * 2)
          ctx.moveTo(12, 2.5)
          ctx.bezierCurveTo(7.5, 6, 7.5, 18, 12, 21.5)
          ctx.moveTo(12, 2.5)
          ctx.bezierCurveTo(16.5, 6, 16.5, 18, 12, 21.5)
          ctx.moveTo(4, 7)
          ctx.bezierCurveTo(8.5, 9.5, 15.5, 9.5, 20, 7)
          ctx.moveTo(4, 17)
          ctx.bezierCurveTo(8.5, 14.5, 15.5, 14.5, 20, 17)
          ctx.stroke()
          return
        }

        if (tile.icon === "speed") {
          ctx.beginPath()
          ctx.arc(12, 16, 8, Math.PI, Math.PI * 2)
          ctx.moveTo(12, 16)
          ctx.lineTo(17, 11)
          ctx.stroke()
          return
        }

        ctx.beginPath()
        ctx.arc(12, 16, 3, 0, Math.PI * 2)
        ctx.moveTo(7, 11)
        ctx.arc(12, 16, 7, Math.PI * 1.25, Math.PI * 1.75)
        ctx.moveTo(4, 8)
        ctx.arc(12, 16, 11, Math.PI * 1.25, Math.PI * 1.75)
        ctx.stroke()
      }
    }

    Column {
      id: tileText
      anchors {
        left: statIcon.right
        right: parent.right
        verticalCenter: parent.verticalCenter
        leftMargin: 10
        rightMargin: 10
      }
      spacing: 2

      HnLabel {
        id: statLabel
        width: parent.width
        rawText: tile.label
        role: HnTypographyRole.Caption
        color: HoloniightPalette.accentBlue
          elide: Text.ElideRight
      }

      HnLabel {
        id: statValue
        width: parent.width
        rawText: tile.value
        role: HnTypographyRole.Caption
        color: HoloniightPalette.textSecondary
        elide: Text.ElideRight
      }
    }
  }
}

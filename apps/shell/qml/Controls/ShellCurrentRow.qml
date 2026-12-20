pragma ComponentBehavior: Bound

import QtQuick
import Holonight.Core
import Holonight.Controls

HnListDelegate {
  id: root

  required property bool current
  currentItemSelects: false
  checked: root.current
  solidSelection: false
  palette.windowText: root.enabled ? HoloniightPalette.textPrimary : HoloniightPalette.textDisabled
  palette.placeholderText: root.current ? HoloniightPalette.textSecondary : HoloniightPalette.textMuted

  background: Rectangle {
    id: panel

    readonly property bool hoverActive: root.HnInputInteraction.hoverAllowed && root.hovered
    readonly property bool focused: root.enabled && (root.visualFocus || root.keyboardCursor)
    radius: HnAppearance.roundedRadius(HnSurfaceRole.Control, width, height, HnAppearance.revision)
    color: !root.enabled ? "transparent"
         : root.current ? (hoverActive || root.down ? HoloniightPalette.surfaceSelectedHover
                                                    : HoloniightPalette.surfaceSelected)
         : root.down ? HoloniightPalette.surfaceElevated
         : hoverActive ? HoloniightPalette.surfaceHover : "transparent"
    border.width: focused ? HnMetrics.focusBorderWidth : 0
    border.color: HoloniightPalette.borderFocus
    Accessible.ignored: true

    Rectangle {
      anchors.fill: parent
      anchors.margins: panel.border.width
      radius: Math.max(0, panel.radius - anchors.margins)
      visible: root.enabled && root.current && root.down
      color: HoloniightPalette.surfaceSelected
      Accessible.ignored: true
    }

    Rectangle {
      objectName: "currentMarker"
      anchors.left: parent.left
      anchors.leftMargin: panel.border.width + HnMetrics.borderWidth
      anchors.verticalCenter: parent.verticalCenter
      height: Math.max(0, panel.height - 2 * Math.max(panel.radius, HnMetrics.focusBorderWidth))
      width: 2 * HnMetrics.borderWidth
      visible: root.enabled && root.current
      color: HoloniightPalette.selectionIndicator
      Accessible.ignored: true
    }
  }
}

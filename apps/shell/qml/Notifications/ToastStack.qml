pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import HolonightShell
import Holonight.Core
import Holonight.Components
import "../Utility" as Utility

// The surface uses contentHeight to follow the visible stack up to the monitor's height limit.
Item {
  id: root

  required property string monitorName
  property int maximumHeight: 16777215
  readonly property bool hasToasts: toasts.count > 0
  readonly property int contentHeight: Math.min(maximumHeight, Math.ceil(column.implicitHeight) + glowMargin * 2)
  visible: hasToasts

  Utility.AppearanceReloadBridge {}

  readonly property int toastWidth: 430
  readonly property int toastSpacing: 10
  readonly property int glowMargin: 16

  implicitWidth: toastWidth + glowMargin * 2
  implicitHeight: contentHeight

  Rectangle {
    anchors.fill: parent
    color: "transparent"
    border.color: "red"
    border.width: 1
    visible: AppearanceService.debugOverlays
    z: 99999
  }

  Flickable {
    id: viewport
    objectName: "toastViewport"
    anchors.fill: parent
    clip: contentHeight > height
    contentWidth: width
    contentHeight: column.implicitHeight + root.glowMargin * 2
    flickableDirection: Flickable.VerticalFlick
    boundsBehavior: Flickable.StopAtBounds
    interactive: contentHeight > height

    Controls.ScrollBar.vertical: Controls.ScrollBar {}

    Column {
      id: column
      x: viewport.width - width - root.glowMargin
      y: root.glowMargin
      width: root.toastWidth
      spacing: root.toastSpacing

      move: Transition {
        NumberAnimation { properties: "y"; duration: 160; easing.type: Easing.OutCubic }
      }

      Repeater {
        id: toasts
        objectName: "toastRepeater"
        model: NotificationService.toastGroupsForMonitor(root.monitorName)

        delegate: Item {
          id: group

          required property real groupId
          required property var preview
          required property var members
          required property int memberCount
          property bool expanded: false

          onMemberCountChanged: {
            if (memberCount <= 1)
              expanded = false;
          }

          width: column.width
          height: expanded ? entries.implicitHeight : previewCard.implicitHeight

          HoverHandler {
            onHoveredChanged: NotificationService.setGroupHovered(group.groupId, hovered)
          }
          Component.onDestruction: NotificationService.setGroupHovered(groupId, false)

          ToastItem {
            id: previewCard
            width: parent.width
            height: implicitHeight
            visible: !group.expanded
            model: group.preview
            groupCount: group.memberCount
            onExpandRequested: group.expanded = true
            onCloseRequested: NotificationService.dismissGroup(group.groupId)
          }

          HudFrame {
            anchors.fill: entries
            visible: entries.visible
            variant: HudFrame.Popup
            frameInset: 1
            frameStroke: previewCard.accentColor
            strokeWidth: 1
            strokeOpacity: 1
          }

          Column {
            id: entries
            visible: group.expanded
            width: group.width
            topPadding: 8

            Controls.ToolButton {
              objectName: "collapseToastGroup"
              x: entries.width - width - 16
              height: Math.max(HnMetrics.controlHeight(HnControlSize.Xs), implicitContentHeight)
              padding: HnMetrics.horizontalPadding(HnControlSize.Xs)
              verticalPadding: 0
              text: qsTr("%1 notifications ▴").arg(group.memberCount)
              Accessible.name: qsTr("Collapse notification group")
              onClicked: group.expanded = false
            }

            Repeater {
              objectName: "toastMembers"
              model: group.expanded ? group.members : null

              delegate: ToastItem {
                width: entries.width
                height: implicitHeight
                framed: false
                animateEntry: false
              }
            }
          }
        }
      }
    }
  }
}

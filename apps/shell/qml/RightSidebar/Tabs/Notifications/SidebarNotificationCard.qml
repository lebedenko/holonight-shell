pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls

HnSurfaceFrame {
    id: root
    objectName: "sidebarNotificationCard"
    required property var notification
    readonly property int padding: HnMetrics.horizontalPadding(HnControlSize.Large)
    readonly property var styleHints: Qt.styleHints
    property bool expanded: false
    surfaceRole: HnSurfaceRole.Card
    borderWidth: 0
    implicitHeight: content.implicitHeight + 2 * padding

    ColumnLayout {
        id: content
        x: root.padding
        y: root.padding
        width: Math.max(0, root.width - 2 * root.padding)
        spacing: 0

        SidebarNotificationRow {
            Layout.fillWidth: true
            notification: root.notification
        }

        Controls.ToolButton {
            objectName: "notificationDisclosure"
            visible: root.notification.totalCount > 1
            Layout.leftMargin: Math.max(0, Math.min(content.width - implicitWidth,
                                                   HnMetrics.appTitleIconSize + HnMetrics.appTitleIconSpacing - leftPadding))
            Layout.minimumWidth: 0
            verticalPadding: HnMetrics.internalSpacing(HnControlSize.Compact)
            Layout.topMargin: HnMetrics.internalSpacing(HnControlSize.Compact)
            display: Controls.AbstractButton.TextBesideIcon
            focusPolicy: Qt.StrongFocus
            icon.name: root.expanded ? "chevron-up" : "chevron-down"
            text: root.expanded ? qsTr("Show less") : qsTr("Show %n more", "", root.notification.totalCount - 1)
            onClicked: root.expanded = !root.expanded
        }

        Item {
            id: details
            Layout.fillWidth: true
            implicitHeight: root.expanded ? members.implicitHeight : 0
            clip: true
            Behavior on implicitHeight {
                // Motion preference is available starting with Qt 6.12.
                enabled: root.styleHints.accessibility.motionPreference === undefined
                         || root.styleHints.accessibility.motionPreference !== Qt.MotionPreference.ReducedMotion
                NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
            }
            ColumnLayout {
                id: members
                width: parent.width
                spacing: 0
                Repeater {
                    model: root.expanded || details.height > 0 ? root.notification.members.slice(1) : []
                    ColumnLayout {
                        id: member
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: root.padding
                        Rectangle {
                            Layout.topMargin: root.padding
                            Layout.fillWidth: true
                            implicitHeight: HnMetrics.separatorWidth
                            color: HoloniightPalette.borderPassive
                        }
                        SidebarNotificationRow {
                            Layout.fillWidth: true
                            notification: Object.assign({}, root.notification, member.modelData)
                        }
                    }
                }
            }
        }
    }
}

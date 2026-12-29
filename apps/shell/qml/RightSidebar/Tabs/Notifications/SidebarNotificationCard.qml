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
    property bool animate: true
    property bool expanded: false
    property bool dismissible: false
    property date referenceDate
    readonly property bool grouped: notification.totalCount > 1
    readonly property bool clearTogether: grouped && !expanded
    signal dismiss(var ids, int row, bool keyboard)

    function clearGroup(keyboard) {
        dismiss(notification.members.map(entry => entry.historyId), 0, keyboard)
    }

    function focusRow(index) {
        if (expanded && index > 0 && extraRows.count > 0)
            (extraRows.itemAt(Math.min(index, extraRows.count) - 1) as Member).row.focusDismiss()
        else
            preview.focusDismiss()
    }

    HoverHandler {
        id: cardHover
        enabled: root.dismissible && !root.expanded
    }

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
            id: preview
            Layout.fillWidth: true
            notification: root.notification
            referenceDate: root.referenceDate
            cardHovered: cardHover.hovered
            dismissLabel: !root.dismissible ? "" : root.clearTogether
                          ? qsTr("Clear %n notifications", "", root.notification.totalCount)
                          : qsTr("Clear notification")
            onDismiss: keyboard => {
                if (root.clearTogether)
                    root.clearGroup(keyboard)
                else
                    root.dismiss([root.notification.members[0].historyId], 0, keyboard)
            }
        }

        RowLayout {
            visible: root.grouped
            Layout.fillWidth: true
            Layout.topMargin: HnMetrics.internalSpacing(HnControlSize.Compact)
            spacing: HnMetrics.internalSpacing(HnControlSize.Compact)
            Layout.leftMargin: Math.max(0, Math.min(content.width - implicitWidth,
                                                   HnMetrics.appTitleIconSize + HnMetrics.appTitleIconSpacing - disclosure.leftPadding))
            Controls.ToolButton {
                id: disclosure
                objectName: "notificationDisclosure"
                Layout.minimumWidth: 0
                verticalPadding: HnMetrics.internalSpacing(HnControlSize.Compact)
                display: Controls.AbstractButton.TextBesideIcon
                focusPolicy: Qt.StrongFocus
                icon.name: root.expanded ? "chevron-up" : "chevron-down"
                text: root.expanded ? qsTr("Show less") : qsTr("Show %n more", "", root.notification.totalCount - 1)
                onClicked: root.expanded = !root.expanded
            }
            Item { Layout.fillWidth: true }
            Controls.ToolButton {
                objectName: "notificationClearGroup"
                visible: root.dismissible && root.expanded
                Layout.minimumWidth: 0
                verticalPadding: disclosure.verticalPadding
                focusPolicy: Qt.StrongFocus
                text: qsTr("Clear group")
                Controls.ToolTip.visible: hovered || visualFocus
                Controls.ToolTip.text: root.grouped ? qsTr("Clear %n notifications", "", root.notification.totalCount) : ""
                onClicked: root.clearGroup(visualFocus)
            }
        }

        Item {
            id: details
            Layout.fillWidth: true
            implicitHeight: root.expanded ? members.implicitHeight : 0
            enabled: root.expanded
            clip: true
            Behavior on implicitHeight {
                enabled: root.animate
                NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
            }
            ColumnLayout {
                id: members
                width: parent.width
                spacing: 0
                Repeater {
                    id: extraRows
                    model: root.grouped && (root.expanded || details.height > 0) ? root.notification.members.slice(1) : []
                    delegate: Member {}
                }
            }
        }
    }

    component Member: ColumnLayout {
        id: member
        required property var modelData
        required property int index
        property alias row: entryRow
        Layout.fillWidth: true
        spacing: root.padding
        Rectangle {
            Layout.topMargin: root.padding
            Layout.fillWidth: true
            implicitHeight: HnMetrics.separatorWidth
            color: HoloniightPalette.borderPassive
        }
        SidebarNotificationRow {
            id: entryRow
            Layout.fillWidth: true
            referenceDate: root.referenceDate
            dismissLabel: root.dismissible ? qsTr("Clear notification") : ""
            onDismiss: keyboard => root.dismiss([member.modelData.historyId], member.index + 1, keyboard)
            notification: Object.assign({}, root.notification, member.modelData)
        }
    }
}

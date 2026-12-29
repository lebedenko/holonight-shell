pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import HolonightShell
import "../Notifications"

ColumnLayout {
    id: root
    objectName: "sidebarRecentNotifications"
    property var groups: []
    signal switchTab(string tabId)
    spacing: 8

    function refresh() { groups = NotificationService.recentHistoryGrouped(3) }
    Component.onCompleted: refresh()
    Connections {
        target: NotificationService
        function onHistoryChanged() { Qt.callLater(root.refresh) }
    }

    RowLayout {
        Layout.fillWidth: true
        HnLabel {
            Layout.fillWidth: true
            rawText: qsTr("Recent notifications")
            role: HnTypographyRole.Subheading
            wrapMode: Text.WordWrap
        }
        Controls.Button {
            text: qsTr("View all")
            onClicked: root.switchTab("notifications")
        }
    }

    HnLabel {
        visible: root.groups.length === 0
        rawText: qsTr("No recent notifications")
        color: HoloniightPalette.textSecondary
    }

    Repeater {
        model: root.groups
        SidebarNotificationRow {
            required property var modelData
            Layout.fillWidth: true
            notification: modelData
        }
    }
}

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
    property var entries: []
    signal switchTab(string tabId)
    spacing: HnMetrics.internalSpacing(HnControlSize.Hero)

    function refresh() { entries = NotificationService.recentHistory(3) }
    Component.onCompleted: refresh()
    Connections {
        target: NotificationService
        function onHistoryChanged() { Qt.callLater(root.refresh) }
    }

    GridLayout {
        columns: root.width >= heading.implicitWidth + viewAll.implicitWidth + columnSpacing ? 2 : 1
        Layout.fillWidth: true
        HnLabel {
            id: heading
            Layout.fillWidth: true
            rawText: qsTr("Recent notifications")
            role: HnTypographyRole.Subheading
            wrapMode: Text.Wrap
        }
        Controls.Button {
            id: viewAll
            Layout.alignment: Qt.AlignRight
            text: qsTr("View all")
            onClicked: root.switchTab("notifications")
        }
    }

    HnLabel {
        visible: root.entries.length === 0
        rawText: qsTr("No recent notifications")
        color: HoloniightPalette.textSecondary
    }

    Repeater {
        model: root.entries
        SidebarNotificationCard {
            required property var modelData
            Layout.fillWidth: true
            notification: modelData
        }
    }
}

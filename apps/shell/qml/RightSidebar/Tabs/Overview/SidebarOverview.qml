import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root
    signal switchTab(string tabId)
    spacing: 18

    SidebarOverviewUpcoming {
        Layout.fillWidth: true
        onSwitchTab: tabId => root.switchTab(tabId)
    }

    SidebarOverviewNotifications {
        Layout.fillWidth: true
        onSwitchTab: tabId => root.switchTab(tabId)
    }
}

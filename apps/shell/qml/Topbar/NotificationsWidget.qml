import QtQuick
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root
    readonly property int unreadCount: NotificationService.unreadCount
    trackedCount: root.unreadCount
    onCountTransition: (before, after) => {
        if (after > before)
            pulseAttention()
    }
    iconName: root.unreadCount > 0 ? "notifications-unread" : "notifications-normal"
    tooltipTitle: root.unreadCount > 0 ? root.unreadCount + " unread" : qsTr("Notifications")
    tooltipDescription: root.unreadCount === 0 ? qsTr("No unread notifications")
        : NotificationService.unreadAppNames.trim() || qsTr("Unread notifications")
    onActivated: SidebarManager.toggle(root.barMonitorName, "notifications")

    HnIcon {
        id: icon
        anchors.centerIn: parent
        name: root.iconName
        size: 24
        normalColor: HoloniightPalette.textPrimary
    }
}

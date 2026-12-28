import QtQuick
import QtQuick.Shapes
import QtQuick.Controls as Controls
import Holonight.Controls
import Holonight.Core
import HolonightShell
import "../Utility" as Utility

Item {
    id: root

    required property string barMonitorName
    required property bool active
    property int currentTab: 0

    readonly property int inset: 10
    readonly property int panelWidth: Math.max(0, Math.min(500, width - 2 * inset))
    readonly property var page: ShellRuntime.sidebarTabs[currentTab] ?? ShellRuntime.sidebarTabs[0]
    readonly property bool resourceDemand: active && page.id === "resources"
    property real slide: 1

    onResourceDemandChanged: ResourceMonitorService.setConsumerActive(root, resourceDemand)

    function selectTab(tabId) {
        root.currentTab = Math.max(0, ShellRuntime.sidebarTabIndex(tabId))
    }

    Utility.AppearanceReloadBridge {}

    focus: true
    clip: true
    Keys.onEscapePressed: SidebarManager.close(root.barMonitorName)

    MouseArea {
        anchors.fill: parent
        enabled: root.active
        acceptedButtons: Qt.AllButtons
        onClicked: SidebarManager.close(root.barMonitorName)
    }

    onCurrentTabChanged: SidebarManager.onCurrentTabChanged(barMonitorName, currentTab)
    onActiveChanged: {
        if (active) {
            closeAnimation.stop()
            openAnimation.restart()
        } else {
            openAnimation.stop()
            closeAnimation.restart()
        }
    }
    Component.onCompleted: {
        ResourceMonitorService.setConsumerActive(root, resourceDemand)
        if (active)
            openAnimation.start()
    }

    NumberAnimation {
        id: openAnimation
        target: root
        property: "slide"
        to: 0
        duration: 200
        easing.type: Easing.OutCubic
    }

    NumberAnimation {
        id: closeAnimation
        target: root
        property: "slide"
        to: 1
        duration: 160
        easing.type: Easing.InCubic
        onFinished: SidebarManager.onClosingAnimationFinished(root.barMonitorName)
    }

    Item {
        id: drawer
        objectName: "sidebarClipContainer"
        x: root.width - width - root.inset + root.slide * (width + root.inset)
        y: root.inset
        width: root.panelWidth
        height: Math.max(0, root.height - 2 * root.inset)
        clip: true
        enabled: root.active

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }

        Shape {
            id: frame
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            readonly property real cut: Math.min(14, width / 3, height / 3)
            readonly property real corner: Math.min(4, cut)

            ShapePath {
                fillColor: HoloniightPalette.surfaceRaised
                strokeColor: Qt.tint(HoloniightPalette.borderPassive,
                                     Qt.alpha(HoloniightPalette.accentViolet, 0.30))
                strokeWidth: 1
                startX: frame.cut
                startY: 0.5
                PathLine { x: frame.width - frame.corner; y: 0.5 }
                PathLine { x: frame.width - 0.5; y: frame.corner }
                PathLine { x: frame.width - 0.5; y: frame.height - frame.corner }
                PathLine { x: frame.width - frame.corner; y: frame.height - 0.5 }
                PathLine { x: frame.cut; y: frame.height - 0.5 }
                PathLine { x: 0.5; y: frame.height - frame.cut }
                PathLine { x: 0.5; y: frame.cut }
                PathLine { x: frame.cut; y: 0.5 }
            }

            ShapePath {
                fillColor: HoloniightPalette.surface
                strokeWidth: -1
                startX: frame.cut + 0.5
                startY: 1
                PathLine { x: rail.width; y: 1 }
                PathLine { x: rail.width; y: footer.y }
                PathLine { x: 1; y: footer.y }
                PathLine { x: 1; y: frame.cut + 0.5 }
                PathLine { x: frame.cut + 0.5; y: 1 }
            }
        }

        SidebarTabBar {
            id: rail
            objectName: "sidebarRail"
            anchors.top: parent.top
            anchors.bottom: footer.top
            anchors.left: parent.left
            width: Math.min(56, drawer.width)
            menuWidth: Math.max(0, Math.min(310, drawer.width - width - 12))
            currentTab: root.currentTab
            onTabSelected: tabId => root.selectTab(tabId)
        }

        HnLabel {
            id: pageTitle
            objectName: "sidebarPageTitle"
            anchors.left: rail.right
            anchors.leftMargin: 20
            anchors.right: parent.right
            anchors.rightMargin: 20 + (notificationSettings.visible ? notificationSettings.width + 8 : 0)
            anchors.top: parent.top
            height: 64
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            rawText: root.page.label
            role: HnTypographyRole.Heading
        }

        HnIconButton {
            id: notificationSettings
            objectName: "sidebarNotificationSettings"
            visible: root.page.id === "notifications"
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: pageTitle.verticalCenter
            icon.name: "preferences-system-symbolic"
            Accessible.name: qsTr("Notification settings")
            Controls.ToolTip.text: Accessible.name
            Controls.ToolTip.visible: hovered || visualFocus
            onClicked: {
                SidebarManager.close(root.barMonitorName)
                SettingsNavigationService.openPage("notifications")
            }
        }

        SidebarContent {
            anchors.top: pageTitle.bottom
            anchors.bottom: footer.top
            anchors.bottomMargin: 8
            anchors.left: pageTitle.left
            anchors.right: parent.right
            anchors.rightMargin: 20
            page: root.page
            active: root.active || closeAnimation.running
            resetResources: !root.active
            onSwitchTab: tabId => root.selectTab(tabId)
        }

        SidebarFooter {
            id: footer
            objectName: "sidebarFooter"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Math.min(60, drawer.height)
            monitorName: root.barMonitorName
        }
    }
}

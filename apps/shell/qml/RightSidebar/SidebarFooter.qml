pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtQuick.Effects
import Holonight.Core
import HolonightShell

Item {
    id: root
    required property string monitorName
    readonly property bool canCapture: SidebarManager.screenshotAvailable()

    onEnabledChanged: {
        if (!enabled)
            sessionMenu.close()
    }

    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 1
        height: 1
        color: HoloniightPalette.borderPassive
    }

    component FooterButton: Controls.ToolButton {
        id: button
        required property string label
        required property string iconName
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        implicitWidth: 44
        implicitHeight: 40
        contentItem: Item {
            HnIcon {
                anchors.centerIn: parent
                source: button.iconName
                size: 22
                normalColor: button.visualFocus ? HoloniightPalette.selectionIndicator : HoloniightPalette.textSecondary
            }
        }
        Accessible.name: label
        Controls.ToolTip.visible: hover.hovered || visualFocus
        Controls.ToolTip.text: label
        HoverHandler { id: hover }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 12
        spacing: 4

        Rectangle {
            id: avatarContainer

            Layout.preferredWidth: 36
            Layout.preferredHeight: 36
            Controls.ToolTip.visible: profileHover.hovered
            Controls.ToolTip.text: SystemInfoService.realName || SystemInfoService.userName || qsTr("Unknown user")
            HoverHandler { id: profileHover }
            radius: 18
            color: "transparent"


            // Fallback gradient background when image is not loaded
            Rectangle {
                anchors.fill: parent
                radius: 18
                clip: true
                visible: avatarImage.status !== Image.Ready
                gradient: Gradient {
                    GradientStop { position: 0.0; color: HoloniightPalette.accentViolet }
                    GradientStop { position: 1.0; color: HoloniightPalette.accentCyan }
                }

                // Procedural user silhouette fallback
                Item {
                    anchors.fill: parent

                    Rectangle {
                        width: 14
                        height: 14
                        radius: 7
                        color: HoloniightPalette.surface
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.topMargin: 6
                    }

                    Rectangle {
                        width: 26
                        height: 18
                        radius: 9
                        color: HoloniightPalette.surface
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: -4
                    }
                }
            }

            // Hidden source image for MultiEffect
            Image {
                id: avatarImage
                anchors.fill: parent
                sourceSize: Qt.size(72, 72)
                cache: false
                Component.onCompleted: source = SystemInfoService.avatarSource

                Connections {
                    target: SystemInfoService
                    function onProfileChanged() {
                        avatarImage.source = "";
                        avatarImage.source = SystemInfoService.avatarSource;
                    }
                }
                fillMode: Image.PreserveAspectCrop
                smooth: true
                visible: false
                layer.enabled: true
                layer.textureSize: Qt.size(width * (Screen.devicePixelRatio || 2), height * (Screen.devicePixelRatio || 2))
            }

            // Mask source for MultiEffect
            Rectangle {
                id: avatarMask
                anchors.fill: parent
                radius: width / 2
                color: "black"
                visible: false
                antialiasing: true
                layer.enabled: true
                layer.textureSize: Qt.size(width * (Screen.devicePixelRatio || 2), height * (Screen.devicePixelRatio || 2))
                layer.samples: 4
            }

            // Apply MultiEffect to clip the image to the circular mask
            MultiEffect {
                anchors.fill: parent
                source: avatarImage
                maskEnabled: true
                maskSource: avatarMask
                visible: avatarImage.status === Image.Ready
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: screenshot.implicitWidth
            implicitHeight: screenshot.implicitHeight
            HoverHandler { id: screenshotHover }
            Controls.ToolTip.visible: !root.canCapture && screenshotHover.hovered
            Controls.ToolTip.text: qsTr("Screenshot requires holonight-screenshot")

            FooterButton {
                id: screenshot
                anchors.fill: parent
                label: qsTr("Screenshot")
                iconName: "camera-photo-symbolic"
                enabled: root.canCapture
                onClicked: SidebarManager.captureArea(root.monitorName)
            }
        }
        FooterButton {
            label: qsTr("Settings")
            iconName: "preferences-system-symbolic"
            onClicked: {
                SidebarManager.close(root.monitorName)
                SettingsNavigationService.activate()
            }
        }
        Item { Layout.fillWidth: true }
        FooterButton {
            label: qsTr("Lock")
            iconName: "system-lock-screen-symbolic"
            onClicked: {
                SidebarManager.close(root.monitorName)
                SessionService.lockScreen()
            }
        }
        FooterButton {
            id: power
            label: qsTr("Power")
            iconName: "system-shutdown-symbolic"
            onClicked: sessionMenu.open()

            Controls.Menu {
                id: sessionMenu
                y: -height
                onClosed: {
                    if (power.enabled)
                        power.forceActiveFocus(Qt.PopupFocusReason)
                }
                Controls.MenuItem {
                    text: qsTr("Suspend")
                    onTriggered: { SidebarManager.close(root.monitorName); SessionService.sleep() }
                }
                Controls.MenuItem {
                    text: qsTr("Log out")
                    onTriggered: { SidebarManager.close(root.monitorName); SessionService.logout() }
                }
                Controls.MenuItem {
                    text: qsTr("Restart")
                    onTriggered: { SidebarManager.close(root.monitorName); SessionService.reboot() }
                }
                Controls.MenuItem {
                    text: qsTr("Shut down")
                    onTriggered: { SidebarManager.close(root.monitorName); SessionService.shutdown() }
                }
            }
        }
    }
}

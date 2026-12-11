pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtQuick.Controls as Controls
import QtQuick.Effects
import Holonight.Core
import Holonight.Controls

import HolonightShell

Item {
    id: root

    property int currentTab: 0
    property bool active: false

    signal tabSelected(string tabId)

    width: 224

    readonly property int panelPadding: 8
    readonly property int titlePadding: 16
    readonly property int tabProfileGap: 12

    readonly property var tabs: ShellRuntime.sidebarTabs

    // Brand Header at the top
    Item {
        id: brandHeader

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.leftMargin: root.titlePadding
        anchors.right: parent.right
        anchors.rightMargin: root.titlePadding
        height: 64

        HnAppTitle {
            objectName: "shellAppTitle"
            anchors.centerIn: parent
            applicationName: qsTr("Shell")
            iconSource: "qrc:/HolonightShell/holonight-shell.svg"
            iconTinted: false
        }
    }

    // Tab buttons column
    Flickable {
        id: tabList

        anchors.top: brandHeader.bottom
        anchors.topMargin: 12
        anchors.bottom: bottomDivider.top
        anchors.bottomMargin: root.tabProfileGap
        anchors.left: parent.left
        anchors.leftMargin: root.panelPadding
        anchors.right: parent.right
        anchors.rightMargin: root.panelPadding
        clip: true
        contentWidth: width
        contentHeight: tabColumn.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height

        Column {
            id: tabColumn
            width: tabList.width
            spacing: 4

            Repeater {
                model: root.tabs

                SidebarTabButton {
                    required property var modelData
                    required property int index

                    tabIndex: index
                    iconName: modelData.iconName
                    iconSource: modelData.iconSource
                    label: modelData.label
                    isActive: root.currentTab === index
                    badgeCount: modelData.id === "notifications" ? NotificationService.unreadCount : 0
                    width: tabColumn.width

                    onClicked: root.tabSelected(modelData.id)
                }
            }
        }
    }

    // Horizontal divider above the user profile
    Rectangle {
        id: bottomDivider

        anchors.bottom: userProfile.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: HoloniightPalette.surface
        opacity: 0.4
    }

    // User profile section at the bottom
    Item {
        id: userProfile

        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: Math.max(64, profileName.implicitHeight + onlineLabel.implicitHeight + 18)

        Rectangle {
            id: profileBg

            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            anchors.topMargin: 4
            anchors.bottomMargin: 4
            radius: 8
            color: profileMouseArea.containsMouse
                ? Qt.rgba(HoloniightPalette.surface.r, HoloniightPalette.surface.g, HoloniightPalette.surface.b, 0.25)
                : "transparent"

            Behavior on color {
                ColorAnimation { duration: 150 }
            }
        }

        Row {
            anchors.left: parent.left
            anchors.leftMargin: 20
            anchors.right: parent.right
            anchors.rightMargin: 20
            anchors.verticalCenter: parent.verticalCenter
            spacing: 12

            Rectangle {
                id: avatarContainer

                width: 36
                height: 36
                radius: 18
                color: "transparent"
                anchors.verticalCenter: parent.verticalCenter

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

            Column {
                width: parent.width - avatarContainer.width - chevronCanvas.width - 24
                anchors.verticalCenter: parent.verticalCenter
                spacing: 2

                HnLabel {
                    id: profileName
                    rawText: SystemInfoService.realName
                        ? SystemInfoService.realName
                        : (SystemInfoService.userName ? SystemInfoService.userName : qsTr("Unknown user"))
                    role: HnTypographyRole.Body
                    color: HoloniightPalette.textPrimary
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    width: parent.width
                }

                Row {
                    spacing: 6

                    Rectangle {
                        width: 6
                        height: 6
                        radius: 3
                        color: HoloniightPalette.success
                        anchors.verticalCenter: parent.verticalCenter
                    }

                    HnLabel {
                        id: onlineLabel
                        rawText: qsTr("Online")
                        role: HnTypographyRole.Caption
                        color: HoloniightPalette.textSecondary
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
            }

            Canvas {
                id: chevronCanvas

                width: 12
                height: 12
                anchors.verticalCenter: parent.verticalCenter

                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    ctx.lineCap = "round"
                    ctx.lineJoin = "round"
                    ctx.strokeStyle = HoloniightPalette.textSecondary
                    ctx.lineWidth = 1.5
                    ctx.beginPath()
                    ctx.moveTo(2, 4)
                    ctx.lineTo(6, 8)
                    ctx.lineTo(10, 4)
                    ctx.stroke()
                }
            }
        }

        MouseArea {
            id: profileMouseArea

            anchors.fill: parent
            hoverEnabled: true
            onClicked: {
                sessionMenu.open()
            }
        }

        // Session controls dropdown menu
        Controls.Menu {
            id: sessionMenu

            y: -sessionMenu.height - 4
            x: 8
            width: 184

            background: Rectangle {
                color: HoloniightPalette.surface
                border.color: HoloniightPalette.accentViolet
                border.width: 1
                radius: 8
            }

            Controls.MenuItem {
                id: lockItem

                text: qsTr("Lock")
                contentItem: HnLabel {
                    rawText: lockItem.text
                    role: HnTypographyRole.Body
                    color: HoloniightPalette.textPrimary
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    color: lockItem.hovered ? Qt.rgba(HoloniightPalette.textPrimary.r, HoloniightPalette.textPrimary.g, HoloniightPalette.textPrimary.b, 0.08) : "transparent"
                    radius: 4
                }
                onTriggered: SessionService.lockScreen()
            }

            Controls.MenuItem {
                id: logoutItem

                text: qsTr("Log out")
                contentItem: HnLabel {
                    rawText: logoutItem.text
                    role: HnTypographyRole.Body
                    color: HoloniightPalette.textPrimary
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    color: logoutItem.hovered ? Qt.rgba(HoloniightPalette.textPrimary.r, HoloniightPalette.textPrimary.g, HoloniightPalette.textPrimary.b, 0.08) : "transparent"
                    radius: 4
                }
                onTriggered: SessionService.logout()
            }

            Controls.MenuItem {
                id: rebootItem

                text: qsTr("Reboot")
                contentItem: HnLabel {
                    rawText: rebootItem.text
                    role: HnTypographyRole.Body
                    color: HoloniightPalette.textPrimary
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    color: rebootItem.hovered ? Qt.rgba(HoloniightPalette.textPrimary.r, HoloniightPalette.textPrimary.g, HoloniightPalette.textPrimary.b, 0.08) : "transparent"
                    radius: 4
                }
                onTriggered: SessionService.reboot()
            }

            Controls.MenuItem {
                id: shutdownItem

                text: qsTr("Shut down")
                contentItem: HnLabel {
                    rawText: shutdownItem.text
                    role: HnTypographyRole.Body
                    color: HoloniightPalette.textPrimary
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    color: shutdownItem.hovered ? Qt.rgba(HoloniightPalette.textPrimary.r, HoloniightPalette.textPrimary.g, HoloniightPalette.textPrimary.b, 0.08) : "transparent"
                    radius: 4
                }
                onTriggered: SessionService.shutdown()
            }
        }
    }

    // Divider on the right of the entire tab bar
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 1
        color: HoloniightPalette.borderPassive
        opacity: 0.5
    }
}

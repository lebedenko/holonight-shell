import QtQuick
import QtQuick.Controls as Controls
import Holonight.Core
import HolonightShell

import "../Controls"

BarSection {
    id: root
    sectionGeometry: ({ left: 12, right: -12 })
    visible: shown && CompositorService.connected && CompositorService.hasActiveWindowData
    readonly property real minimumContentWidth: sectionHeading.implicitWidth + contentLeftMargin + contentRightMargin
    implicitWidth: Math.min(320, Math.max(sectionHeading.implicitWidth, activeTitleLabel.implicitWidth + appIcon.width + 10)
        + contentLeftMargin + contentRightMargin)

    required property string barMonitorName
    readonly property int slantCut: 12
    readonly property int contentLeftMargin: 24 + root.slantCut
    readonly property int contentRightMargin: 24 + root.slantCut
    readonly property int inheritedSectionPadding: 8
    property string localTitle: ""
    property string localCategory: ""
    property string localAppClass: ""
    readonly property string displayTitle: root.localTitle.length > 0 ? root.localTitle : (root.localAppClass.length > 0 ? root.localAppClass : "Desktop")

    property string localIcon: ""
    function agentTitle(title, provider) {
        return provider === "codex" ? title.replace(/^[⠋⠙⠹⠸⠼⠴⠦⠧⠇⠏] (?=\S)/, "") : title
    }
    function refresh() {
        const agent = CompositorService.activeAgent(root.barMonitorName)
        root.localTitle = agentTitle(CompositorService.activeWindowTitle(root.barMonitorName), agent.provider)
        root.localCategory = CompositorService.activeWindowCategory(root.barMonitorName)
        root.localAppClass = CompositorService.activeWindowAppId(root.barMonitorName)
        root.localIcon = agent.icon || LauncherService.iconForAppId(root.localAppClass)
    }
    Connections {
        target: CompositorService
        function onRevisionChanged() { root.refresh() }
    }
    Connections {
        target: LauncherService
        function onEntriesUpdated() { root.refresh() }
    }
    onBarMonitorNameChanged: refresh()
    Component.onCompleted: refresh()

    BarFrame {
        geometry: root.sectionGeometry

        anchors {
            fill: parent
            leftMargin: -root.inheritedSectionPadding
            rightMargin: -root.inheritedSectionPadding
        }
    }

    Column {
        anchors {
            left: parent.left
            leftMargin: root.contentLeftMargin - root.inheritedSectionPadding
            right: parent.right
            rightMargin: root.contentRightMargin - root.inheritedSectionPadding
            verticalCenter: parent.verticalCenter
        }
        spacing: 8

        Controls.Label {
            id: sectionHeading
            text: "// ACTIVE WINDOW"
            color: HoloniightPalette.borderActive
            font.family: AppearanceService.titleFont
            font.pointSize: AppearanceService.titleFontSize * 0.75
        }

        Row {
            spacing: 10
            width: parent.width

            AppWindowIcon {
                id: appIcon
                objectName: "activeWindowIcon"

                category: root.localCategory
                appId: root.localAppClass
                iconName: root.localIcon
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: 1
            }

            Controls.Label {
                id: activeTitleLabel

                text: root.displayTitle
                elide: Text.ElideRight
                width: Math.max(0, parent.width - appIcon.width - parent.spacing)
                color: HoloniightPalette.textPrimary

                Rectangle {
                    id: titleFade

                    readonly property color fadeColor: HoloniightPalette.surface

                    visible: activeTitleLabel.truncated
                    anchors {
                        top: parent.top
                        right: parent.right
                        bottom: parent.bottom
                    }
                    width: Math.min(40, parent.width)

                    gradient: Gradient {
                        orientation: Gradient.Horizontal

                        GradientStop {
                            position: 0.0
                            color: Qt.rgba(titleFade.fadeColor.r, titleFade.fadeColor.g, titleFade.fadeColor.b, 0.0)
                        }

                        GradientStop {
                            position: 1.0
                            color: titleFade.fadeColor
                        }
                    }
                }
            }
        }
    }

    BarTooltipArea {
        barMonitorName: root.barMonitorName
        title: root.displayTitle
        description: root.localAppClass.length > 0
            ? "Focused app: " + root.localAppClass + "."
            : "No active window information."
        iconName: "window"
        anchorToPointerX: true
        dismissOnPointerMovement: true
    }
}

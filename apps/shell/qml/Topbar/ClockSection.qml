import QtQuick
import QtQuick.Controls as Controls
import Holonight.Core
import Holonight.Controls
import HolonightShell

import "../Controls"

BarSection {
    id: root
    sectionGeometry: ({ left: 0, right: null })

    required property string barMonitorName
    readonly property int cornerCut: 12
    readonly property int contentLeftMargin: 24
    readonly property int contentRightMargin: 24
    readonly property int inheritedSectionPadding: 8
    property date currentDateTime: new Date()

    implicitWidth: Math.max(timeLabel.implicitWidth, dateLabel.implicitWidth) + root.contentLeftMargin + root.contentRightMargin

    BarFrame {
        geometry: root.sectionGeometry

        anchors {
            fill: parent
            leftMargin: -root.inheritedSectionPadding
            rightMargin: -root.inheritedSectionPadding
        }
        innerGlowColor: HoloniightPalette.accentCyan
        innerGlowOpacity: hoverHandler.hovered ? 0.22 : 0.0

        Behavior on innerGlowOpacity {
            NumberAnimation {
                duration: 120
                easing.type: Easing.OutCubic
            }
        }
    }

    Column {
        anchors {
            left: parent.left
            leftMargin: root.contentLeftMargin - root.inheritedSectionPadding
            verticalCenter: parent.verticalCenter
        }
        width: Math.max(timeLabel.implicitWidth, dateLabel.implicitWidth)

        Controls.Label {
            id: timeLabel
            width: parent.width
            horizontalAlignment: Text.AlignRight
            color: HoloniightPalette.accentCyan
            text: Qt.formatDateTime(root.currentDateTime, "HH:mm")
            font.family: AppearanceService.displayFont
            font.pointSize: AppearanceService.displayFontSize * 0.75
            font.weight: Font.Light
        }

        HnLabel {
            id: dateLabel
            width: parent.width
            horizontalAlignment: Text.AlignRight
            color: HoloniightPalette.accentViolet
            opacity: 0.6
            rawText: Qt.formatDateTime(root.currentDateTime, "ddd d MMM").toUpperCase()
            role: HnTypographyRole.Caption
        }
    }

    Timer {
        interval: 1000
        repeat: true
        running: true
        onTriggered: root.currentDateTime = new Date()
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: false
        onClicked: SidebarManager.toggle(root.barMonitorName, "clock")
    }

    HoverHandler {
        id: hoverHandler
    }

    BarTooltipArea {
        barMonitorName: root.barMonitorName
        title: Qt.formatDateTime(root.currentDateTime, "dddd, d MMMM")
        description: "Local time " + Qt.formatDateTime(root.currentDateTime, "HH:mm:ss") + ".\nClick to open sidebar."
        iconName: "clock"
    }
}

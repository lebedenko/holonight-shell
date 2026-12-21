import QtQuick
import QtQuick.Layouts
import HolonightShell
import Holonight.Core

PopupContentLayout {
    id: root

    readonly property bool low: BatteryService.percent < 20 && BatteryService.discharging
    readonly property string stateLabel: BatteryService.charging ? qsTr("Charging") : BatteryService.fullyCharged ? qsTr("Fully charged") : BatteryService.discharging ? qsTr("Discharging") : qsTr("Idle")
    readonly property string timeText: root.formatTimeRemaining(BatteryService.timeRemaining, BatteryService.charging)
    readonly property color dividerColor: Qt.rgba(HoloniightPalette.borderPassive.r, HoloniightPalette.borderPassive.g, HoloniightPalette.borderPassive.b, 0.55)

    function formatTimeRemaining(seconds, charging) {
        if (seconds < 60)
            return "";

        const hours = Math.floor(seconds / 3600);
        const minutes = Math.floor((seconds % 3600) / 60);
        let duration = "";
        if (hours > 0)
            duration += hours + "h";

        if (minutes > 0)
            duration += (duration.length > 0 ? " " : "") + minutes + "m";

        return charging ? (duration + " " + qsTr("to full")) : (duration + " " + qsTr("remaining"));
    }

    // Subtle charge fill bar — a visual echo of the bar's battery glyph (REQ-F design idea).
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 8
        radius: 4
        color: Qt.rgba(HoloniightPalette.surface.r, HoloniightPalette.surface.g, HoloniightPalette.surface.b, 0.5)

        Rectangle {
            width: parent.width * Math.max(0, Math.min(100, BatteryService.percent)) / 100
            height: parent.height
            radius: parent.radius
            color: root.low ? HoloniightPalette.error : HoloniightPalette.accentCyan

            Behavior on width {
                NumberAnimation {
                    duration: 300
                    easing.type: Easing.OutCubic
                }

            }

            Behavior on color {
                ColorAnimation {
                    duration: 200
                    easing.type: Easing.OutCubic
                }

            }

        }

    }

    Rectangle {
        Layout.fillWidth: true
        objectName: "batteryMetricsDivider"
        visible: BatteryService.health > 0 || BatteryService.chargeCycles > 0
        Layout.topMargin: 2
        Layout.preferredHeight: 1
        color: root.dividerColor
    }

    MetricRow {
        visible: BatteryService.health > 0
        label: qsTr("Health")
        value: BatteryService.health + "%"
    }

    MetricRow {
        visible: BatteryService.chargeCycles > 0
        label: qsTr("Cycles")
        value: BatteryService.chargeCycles
    }

    header: Component {
        PopupHeader {
            extraPreferredWidth: 32
            title: qsTr("Battery")
            subtitle: root.timeText.length ? root.stateLabel + " · " + root.timeText : root.stateLabel
            trailingContent: HnLabel {
                objectName: "batteryPercentage"
                rawText: BatteryService.percent + "%"
                role: HnTypographyRole.Heading
                font.weight: Font.Medium
            }
            iconSource: "battery-symbolic"
        }

    }

    component MetricRow: RowLayout {
        id: metricRow

        property string label: ""
        property string value: ""

        Layout.fillWidth: true
        spacing: 8

        HnLabel {
            Layout.fillWidth: true
            rawText: metricRow.label
            role: HnTypographyRole.Caption
            color: HoloniightPalette.textSecondary
            elide: Text.ElideRight
        }

        HnLabel {
            rawText: metricRow.value
            role: HnTypographyRole.Code
            color: HoloniightPalette.textPrimary
        }

    }

}

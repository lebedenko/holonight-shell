import QtQuick
import QtQuick.Layouts
import Holonight.Components
import Holonight.Core

RowLayout {
    id: root
    required property var notification
    spacing: HnMetrics.appTitleIconSpacing

    ExternalIcon {
        iconName: root.notification.appIcon || "application-x-executable"
        fallbackIconName: "application-x-executable"
        iconSize: HnMetrics.appTitleIconSize
        Layout.preferredWidth: iconSize
        Layout.preferredHeight: iconSize
        Layout.alignment: Qt.AlignTop
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: HnMetrics.internalSpacing(HnControlSize.Compact)

        RowLayout {
            Layout.fillWidth: true
            spacing: HnMetrics.appTitleTextSpacing
            HnLabel {
                Layout.fillWidth: true
                rawText: root.notification.appName || qsTr("Notification")
                role: HnTypographyRole.Caption
                elide: Text.ElideRight
            }
            HnLabel {
                rawText: Qt.formatTime(new Date(root.notification.latestTimestampMs), Qt.locale().timeFormat(Locale.ShortFormat))
                role: HnTypographyRole.Caption
                color: HoloniightPalette.textMuted
            }
        }
        HnLabel {
            objectName: "notificationSummary"
            Layout.fillWidth: true
            rawText: root.notification.latestSummary || ""
            font.weight: Font.DemiBold
            maximumLineCount: 1
            elide: Text.ElideRight
        }
        HnLabel {
            objectName: "notificationBody"
            Layout.fillWidth: true
            visible: rawText.length > 0
            rawText: root.notification.latestBody || ""
            // Qt elides wrapped text but can silently drop a third explicit line.
            text: rawText.replace(/^([^\n]*\n[^\n]*)\n[\s\S]*$/, "$1…")
            color: HoloniightPalette.textSecondary
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }
}

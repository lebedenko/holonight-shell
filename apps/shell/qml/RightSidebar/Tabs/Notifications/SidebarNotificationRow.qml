import QtQuick
import QtQuick.Layouts
import Holonight.Components
import Holonight.Core

RowLayout {
    id: root
    required property var notification
    spacing: 8

    ExternalIcon {
        iconName: root.notification.appIcon || "application-x-executable"
        fallbackIconName: "application-x-executable"
        iconSize: 24
        Layout.preferredWidth: 24
        Layout.preferredHeight: 24
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        HnLabel {
            Layout.fillWidth: true
            rawText: root.notification.appName || qsTr("Notification")
            role: HnTypographyRole.Caption
            color: HoloniightPalette.textSecondary
            elide: Text.ElideRight
        }
        HnLabel {
            Layout.fillWidth: true
            rawText: root.notification.latestSummary || ""
            elide: Text.ElideRight
        }
        HnLabel {
            Layout.fillWidth: true
            visible: rawText.length > 0
            rawText: root.notification.latestBody || ""
            role: HnTypographyRole.Caption
            color: HoloniightPalette.textSecondary
            elide: Text.ElideRight
        }
    }

    HnLabel {
        rawText: Qt.formatTime(new Date(root.notification.latestTimestampMs), Qt.locale().timeFormat(Locale.ShortFormat))
        role: HnTypographyRole.Caption
        color: HoloniightPalette.textMuted
        Layout.alignment: Qt.AlignTop
    }
}

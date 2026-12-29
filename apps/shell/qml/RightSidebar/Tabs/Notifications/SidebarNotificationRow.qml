import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Components
import Holonight.Core

RowLayout {
    id: root
    objectName: "notificationRow"
    required property var notification
    property date referenceDate
    property string dismissLabel
    property bool cardHovered: false
    readonly property bool dismissible: dismissLabel.length > 0
    readonly property date timestamp: new Date(notification.latestTimestampMs)
    signal dismiss(bool keyboard)
    spacing: HnMetrics.appTitleIconSpacing

    function focusDismiss() {
        clear.forceActiveFocus(Qt.TabFocusReason)
    }

    function calendarDay(date) {
        // Compare local date fields on a uniform timeline, even across DST.
        return Date.UTC(date.getFullYear(), date.getMonth(), date.getDate()) / 86400000
    }

    function timestampText(date, now, locale) {
        const time = date.toLocaleTimeString(locale, Locale.ShortFormat)
        const days = calendarDay(now) - calendarDay(date)
        if (days === 0)
            return time
        if (days === 1)
            return qsTr("Yesterday, %1").arg(time)
        if (days > 1 && days < 7)
            return qsTr("%1, %2").arg(date.toLocaleDateString(locale, "dddd")).arg(time)

        // Keep the locale's field order and separators, omitting the weekday.
        let format = locale.dateFormat(Locale.LongFormat)
            .replace(/^d{3,4}[\s,،]*|[\s,،]*d{3,4}$/, "")
            .replace("MMMM", "MMM")
        if (date.getFullYear() === now.getFullYear()) {
            // Quoted separators can contain field letters (e.g. Spanish 'de').
            format = format.replace(/^y+[^dM]*|(?:'[^']*'|[^'dM])*y+.*$/, "")
        }
        return qsTr("%1, %2").arg(date.toLocaleDateString(locale, format)).arg(time)
    }

    HoverHandler {
        id: rowHover
        enabled: root.dismissible
    }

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

        GridLayout {
            id: header
            readonly property bool stacked: root.dismissible && width < stamp.implicitWidth
                                            + slot.implicitWidth + 2 * columnSpacing + HnMetrics.appTitleIconSize
            Layout.fillWidth: true
            columns: stacked ? 2 : 3
            columnSpacing: HnMetrics.appTitleTextSpacing
            rowSpacing: 0
            HnLabel {
                Layout.fillWidth: true
                objectName: "notificationApplication"
                Layout.minimumWidth: 0
                rawText: root.notification.appName || qsTr("Notification")
                role: HnTypographyRole.Caption
                elide: Text.ElideRight
            }
            HnLabel {
                id: stamp
                Layout.row: header.stacked ? 1 : 0
                Layout.column: header.stacked ? 0 : 1
                Layout.columnSpan: header.stacked ? 2 : 1
                Layout.fillWidth: header.stacked
                wrapMode: header.stacked ? Text.WordWrap : Text.NoWrap
                maximumLineCount: header.stacked ? 2 : 1
                objectName: "notificationTimestamp"
                rawText: root.dismissible ? root.timestampText(root.timestamp, root.referenceDate, Qt.locale())
                                          : Qt.formatTime(root.timestamp, Qt.locale().timeFormat(Locale.ShortFormat))
                Layout.minimumWidth: root.dismissible ? 0 : implicitWidth
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignRight
                Controls.ToolTip.visible: timestampHover.hovered
                Controls.ToolTip.text: root.timestamp.toLocaleString(Qt.locale(), Locale.LongFormat)
                HoverHandler {
                    id: timestampHover
                    enabled: root.dismissible
                }
                role: HnTypographyRole.Caption
                color: HoloniightPalette.textMuted
            }

            FocusScope {
                id: slot
                Layout.row: 0
                Layout.column: header.stacked ? 1 : 2
                visible: root.dismissible
                activeFocusOnTab: true
                implicitWidth: HnMetrics.controlHeight(HnControlSize.Xs)
                implicitHeight: implicitWidth

                Controls.ToolButton {
                    id: clear
                    objectName: "notificationDismiss"
                    anchors.fill: parent
                    visible: root.cardHovered || rowHover.hovered || slot.activeFocus
                    focus: true
                    focusPolicy: Qt.NoFocus
                    padding: HnMetrics.internalSpacing(HnControlSize.Compact)
                    icon.name: "window-close-symbolic"
                    icon.width: HnMetrics.iconSize(HnControlSize.Compact)
                    icon.height: HnMetrics.iconSize(HnControlSize.Compact)
                    Accessible.name: root.dismissLabel
                    Controls.ToolTip.visible: hovered || visualFocus
                    Controls.ToolTip.text: root.dismissLabel
                    onClicked: root.dismiss(visualFocus)
                }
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

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls
import HolonightShell

ColumnLayout {
    id: root
    spacing: HnMetrics.internalSpacing(HnControlSize.Large)
    property var history: []
    property string day: new Date().toDateString()

    function refresh() { history = NotificationService.historyByDay() }
    Component.onCompleted: refresh()
    Connections {
        target: NotificationService
        function onHistoryChanged() { root.refresh() }
    }
    Timer {
        interval: 60000
        running: root.visible
        repeat: true
        onTriggered: {
            const currentDay = new Date().toDateString()
            if (root.day !== currentDay) {
                root.day = currentDay
                root.refresh()
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: Infinity
        columns: root.width >= dnd.implicitWidth + clearButton.implicitWidth + columnSpacing ? 2 : 1
        Controls.Switch {
            id: dnd
            text: qsTr("Do Not Disturb")
            checked: NotificationService.dndEnabled
            onToggled: NotificationService.dndEnabled = checked
        }
        Controls.ToolButton {
            id: clearButton
            Layout.maximumWidth: implicitWidth
            Layout.alignment: Qt.AlignRight
            objectName: "sidebarClearHistory"
            text: qsTr("Clear all")
            icon.name: "trash-empty"
            display: Controls.AbstractButton.TextBesideIcon
            focusPolicy: Qt.StrongFocus
            enabled: root.history.length > 0
            onClicked: NotificationService.clearHistory()
        }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: HnMetrics.separatorWidth
        color: HoloniightPalette.borderPassive
    }

    Item {
        visible: root.history.length === 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        ColumnLayout {
            anchors.centerIn: parent
            spacing: root.spacing
            HnIcon {
                Layout.alignment: Qt.AlignHCenter
                size: HnMetrics.appTitleIconSize
                name: "notifications-normal"
                normalColor: HoloniightPalette.textMuted
            }
            HnLabel {
                rawText: qsTr("No notification history")
                color: HoloniightPalette.textSecondary
            }
        }
    }

    Controls.ScrollView {
        objectName: "notificationScroll"
        visible: root.history.length > 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 0
        clip: true
        contentWidth: availableWidth
        contentHeight: contentColumn.implicitHeight
        Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

        ColumnLayout {
            id: contentColumn
            width: parent.width
            spacing: HnMetrics.horizontalPadding(HnControlSize.Hero)

            Repeater {
                model: [true, false]
                ColumnLayout {
                    id: section
                    required property bool modelData
                    readonly property var groups: root.history.filter(group => group.today === modelData)
                    visible: groups.length > 0
                    Layout.fillWidth: true
                    spacing: HnMetrics.internalSpacing(HnControlSize.Hero)

                    RowLayout {
                        Layout.topMargin: HnMetrics.internalSpacing(HnControlSize.Compact)
                        spacing: root.spacing
                        HnLabel {
                            rawText: section.modelData ? qsTr("Today") : qsTr("Earlier")
                            role: HnTypographyRole.Subheading
                        }
                        HnLabel {
                            objectName: section.modelData ? "todayTotal" : "earlierTotal"
                            rawText: String(section.groups.reduce((sum, group) => sum + group.totalCount, 0))
                            color: HoloniightPalette.textMuted
                        }
                    }

                    Repeater {
                        model: section.groups
                        SidebarNotificationCard {
                            required property var modelData
                            Layout.fillWidth: true
                            notification: modelData
                        }
                    }
                }
            }
        }
    }
}

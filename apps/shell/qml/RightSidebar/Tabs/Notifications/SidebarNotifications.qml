pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import HolonightShell

ColumnLayout {
    id: root
    spacing: 8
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

    Flow {
        Layout.fillWidth: true
        spacing: 8
        Controls.Switch {
            text: qsTr("Do Not Disturb")
            checked: NotificationService.dndEnabled
            onToggled: NotificationService.dndEnabled = checked
        }
        Controls.Button {
            objectName: "sidebarClearHistory"
            text: qsTr("Clear all")
            enabled: root.history.length > 0
            onClicked: NotificationService.clearHistory()
        }
    }

    Controls.ScrollView {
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
            spacing: 8

            HnLabel {
                visible: root.history.length === 0
                rawText: qsTr("No notification history")
                color: HoloniightPalette.textSecondary
            }

            Repeater {
                model: [true, false]
                ColumnLayout {
                    id: section
                    required property bool modelData
                    readonly property var groups: root.history.filter(group => group.today === modelData)
                    visible: groups.length > 0
                    Layout.fillWidth: true

                    HnLabel {
                        rawText: section.modelData ? qsTr("Today") : qsTr("Earlier")
                        role: HnTypographyRole.Subheading
                    }

                    Repeater {
                        model: section.groups
                        ColumnLayout {
                            id: group
                            required property var modelData
                            property bool expanded: false
                            Layout.fillWidth: true

                            SidebarNotificationRow {
                                Layout.fillWidth: true
                                notification: group.modelData
                            }

                            Controls.Button {
                                visible: group.modelData.totalCount > 1
                                text: group.expanded ? qsTr("Show less")
                                                     : qsTr("Show %n more", "", group.modelData.totalCount - 1)
                                onClicked: group.expanded = !group.expanded
                            }

                            Repeater {
                                model: group.expanded ? group.modelData.members.slice(1) : []
                                SidebarNotificationRow {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    notification: Object.assign({}, group.modelData, modelData)
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

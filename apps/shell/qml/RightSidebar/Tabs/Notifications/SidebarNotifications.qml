pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import Holonight.Components
import Holonight.Controls
import HolonightShell

ColumnLayout {
    id: root
    spacing: 8
    property var history: []
    property bool showRules: false
    property string day: new Date().toDateString()

    function refresh() { history = NotificationService.historyByDay() }
    Component.onCompleted: refresh()
    Connections {
        target: NotificationService
        function onHistoryChanged() { Qt.callLater(root.refresh) }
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

    Controls.Button {
        text: root.showRules ? qsTr("Show history") : qsTr("App rules and diagnostics")
        onClicked: root.showRules = !root.showRules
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
                visible: !root.showRules && root.history.length === 0
                rawText: qsTr("No notification history")
                color: HoloniightPalette.textSecondary
            }

            Repeater {
                model: root.showRules ? [] : [true, false]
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

            ColumnLayout {
                visible: root.showRules
                Layout.fillWidth: true
                // ── Daemon conflict diagnostic ────────────────────────────────────
                RowLayout {
                    visible: NotificationService.daemonConflict
                    Layout.fillWidth: true
                    spacing: 8
                    Layout.topMargin: 4

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 1
                        color: HoloniightPalette.surface
                        visible: false  // spacer line hidden; topMargin provides gap
                    }

                    Text {
                        text: "⚠"
                        color: HoloniightPalette.error
                        font.pointSize: HolonightTheme.microSize
                    }

                    HnLabel {
                        rawText: qsTr("Notification daemon conflict: ")
                            + (NotificationService.daemonConflictOwner !== "" ? NotificationService.daemonConflictOwner : "unknown")
                            + qsTr("\nStop this service to enable HoloNight notifications.")
                        role: HnTypographyRole.Body
                        color: HoloniightPalette.textPrimary
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                // ── Per-app rules ─────────────────────────────────────────────────
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 1
                    color: HoloniightPalette.surface
                    Layout.topMargin: 8
                    Layout.bottomMargin: 4
                }

                HnLabel {
                    rawText: qsTr("App Notifications")
                    role: HnTypographyRole.Subheading
                    color: HoloniightPalette.textPrimary
                    Layout.fillWidth: true
                }

                HnEmptyState {
                    objectName: "notificationEmptyState"
                    visible: NotificationRuleModel.rowCount() === 0
                    titleText: qsTr("No apps seen yet")
                    Layout.fillWidth: true
                }

                Repeater {
                    model: root.showRules ? NotificationRuleModel : null

                    delegate: HnSettingsRow {
                        id: appRuleDelegate

                        objectName: "notificationRuleRow"
                        required property string appName
                        required property string displayName
                        required property string displayIcon
                        required property bool ruleEnabled
                        required property int urgencyFilter
                        required property int index

                        Layout.fillWidth: true
                        titleText: appRuleDelegate.displayName
                        leadingContent: Component {
                            ExternalIcon {
                                iconName: appRuleDelegate.displayIcon
                                iconSize: 20
                                tintColor: HoloniightPalette.textSecondary
                                fallbackIconName: "application-x-executable"
                                preferSemanticTint: false
                                width: 20
                                height: 20
                            }
                        }

                        control: Component {
                            RowLayout {
                                spacing: 8

                                Controls.Switch {
                                    id: enableSwitch
                                    objectName: "notificationRuleEnabled"
                                    checked: appRuleDelegate.ruleEnabled
                                    onToggled: NotificationRuleModel.setEnabled(appRuleDelegate.index, checked)
                                }

                                HnIconComboBox {
                                    id: urgencyCombo
                                    objectName: "notificationUrgencyCombo"
                                    implicitWidth: 130
                                    currentIndex: appRuleDelegate.urgencyFilter
                                    model: [qsTr("All"), qsTr("Block Low"), qsTr("Block Normal"),
                                        qsTr("Block Low+Normal")]
                                    enabled: appRuleDelegate.ruleEnabled
                                    onActivated: NotificationRuleModel.setUrgencyFilter(appRuleDelegate.index,
                                                                                        urgencyCombo.currentIndex)
                                }
                            }
                        }
                    }
                }

            }
        }
    }
}

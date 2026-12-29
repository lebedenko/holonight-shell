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
    property date referenceDate: new Date()
    readonly property var styleHints: Qt.styleHints
    // Motion preference is available starting with Qt 6.12.
    property bool animate: styleHints.accessibility.motionPreference === undefined
                           || styleHints.accessibility.motionPreference !== Qt.MotionPreference.ReducedMotion

    function checkDate(now) {
        if (now.toDateString() !== referenceDate.toDateString()) {
            referenceDate = now
            refresh()
        }
    }

    function dismiss(ids, keyboard, sectionIndex, cardIndex, row, app) {
        NotificationService.removeHistoryEntries(ids)
        if (!keyboard)
            return
        Qt.callLater(() => {
            const section = sections.itemAt(sectionIndex)
            const same = section.groups.findIndex(group => group.appName === app)
            const other = sections.itemAt(1 - sectionIndex)
            if (same >= 0)
                section.cards.itemAt(same).focusRow(row)
            else if (cardIndex < section.cards.count)
                section.cards.itemAt(cardIndex).focusRow(0)
            else if (sectionIndex === 0 && other.cards.count)
                other.cards.itemAt(0).focusRow(0)
            else if (section.cards.count)
                section.cards.itemAt(section.cards.count - 1).focusRow(0)
            else if (other.cards.count)
                other.cards.itemAt(other.cards.count - 1).focusRow(0)
            else
                dnd.forceActiveFocus(Qt.TabFocusReason)
        })
    }

    onVisibleChanged: if (visible) checkDate(new Date())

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
        onTriggered: root.checkDate(new Date())
    }

    GridLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: Infinity
        columns: root.width >= dnd.implicitWidth + clearButton.implicitWidth + columnSpacing ? 2 : 1
        Controls.Switch {
            id: dnd
            objectName: "historyDnd"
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
        id: scroll
        objectName: "notificationScroll"
        visible: root.history.length > 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 0
        clip: true
        contentWidth: availableWidth
        contentHeight: contentColumn.implicitHeight
        Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

        function revealFocus() {
            if (!activeFocus || !visible || !Window.window)
                return
            const control = Window.window.activeFocusItem as Controls.ToolButton
            const viewport = contentItem as Flickable
            if (!control || !control.visualFocus || !viewport)
                return
            const top = control.mapToItem(contentColumn, 0, 0).y
            const bottom = top + control.height
            if (top < viewport.contentY)
                viewport.contentY = Math.max(0, top)
            else if (bottom > viewport.contentY + viewport.height)
                viewport.contentY = Math.max(0, Math.min(contentHeight, bottom) - viewport.height)
        }

        Connections {
            target: scroll.Window.window
            function onActiveFocusItemChanged() { Qt.callLater(scroll.revealFocus) }
        }

        component Reposition: Transition {
            enabled: root.animate
            NumberAnimation { properties: "y"; duration: 150; easing.type: Easing.OutCubic }
            onRunningChanged: if (!running) Qt.callLater(scroll.revealFocus)
        }

        Column {
            id: contentColumn
            move: Reposition {}
            width: parent.width
            spacing: HnMetrics.horizontalPadding(HnControlSize.Hero)

            Repeater {
                id: sections
                model: [true, false]
                Column {
                    id: section
                    required property bool modelData
                    readonly property var groups: root.history.filter(group => group.today === modelData)
                    visible: groups.length > 0
                    width: contentColumn.width
                    required property int index
                    property alias cards: cards
                    spacing: HnMetrics.internalSpacing(HnControlSize.Hero)

                    // Keep delegates (including disclosure state) keyed by app within this day.
                    ListModel { id: apps }
                    function syncApps() {
                        for (let i = 0; i < groups.length; ++i) {
                            const name = groups[i].appName
                            let from = i
                            while (from < apps.count && apps.get(from).app !== name)
                                ++from
                            if (from === apps.count)
                                apps.insert(i, { app: name })
                            else if (from !== i)
                                apps.move(from, i, 1)
                        }
                        if (apps.count > groups.length)
                            apps.remove(groups.length, apps.count - groups.length)
                    }
                    onGroupsChanged: syncApps()
                    move: Reposition {}

                    RowLayout {
                        height: implicitHeight + HnMetrics.internalSpacing(HnControlSize.Compact)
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
                        id: cards
                        model: apps
                        SidebarNotificationCard {
                            required property string app
                            required property int index
                            width: section.width
                            notification: section.groups.find(group => group.appName === app) ?? { totalCount: 0 }
                            animate: root.animate
                            dismissible: true
                            referenceDate: root.referenceDate
                            onGroupedChanged: if (!grouped) expanded = false
                            onDismiss: (ids, row, keyboard) => root.dismiss(ids, keyboard, section.index, index, row, app)
                        }
                    }
                }
            }
        }
    }
}

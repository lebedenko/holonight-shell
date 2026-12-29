pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import Holonight.Core
import Holonight.Controls

import HolonightShell

ColumnLayout {
    id: root

    property date today: new Date()
    property date month: new Date(today.getFullYear(), today.getMonth(), 1)
    property string selectedDate: dateKey(today)
    property int cacheRevision: 0
    readonly property var dayModel: buildDayModel(month.getFullYear(), month.getMonth(), CalendarService.weekStartDay)
    readonly property var events: {
        const revision = cacheRevision
        const last = dayModel[dayModel.length - 1]
        const end = new Date(last.year, last.month, last.day + 1)
        return CalendarService.eventsForDates(dayModel[0].key, dateKey(end))
    }
    readonly property var agenda: events.filter(event => onDate(event, selectedDate))
    readonly property var weekdays: Array.from({length: 7}, (_, index) =>
        Qt.locale().dayName((index + (CalendarService.weekStartDay === "Sun" ? 6 : 0)) % 7 + 1,
                            Locale.ShortFormat))

    Layout.fillWidth: true
    spacing: 4

    FontMetrics {
        id: dayFontMetrics
        font.family: AppearanceService.uiFont
        font.pointSize: HolonightTheme.captionSize
    }

    Connections {
        target: CalendarService
        function onCachedEventsChanged() { root.cacheRevision++ }
    }

    Timer {
        interval: 60000
        repeat: true
        running: root.visible
        onTriggered: {
            const now = new Date()
            if (root.dateKey(now) !== root.dateKey(root.today))
                root.today = now
        }
    }

    function dateKey(date) {
        return Qt.formatDate(date, "yyyy-MM-dd")
    }

    function dayColors(date) {
        const colors = []
        for (const event of events) {
            if (!onDate(event, date)) continue
            const color = event.calendarColor || HoloniightPalette.accentViolet.toString()
            if (!colors.includes(color)) colors.push(color)
            if (colors.length === 3) break
        }
        return colors
    }

    function onDate(event, date) {
        return event.firstDate <= date && event.lastDate >= date
    }

    function moveMonth(offset) {
        const date = new Date(month.getFullYear(), month.getMonth() + offset, 1)
        month = date
        selectedDate = dateKey(date)
    }

    function buildDayModel(year, month, weekStart) {
        const startDayOffset = (weekStart === "Sun") ? 0 : 1
        const firstDate = new Date(year, month, 1)
        const firstDayOfWeek = firstDate.getDay()
        const leadingDays = (firstDayOfWeek - startDayOffset + 7) % 7
        const daysInMonth = new Date(year, month + 1, 0).getDate()
        const cellCount = leadingDays + daysInMonth > 35 ? 42 : 35
        const today = root.today
        const todayYear = today.getFullYear()
        const todayMonth = today.getMonth()
        const todayDay = today.getDate()
        const result = []

        for (let i = 0; i < cellCount; i++) {
            const dayDate = new Date(year, month, 1 - leadingDays + i)
            const dayYear = dayDate.getFullYear()
            const dayMonth = dayDate.getMonth()
            const dayOfMonth = dayDate.getDate()
            const dayOfWeek = dayDate.getDay()
            result.push({
                key: root.dateKey(dayDate),
                day: dayOfMonth,
                month: dayMonth,
                year: dayYear,
                isCurrentMonth: dayYear === year && dayMonth === month,
                isToday: dayYear === todayYear && dayMonth === todayMonth && dayOfMonth === todayDay,
                isWeekend: dayOfWeek === 0 || dayOfWeek === 6
            })
        }
        return result
    }

    RowLayout {
        Layout.fillWidth: true

        Controls.ToolButton {
            objectName: "previousMonth"
            icon.name: "chevron-left"
            Accessible.name: qsTr("Previous month")
            onClicked: root.moveMonth(-1)
        }
        HnLabel {
            objectName: "displayedMonth"
            rawText: Qt.formatDate(root.month, "MMMM yyyy")
            role: HnTypographyRole.Subheading
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
        }
        Controls.ToolButton {
            objectName: "nextMonth"
            icon.name: "chevron-right"
            Accessible.name: qsTr("Next month")
            onClicked: root.moveMonth(1)
        }
        Controls.ToolButton {
            id: todayButton
            objectName: "selectToday"
            text: qsTr("Today")
            enabled: root.selectedDate !== root.dateKey(root.today)
            contentItem: HnLabel {
                rawText: todayButton.text
                horizontalAlignment: Text.AlignRight
                verticalAlignment: Text.AlignVCenter
                color: todayButton.enabled ? HoloniightPalette.primary : HoloniightPalette.textDisabled
            }
            onClicked: {
                root.today = new Date()
                root.month = new Date(root.today.getFullYear(), root.today.getMonth(), 1)
                root.selectedDate = root.dateKey(root.today)
            }
        }
    }

    Item {
        id: dayHeaderRow
        Layout.fillWidth: true
        implicitHeight: Math.max(20, dayFontMetrics.height + 4)

        Repeater {
            model: root.weekdays
            HnLabel {
                required property string modelData
                required property int index
                x: index * width
                width: dayHeaderRow.width / 7
                horizontalAlignment: Text.AlignHCenter
                rawText: modelData.toLocaleUpperCase()
                role: HnTypographyRole.Caption
                color: HoloniightPalette.textSecondary
            }
        }
    }

    Item {
        id: dayGrid
        Layout.fillWidth: true
        readonly property real cellSize: width / 7
        implicitHeight: root.dayModel.length / 7 * cellSize

        Repeater {
            model: root.dayModel
            Controls.ToolButton {
                id: dayButton
                objectName: "sidebarDay-" + index
                required property var modelData
                required property int index
                readonly property bool selected: root.selectedDate === modelData.key
                x: (index % 7) * width
                y: Math.floor(index / 7) * height
                width: dayGrid.cellSize
                height: dayGrid.cellSize
                text: String(modelData.day)
                Accessible.name: Qt.formatDate(new Date(modelData.year, modelData.month, modelData.day),
                                               Qt.locale().dateFormat(Locale.LongFormat))
                Accessible.selected: selected
                onClicked: root.selectedDate = modelData.key

                contentItem: HnLabel {
                    rawText: dayButton.text
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    role: HnTypographyRole.Caption
                    font.weight: dayButton.modelData.isToday ? Font.Bold : Font.Normal
                    color: dayButton.modelData.isCurrentMonth ? HoloniightPalette.textPrimary : HoloniightPalette.textMuted
                }

                background: Rectangle {
                    id: daySurface
                    radius: 4
                    readonly property bool hot: dayButton.hovered && dayButton.HnInputInteraction.hoverAllowed
                    color: dayButton.selected ? (hot || dayButton.down ? HoloniightPalette.surfaceSelectedHover : HoloniightPalette.surfaceSelected)
                           : dayButton.down ? HoloniightPalette.pressedOverlay : hot ? HoloniightPalette.surfaceHover : "transparent"
                    border.width: dayButton.visualFocus ? HnMetrics.focusBorderWidth : HnMetrics.borderWidth
                    border.color: dayButton.visualFocus ? HoloniightPalette.borderFocus
                                  : dayButton.selected ? HoloniightPalette.selectionIndicator
                                  : dayButton.modelData.isToday ? HoloniightPalette.borderPassive : "transparent"
                }

                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 5
                    objectName: "eventMarker"
                    spacing: 2
                    visible: markers.count > 0
                    Repeater {
                        id: markers
                        model: root.dayColors(dayButton.modelData.key)
                        Rectangle {
                            required property string modelData
                            width: 6
                            height: width
                            radius: width / 2
                            color: CalendarService.indicatorColor(modelData, (dayButton.selected
                                   ? daySurface.color : HoloniightPalette.surface).toString())
                        }
                    }
                }
            }
        }
    }
}

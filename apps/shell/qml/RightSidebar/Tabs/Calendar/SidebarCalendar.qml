pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Holonight.Core
import HolonightShell
import "../Overview"

ColumnLayout {
    id: root
    spacing: 14

    SidebarCalendarGrid {
        id: grid
        objectName: "sidebarCalendarGrid"
        Layout.fillWidth: true
    }

    HnLabel {
        Layout.fillWidth: true
        rawText: {
            const parts = grid.selectedDate.split("-")
            return Qt.formatDate(new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2])),
                                 Qt.locale().dateFormat(Locale.LongFormat))
        }
        role: HnTypographyRole.Subheading
        elide: Text.ElideRight
    }

    HnLabel {
        objectName: "emptyDay"
        visible: CalendarService.hasCalendars && grid.agenda.length === 0
                 && CalendarService.upcomingState === CalendarService.Ready
        rawText: qsTr("No events")
        color: HoloniightPalette.textSecondary
    }

    Repeater {
        model: grid.agenda
        RowLayout {
            id: eventRow
            required property var modelData
            Layout.fillWidth: true
            Rectangle {
                implicitWidth: 8
                implicitHeight: 8
                radius: width / 2
                color: CalendarService.indicatorColor(eventRow.modelData.calendarColor, HoloniightPalette.surface.toString())
            }
            HnLabel {
                rawText: eventRow.modelData.isAllDay ? qsTr("All day") : Qt.formatTime(eventRow.modelData.startTime, "hh:mm")
                color: HoloniightPalette.textSecondary
            }
            HnLabel {
                Layout.fillWidth: true
                rawText: eventRow.modelData.title
                wrapMode: Text.Wrap
            }
        }
    }

    SidebarOverviewUpcoming {
        Layout.fillWidth: true
        compact: false
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls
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

    HnSeparator {
        objectName: "calendarGridSeparator"
        Layout.fillWidth: true
    }

    HnLabel {
        objectName: "selectedDateHeading"
        Layout.fillWidth: true
        rawText: {
            const parts = grid.selectedDate.split("-")
            const date = new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2]))
            let format = Qt.locale().dateFormat(Locale.LongFormat)
            if (date.getFullYear() === grid.month.getFullYear()) {
                // Keep local field order, dropping the year and its adjoining punctuation or literals.
                format = format.replace(/^yyyy[^Md]*|(?:[,\s]|'[^']*')*yyyy[^Md]*$/, "")
            }
            return Qt.formatDate(date, format)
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
        ColumnLayout {
            id: eventRow
            required property var modelData
            required property int index
            Layout.fillWidth: true
            spacing: root.spacing

            HnSeparator {
                objectName: "agendaSeparator-" + eventRow.index
                Layout.fillWidth: true
                visible: eventRow.index > 0
            }

            RowLayout {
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
    }

    HnSeparator {
        objectName: "upcomingSeparator"
        Layout.fillWidth: true
        visible: upcoming.visible
    }

    SidebarOverviewUpcoming {
        id: upcoming
        Layout.fillWidth: true
        compact: false
    }
}

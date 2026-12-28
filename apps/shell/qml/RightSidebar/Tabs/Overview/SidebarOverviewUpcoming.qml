pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtQuick.Effects
import Holonight.Core
import Holonight.Controls

import HolonightShell

ColumnLayout {
    id: root

    objectName: "sidebarUpcoming"
    visible: CalendarService.hasCalendars
    enabled: visible
    signal switchTab(string tabId)
    property bool compact: true

    Layout.fillWidth: true
    spacing: 8

    property int tickCounter: 0

    // Only ticks while the sidebar is visible — avoids updating off-screen.
    Timer {
        interval: 60000
        repeat: true
        running: root.visible
        onTriggered: root.tickCounter++
    }

    Component.onCompleted: {
        CalendarService.notifySidebarOpened()
    }

    function formatDuration(startTime, endTime) {
        const start = new Date(startTime)
        const end = new Date(endTime)
        if (isNaN(start.getTime()) || isNaN(end.getTime())) return ""
        const diffMs = end - start
        if (diffMs <= 0) return ""
        const totalMin = Math.round(diffMs / 60000)
        if (totalMin <= 0) return ""
        const hrs = Math.floor(totalMin / 60)
        const mins = totalMin % 60
        if (hrs === 0) return totalMin + " min"
        if (mins === 0) return hrs + "h"
        return hrs + "h " + mins + "m"
    }

    function allDayLocalDate(value) {
        return new Date(value.getUTCFullYear(), value.getUTCMonth(), value.getUTCDate())
    }

    function formatAllDaySecondary(start, end, today) {
        const tomorrow = new Date(today.getFullYear(), today.getMonth(), today.getDate() + 1)
        if (start <= today)
            return end <= tomorrow ? qsTr("Today") : qsTr("Until %1").arg(Qt.formatDate(end, "d MMM"))
        return start.getTime() === tomorrow.getTime() ? qsTr("Tomorrow") : Qt.formatDate(start, "d MMM")
    }

    function getLocationIcon(location) {
        if (!location) return "";
        const loc = location.toLowerCase();
        if (loc.includes("meeting") || loc.includes("teams") || loc.includes("zoom") || loc.includes("meet") || loc.startsWith("http") || loc.includes("online")) {
            return "camera-video-symbolic";
        }
        return "mark-location-symbolic";
    }

    function getEventState(startTime, endTime, isAllDay, index) {
        const dummy = root.tickCounter // force re-evaluation on timer tick
        const now = new Date()
        const start = new Date(startTime)
        const end = new Date(endTime)

        if (isNaN(start.getTime()) || isNaN(end.getTime())) {
            return {
                name: "upcoming",
                color: HoloniightPalette.borderPassive,
                text: "",
                progress: 0,
                isHighlighted: false
            }
        }

        if (isAllDay) {
            const today = new Date(now.getFullYear(), now.getMonth(), now.getDate())
            const firstDay = root.allDayLocalDate(start)
            const endDay = end > start ? root.allDayLocalDate(end)
                                       : new Date(firstDay.getFullYear(), firstDay.getMonth(), firstDay.getDate() + 1)
            const isCurrentlyActive = today >= firstDay && today < endDay
            const text = root.formatAllDaySecondary(firstDay, endDay, today)
            const isHighlighted = isCurrentlyActive || (index === 0)
            const col = isCurrentlyActive ? HoloniightPalette.success
                        : (isHighlighted ? HoloniightPalette.accentBlue
                                         : Qt.rgba(HoloniightPalette.accentBlue.r, HoloniightPalette.accentBlue.g, HoloniightPalette.accentBlue.b, 0.4))
            return {
                name: isCurrentlyActive ? "active" : "upcoming",
                color: col,
                text: text,
                progress: isCurrentlyActive ? 1.0 : 0,
                isHighlighted: isHighlighted
            }
        }

        const isActive = now >= start && now < end
        if (isActive) {
            const diffMs = end - now
            const totalMin = Math.round(diffMs / 60000)
            let text = ""
            if (totalMin <= 0) {
                text = "Ending"
            } else if (totalMin < 60) {
                text = "Ends in " + totalMin + " min"
            } else {
                const hrs = Math.floor(totalMin / 60)
                const mins = totalMin % 60
                text = "Ends in " + hrs + "h" + (mins > 0 ? " " + mins + "m" : "")
            }

            let progress = 0.0
            const durationMs = end - start
            if (durationMs > 0) {
                progress = (now - start) / durationMs
            }

            return {
                name: "active",
                color: HoloniightPalette.success,
                text: text,
                progress: Math.min(1.0, Math.max(0.0, progress)),
                isHighlighted: true
            }
        }

        const diffMs = start - now
        const diffMin = Math.round(diffMs / 60000)

        const isHighlighted = (index === 0)

        if (diffMin > 0 && diffMin <= 15) {
            return {
                name: "soon",
                color: isHighlighted ? HoloniightPalette.warning : Qt.rgba(HoloniightPalette.warning.r, HoloniightPalette.warning.g, HoloniightPalette.warning.b, 0.4),
                text: "In " + diffMin + " min",
                progress: 0,
                isHighlighted: isHighlighted
            }
        }

        // General upcoming
        let text = ""
        const todayDate = now.getDate()
        const tomorrow = new Date()
        tomorrow.setDate(now.getDate() + 1)
        const tomorrowDate = tomorrow.getDate()

        const startDay = start.getDate()

        if (start.getFullYear() === now.getFullYear() && start.getMonth() === now.getMonth()) {
            if (startDay === todayDate) {
                if (diffMin >= 60) {
                    const hrs = Math.floor(diffMin / 60)
                    text = "In " + hrs + " h"
                } else {
                    text = "In " + diffMin + " min"
                }
            } else if (startDay === tomorrowDate) {
                text = "Tomorrow"
            } else {
                text = Qt.formatDate(start, "d MMM")
            }
        } else {
            text = Qt.formatDate(start, "d MMM")
        }

        return {
            name: "upcoming",
            color: isHighlighted ? HoloniightPalette.accentBlue : Qt.rgba(HoloniightPalette.accentBlue.r, HoloniightPalette.accentBlue.g, HoloniightPalette.accentBlue.b, 0.4),
            text: text,
            progress: 0,
            isHighlighted: isHighlighted
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6

        HnLabel {
            Layout.fillWidth: true
            rawText: qsTr("Upcoming")
            role: HnTypographyRole.Subheading
            elide: Text.ElideRight
        }

        Controls.Button {
            visible: root.compact
            text: qsTr("Calendar")
            onClicked: root.switchTab("calendar")
        }
    }

    // Loading state
    HnLoadingState {
        objectName: "upcomingLoadingState"
        Layout.fillWidth: true
        visible: CalendarService.upcomingState === CalendarService.Loading &&
                 CalendarService.upcomingEvents !== null && eventRepeater.count === 0
        running: visible
        titleText: qsTr("Loading upcoming events")
    }

    // Connection Error state
    Item {
        Layout.fillWidth: true
        implicitHeight: Math.max(44, connectionErrorColumn.implicitHeight)
        visible: CalendarService.upcomingState === CalendarService.ConnectError

        ColumnLayout {
            id: connectionErrorColumn
            anchors.fill: parent
            spacing: 2

            HnLabel {
                Layout.fillWidth: true
                rawText: qsTr("Calendar connection error")
                role: HnTypographyRole.Caption
                color: HoloniightPalette.warning
                elide: Text.ElideRight
            }

            HnLabel {
                Layout.fillWidth: true
                rawText: CalendarService.lastError
                role: HnTypographyRole.Caption
                color: HoloniightPalette.textSecondary
                elide: Text.ElideRight
                visible: CalendarService.lastError !== ""
            }
        }
    }

    // Offline state
    Item {
        Layout.fillWidth: true
        implicitHeight: Math.max(16, offlineLabel.implicitHeight + 4)
        visible: CalendarService.upcomingState === CalendarService.Offline

        HnLabel {
            id: offlineLabel
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            rawText: eventRepeater.count ? qsTr("No connection — showing cached events") : qsTr("No connection")
            role: HnTypographyRole.Caption
            color: HoloniightPalette.textSecondary
            elide: Text.ElideRight
        }
    }

    // Empty state
    Item {
        Layout.fillWidth: true
        implicitHeight: Math.max(32, emptyLabel.implicitHeight + 8)
        objectName: "upcomingEmpty"
        visible: eventRepeater.count === 0 && CalendarService.upcomingState === CalendarService.Ready

        HnLabel {
            id: emptyLabel
            anchors.centerIn: parent
            rawText: qsTr("No upcoming events")
            role: HnTypographyRole.Caption
            color: HoloniightPalette.textSecondary
        }
    }

    // Event list
    ColumnLayout {
        id: listContainer
        Layout.fillWidth: true
        spacing: 8
        visible: eventRepeater.count > 0

        Repeater {
            id: eventRepeater
            model: CalendarService.upcomingEvents

            delegate: Item {
                id: eventRow

                required property date startTime
                required property date endTime
                required property bool isAllDay
                required property string title
                required property string calendarColor
                readonly property color marker: CalendarService.indicatorColor(calendarColor, HoloniightPalette.surface.toString())
                required property string location
                required property int index

                Layout.fillWidth: true
                visible: !root.compact || index < 3
                implicitHeight: visible ? cardColumn.implicitHeight + 24 : 0

                property var eventState: root.getEventState(startTime, endTime, isAllDay, index)
                property string _duration: root.formatDuration(startTime, endTime)
                property string _locationIcon: root.getLocationIcon(location)

                Rectangle {
                    id: cardRect
                    anchors.fill: parent
                    radius: 8
                    color: Qt.rgba(HoloniightPalette.surface.r, HoloniightPalette.surface.g, HoloniightPalette.surface.b, 0.45)
                    border.color: Qt.rgba(HoloniightPalette.borderPassive.r, HoloniightPalette.borderPassive.g, HoloniightPalette.borderPassive.b, 0.05)
                    border.width: 1
                    clip: true

                    Rectangle {
                        id: accentBar
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 4
                        color: eventRow.marker
                    }

                    ColumnLayout {
                        id: cardColumn
                        anchors.left: parent.left
                        anchors.leftMargin: 16
                        anchors.right: parent.right
                        anchors.rightMargin: 16
                        anchors.top: parent.top
                        anchors.topMargin: 12
                        spacing: 8

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 16

                            ColumnLayout {
                                Layout.alignment: Qt.AlignTop
                                Layout.preferredWidth: Math.max(75, Math.min(cardColumn.width * 0.35, eventTime.implicitWidth))
                                spacing: 2

                                HnLabel {
                                    id: eventTime
                                    rawText: eventRow.isAllDay ? qsTr("All day") : Qt.formatTime(eventRow.startTime, "hh:mm")
                                    role: HnTypographyRole.Subheading
                                    font.bold: true
                                    color: HoloniightPalette.textPrimary
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }

                                HnLabel {
                                    rawText: eventRow.eventState.text
                                    role: HnTypographyRole.Caption
                                    font.bold: eventRow.eventState.isHighlighted
                                    color: eventRow.eventState.name === "soon" ? HoloniightPalette.warning : HoloniightPalette.textSecondary
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                                spacing: 6

                                HnLabel {
                                    rawText: eventRow.title
                                    role: HnTypographyRole.Body
                                    font.bold: true
                                    color: HoloniightPalette.textPrimary
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 12

                                    RowLayout {
                                        spacing: 4
                                        visible: eventRow._duration !== ""

                                        Item {
                                            Layout.preferredWidth: 14
                                            Layout.preferredHeight: 14

                                            Image {
                                                id: durIcon
                                                anchors.fill: parent
                                                source: "image://icon/preferences-system-time-symbolic"
                                                fillMode: Image.PreserveAspectFit
                                                visible: false
                                            }

                                            MultiEffect {
                                                anchors.fill: parent
                                                source: durIcon
                                                colorization: 1.0
                                                colorizationColor: HoloniightPalette.textSecondary
                                            }
                                        }

                                        HnLabel {
                                            rawText: eventRow._duration
                                            role: HnTypographyRole.Caption
                                            color: HoloniightPalette.textMuted
                                        }
                                    }

                                    RowLayout {
                                        spacing: 4
                                        visible: eventRow.location !== ""
                                        Layout.fillWidth: true

                                        Item {
                                            Layout.preferredWidth: 14
                                            Layout.preferredHeight: 14

                                            Image {
                                                id: locIcon
                                                anchors.fill: parent
                                                source: "image://icon/" + eventRow._locationIcon
                                                fillMode: Image.PreserveAspectFit
                                                visible: false
                                            }

                                            MultiEffect {
                                                anchors.fill: parent
                                                source: locIcon
                                                colorization: 1.0
                                                colorizationColor: HoloniightPalette.textSecondary
                                            }
                                        }

                                        HnLabel {
                                            rawText: eventRow.location
                                            role: HnTypographyRole.Caption
                                            color: HoloniightPalette.textMuted
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        id: progressTrack
                        visible: eventRow.eventState.name === "active" && !eventRow.isAllDay
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: 4
                        color: HoloniightPalette.borderPassive

                        Rectangle {
                            id: progressBar
                            width: parent.width * eventRow.eventState.progress
                            height: parent.height
                            color: eventRow.marker
                        }
                    }
                }
            }
        }
    }
}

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

    property date now: new Date()
    readonly property bool hasEvents: activeRepeater.count > 0 || eventRepeater.count > 0

    Timer {
        interval: activeRepeater.count ? 1000 : 30000
        repeat: true
        triggeredOnStart: true
        running: root.visible && root.hasEvents
        onTriggered: root.now = new Date()
    }

    onVisibleChanged: {
        if (visible) {
            now = new Date()
            CalendarService.notifySidebarOpened()
        }
    }
    Component.onCompleted: if (visible) CalendarService.notifySidebarOpened()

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

    function countdown(milliseconds: real): string {
        if (milliseconds < 60000) return qsTr("Ending soon")
        const total = Math.floor(milliseconds / 60000)
        if (total < 60) return qsTr("Ends in %1 min").arg(total)
        const hours = Math.floor(total / 60)
        const minutes = total % 60
        return minutes ? qsTr("Ends in %1h %2m").arg(hours).arg(minutes) : qsTr("Ends in %1h").arg(hours)
    }

    function upcomingText(start: date, end: date, allDay: bool): string {
        const today = new Date(now.getFullYear(), now.getMonth(), now.getDate())
        if (allDay) {
            const first = allDayLocalDate(start)
            const last = end > start ? allDayLocalDate(end) : new Date(first.getFullYear(), first.getMonth(), first.getDate() + 1)
            return formatAllDaySecondary(first, last, today)
        }
        const minutes = Math.ceil((start - now) / 60000)
        if (minutes <= 15 || start.toDateString() === today.toDateString())
            return minutes < 60 ? qsTr("In %1 min").arg(Math.max(1, minutes)) : qsTr("In %1 h").arg(Math.floor(minutes / 60))
        const tomorrow = new Date(today.getFullYear(), today.getMonth(), today.getDate() + 1)
        return start.toDateString() === tomorrow.toDateString() ? qsTr("Tomorrow") : Qt.formatDate(start, "d MMM")
    }

    HnLabel {
        objectName: "inProgressHeading"
        Layout.fillWidth: true
        visible: activeRepeater.count > 0
        rawText: qsTr("In progress")
        role: HnTypographyRole.Subheading
    }

    Repeater {
        id: activeRepeater
        model: CalendarService.activeEvents
        onCountChanged: root.now = new Date()
        delegate: EventCard { ongoing: true }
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
                 CalendarService.upcomingEvents !== null && !root.hasEvents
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
            rawText: root.hasEvents ? qsTr("No connection — showing cached events") : qsTr("No connection")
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
        visible: !root.hasEvents && CalendarService.upcomingState === CalendarService.Ready

        HnLabel {
            id: emptyLabel
            anchors.centerIn: parent
            rawText: qsTr("No upcoming events")
            role: HnTypographyRole.Caption
            color: HoloniightPalette.textSecondary
        }
    }

    Repeater {
        id: eventRepeater
        model: CalendarService.upcomingEvents
        onCountChanged: root.now = new Date()
        delegate: EventCard { ongoing: false }
    }

    component EventCard: Item {
        id: eventRow

        required property bool ongoing
        objectName: (ongoing ? "activeCard-" : "futureCard-") + index
        required property date startTime
        required property date endTime
        required property bool isAllDay
        required property string title
        required property string calendarColor
        readonly property color marker: CalendarService.indicatorColor(calendarColor, HoloniightPalette.surface.toString())
        required property string location
        required property int index

        Layout.fillWidth: true
        visible: ongoing || !root.compact || index < 3
        implicitHeight: visible ? cardColumn.implicitHeight + 24 : 0

        readonly property real progress: ongoing && endTime > startTime
            ? Math.max(0, Math.min(1, (root.now - startTime) / (endTime - startTime))) : 0
        readonly property bool soon: !ongoing && !isAllDay && startTime - root.now <= 900000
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

                        HnLabel {
                            rawText: eventRow.ongoing ? root.countdown(eventRow.endTime - root.now)
                                                     : root.upcomingText(eventRow.startTime, eventRow.endTime, eventRow.isAllDay)
                            role: HnTypographyRole.Caption
                            font.bold: eventRow.ongoing || eventRow.index === 0
                            color: eventRow.soon ? HoloniightPalette.warning : HoloniightPalette.textSecondary
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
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
                                        source: eventRow._locationIcon ? "image://icon/" + eventRow._locationIcon : ""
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
                visible: eventRow.ongoing
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 4
                color: HoloniightPalette.borderPassive

                Rectangle {
                    id: progressBar
                    width: parent.width * eventRow.progress
                    height: parent.height
                    color: eventRow.marker
                }
            }
        }
    }
}

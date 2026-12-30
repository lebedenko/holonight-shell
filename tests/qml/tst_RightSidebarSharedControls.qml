import QtQuick
import QtTest
import Holonight.Core
import HolonightShell

TestCase {
    name: "RightSidebarSharedControlsQmlTests"
    width: 420
    height: 640
    when: windowShown
    visible: true

    Component {
        id: tabComponent

        SidebarTabButton {
            width: 220
            label: "Notifications"
            iconName: "notifications"
            isActive: true
            badgeCount: 3
        }
    }

    Component {
        id: brightnessComponent

        BrightnessSlider {
            width: 320
        }
    }

    Component {
        id: defaultAppComponent

        DefaultAppRow {
            width: 320
            label: "Text Editor"
            mimeTypesForFilter: ["text/plain"]
            currentDefault: "selected.desktop"
        }
    }

    function test_tab_preserves_contract_and_routes_activation() {
        const tab = createTemporaryObject(tabComponent, this)
        verify(tab)
        compare(tab.objectName, "sidebarNavigationDelegate")
        compare(tab.label, "Notifications")
        compare(tab.badgeCount, 3)
        verify(tab.selected)
        compare(tab.iconColor, HoloniightPalette.selectionIndicator)

        tab.forceActiveFocus(Qt.TabFocusReason)
        compare(tab.background.border.color, HoloniightPalette.borderFocus)
        compare(tab.background.border.width, HnMetrics.focusBorderWidth)
        compare(tab.iconColor, HoloniightPalette.selectionIndicator)
        tab.isActive = false
        compare(tab.background.border.color, HoloniightPalette.borderFocus)
        compare(tab.iconColor, HoloniightPalette.textSecondary)

        const spy = signalSpy.createObject(tab, { target: tab, signalName: "clicked" })
        verify(spy)
        tab.clicked()
        compare(spy.count, 1)
    }

    Component {
        id: calendarComponent
        SidebarCalendarGrid { width: 380 }
    }

    Component { id: calendarTab; SidebarCalendar { width: 380 } }
    Component { id: overviewTab; SidebarOverview { width: 380 } }

    function cleanup() {
        NotificationService.clearHistory()
        CalendarService.setCards(0, 0)
        CalendarService.calendarEvents = []
        CalendarService.hasCalendars = false
        CalendarService.upcomingState = CalendarService.Ready
    }

    function test_calendarHeader() {
        const grid = createTemporaryObject(calendarComponent, this)
        const previous = findChild(grid, "previousMonth")
        const month = findChild(grid, "displayedMonth")
        const next = findChild(grid, "nextMonth")
        const today = findChild(grid, "selectToday")
        tryVerify(() => previous.x < month.x && month.x < next.x && next.x < today.x)
        compare(previous.icon.name, "chevron-left")
        compare(next.icon.name, "chevron-right")
        compare(month.horizontalAlignment, Text.AlignHCenter)
        previous.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Tab)
        verify(next.activeFocus)
        compare(today.x + today.width, grid.width)
        verify(!today.enabled)
        compare(today.contentItem.color, HoloniightPalette.textDisabled)
        const current = grid.dateKey(grid.month)
        mouseClick(previous)
        verify(grid.dateKey(grid.month) !== current)
        verify(today.enabled)
        compare(today.contentItem.color, HoloniightPalette.primary)
        next.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Tab)
        verify(today.activeFocus)
        mouseClick(next)
        compare(grid.dateKey(grid.month), current)
        mouseClick(next)
        mouseClick(today)
        compare(grid.dateKey(grid.month), current)
        compare(grid.selectedDate, grid.dateKey(new Date()))
        verify(!today.enabled)
    }

    function test_calendarWeekCounts() {
        const grid = createTemporaryObject(calendarComponent, this)
        // February 2021 fits in four weeks. January 2027 ends on a Sunday.
        compare(grid.buildDayModel(2021, 1, "Mon").length, 35)
        compare(grid.buildDayModel(2027, 0, "Mon").length, 35)
        compare(grid.buildDayModel(2027, 0, "Sun").length, 42)
    }

    function test_calendarSquareDays_data() {
        return [
            {tag: "five weeks", month: 11, rows: 5},
            {tag: "six weeks", month: 7, rows: 6}
        ]
    }

    function test_calendarSquareDays(data) {
        const grid = createTemporaryObject(calendarComponent, this)
        grid.month = new Date(2026, data.month, 1)
        compare(grid.dayModel.length, data.rows * 7)
        const first = findChild(grid, "sidebarDay-0")
        for (const width of [315, 380]) {
            grid.width = width
            tryCompare(first.parent, "width", width)
            tryVerify(() => Math.abs(first.parent.height - data.rows * width / 7) < 1)
            for (let i = 0; i < grid.dayModel.length; ++i) {
                const day = findChild(grid, "sidebarDay-" + i)
                compare(day.width, width / 7)
                compare(day.height, day.width)
                compare(day.x, (i % 7) * day.width)
                compare(day.y, Math.floor(i / 7) * day.height)
            }
        }
    }

    function test_calendarSelectedDate_data() {
        return [
            {tag: "December", month: 11, key: "2026-12-14", yearVisible: false},
            {tag: "next year", month: 11, key: "2027-01-01", yearVisible: true},
            {tag: "previous year", month: 12, key: "2026-12-31", yearVisible: true},
            {tag: "January", month: 12, key: "2027-01-01", yearVisible: false},
            {tag: "next month", month: 14, key: "2027-04-01", yearVisible: false}
        ]
    }

    function test_calendarSelectedDate(data) {
        const calendar = createTemporaryObject(calendarTab, this)
        const grid = findChild(calendar, "sidebarCalendarGrid")
        const heading = findChild(calendar, "selectedDateHeading")
        const displayed = new Date(2026, data.month, 1)
        grid.month = displayed
        const index = grid.dayModel.findIndex(day => day.key === data.key)
        verify(index >= 0)
        const button = findChild(grid, "sidebarDay-" + index)
        tryVerify(() => button.width > 0)
        mouseClick(button)
        compare(grid.selectedDate, data.key)
        compare(grid.dateKey(grid.month), grid.dateKey(displayed))
        const date = new Date(button.modelData.year, button.modelData.month, button.modelData.day)
        verify(heading.text.includes(Qt.formatDate(date, "dddd")))
        compare(heading.text.includes(Qt.formatDate(date, "yyyy")), data.yearVisible)
        if (data.yearVisible)
            compare(heading.text, Qt.formatDate(date, Qt.locale().dateFormat(Locale.LongFormat)))
    }

    function test_calendarSeparators() {
        const calendar = createTemporaryObject(calendarTab, this)
        const grid = findChild(calendar, "sidebarCalendarGrid")
        const upcoming = findChild(calendar, "upcomingSeparator")
        verify(findChild(calendar, "calendarGridSeparator").visible)
        verify(!upcoming.visible)
        CalendarService.hasCalendars = true
        verify(upcoming.visible)
        verify(!findChild(calendar, "agendaSeparator-0"))
        const events = ["Design review", "Team sync"].map(title => ({
            firstDate: grid.selectedDate, lastDate: grid.selectedDate, title: title,
            calendarColor: "#112233", isAllDay: true
        }))
        CalendarService.calendarEvents = events
        verify(!findChild(calendar, "agendaSeparator-0").visible)
        verify(findChild(calendar, "agendaSeparator-1").visible)
        CalendarService.calendarEvents = events.slice(0, 1)
        verify(!findChild(calendar, "agendaSeparator-0").visible)
        verify(!findChild(calendar, "agendaSeparator-1"))
    }

    function test_calendarConfigurationTransitions() {
        const calendar = createTemporaryObject(calendarTab, this)
        const overview = createTemporaryObject(overviewTab, this)
        const upcoming = findChild(overview, "sidebarUpcoming")
        const empty = findChild(calendar, "emptyDay")
        verify(!upcoming.visible && !upcoming.enabled && !empty.visible)
        verify(!findChild(calendar, "sidebarUpcoming").visible)
        tryCompare(overview.children[1], "y", 0)
        CalendarService.hasCalendars = true
        verify(upcoming.visible && empty.visible)
        CalendarService.upcomingState = CalendarService.Offline
        verify(!findChild(overview, "upcomingEmpty").visible && !empty.visible)
        CalendarService.hasCalendars = false
        verify(!upcoming.visible && !upcoming.enabled)
        tryCompare(overview.children[1], "y", 0)
    }

    function test_calendarActiveAndFutureCards() {
        CalendarService.hasCalendars = true
        const overview = createTemporaryObject(overviewTab, this)
        const calendar = createTemporaryObject(calendarTab, this)
        const section = findChild(overview, "sidebarUpcoming")
        compare(section.countdown(135 * 60000), "Ends in 2h 15m")
        compare(section.countdown(3600000), "Ends in 1h")
        compare(section.countdown(23 * 60000), "Ends in 23 min")
        compare(section.countdown(59999), "Ending soon")
        verify(findChild(section, "upcomingEmpty").visible)
        CalendarService.setCards(2, 0)
        verify(findChild(section, "inProgressHeading").visible)
        verify(!findChild(section, "upcomingEmpty").visible)
        const second = findChild(section, "activeCard-1")
        verify(second.visible && second.progress > 0 && second.progress < 1)
        const previous = second.progress
        tryVerify(() => second.progress > previous)
        CalendarService.upcomingState = CalendarService.Offline
        CalendarService.setCards(2, 4)
        verify(findChild(section, "activeCard-1").visible)
        verify(findChild(section, "futureCard-2").visible)
        verify(!findChild(section, "futureCard-3").visible)
        verify(findChild(calendar, "futureCard-3").visible)
        CalendarService.setCards(0, 1)
        verify(!findChild(section, "inProgressHeading").visible)
    }

    function test_calendarFocusPreservesTodayAndEvents() {
        const grid = createTemporaryObject(calendarComponent, this)
        const days = grid.dayModel.map((day, index) => findChild(grid, "sidebarDay-" + index))
        const today = days.find(day => day.modelData.isToday)
        const other = days.find(day => !day.modelData.isToday && day.modelData.isCurrentMonth)
        CalendarService.calendarEvents = [{firstDate: grid.selectedDate, lastDate: grid.selectedDate}]
        verify(today.contentItem.font.bold)
        const marker = findChild(today, "eventMarker")
        verify(marker.visible)
        tryCompare(marker, "height", 6)
        compare(marker.anchors.bottomMargin, 5)
        CalendarService.calendarEvents = ["#112233", "#112233", "#334455", "#556677", "#778899"].map(
            color => ({firstDate: grid.selectedDate, lastDate: grid.selectedDate, calendarColor: color}))
        compare(grid.dayColors(grid.selectedDate).length, 3)
        compare(grid.agenda.length, 5)
        other.forceActiveFocus(Qt.TabFocusReason)
        compare(other.background.border.color, HoloniightPalette.borderFocus)
        verify(today.selected && !other.selected)
        compare(today.background.color, HoloniightPalette.surfaceSelected)
        keyClick(Qt.Key_Space)
        verify(other.selected && !today.selected)
        verify(today.contentItem.font.bold && findChild(today, "eventMarker").visible)
        compare(grid.agenda.length, 0)
    }

    function test_tab_svg_artwork_and_fallback() {
        const tab = createTemporaryObject(tabComponent, this)
        verify(tab)
        const fallback = findChild(tab, "sidebarTabFallback")
        tab.iconName = "overview"
        verify(fallback.visible)

        tab.iconSource = Qt.resolvedUrl("fixtures/sidebar-tools.svg")
        const artwork = findChild(tab, "sidebarTabArtwork")
        verify(artwork)
        compare(artwork.size, 24)
        verify(!artwork.hasError)
        verify(!fallback.visible)
        const pixel = () => {
            const image = controlsEvidence.captureItem(artwork)
            return image.pixel(Math.floor(image.width / 2), Math.floor(image.height / 2))
        }
        tryVerify(() => Qt.colorEqual(pixel(), HoloniightPalette.selectionIndicator))
        compare(artwork.width, 24)

        tab.forceActiveFocus(Qt.TabFocusReason)
        compare(tab.background.border.color, HoloniightPalette.borderFocus)
        compare(tab.background.border.width, HnMetrics.focusBorderWidth)
        compare(tab.iconColor, HoloniightPalette.selectionIndicator)
        tab.isActive = false
        compare(tab.background.border.color, HoloniightPalette.borderFocus)
        tryVerify(() => Qt.colorEqual(pixel(), HoloniightPalette.textSecondary))

        tab.iconSource = "qrc:/missing-sidebar-artwork.svg"
        tryCompare(artwork, "hasError", true)
        verify(fallback.visible)
    }

    function test_notification_tab_and_footer() {
        const tab = createTemporaryObject(tabComponent, this)
        const bell = findChild(tab, "sidebarTabArtwork")
        compare(bell.name, "notifications-normal")
        tryCompare(bell, "resolvedName", "notifications-normal")
        verify(!findChild(tab, "sidebarTabFallback").visible)
        verify(findChild(tab, "sidebarUnreadDot").visible)
        compare(tab.Accessible.name, "Notifications, 3 unread")
        tab.badgeCount = 0
        verify(!findChild(tab, "sidebarUnreadDot").visible)
        compare(tab.Accessible.name, "Notifications")

        const sidebar = createTemporaryObject(sidebarComponent, this)
        const gear = findChild(sidebar, "sidebarNotificationSettings")
        verify(!gear.visible)
        sidebar.selectTab("notifications")
        verify(gear.visible)
        const footer = findChild(sidebar, "sidebarFooter")
        const buttons = ["Screenshot", "Settings", "Session"].map(
            name => findChild(footer, "sidebar" + name + "Button"))
        for (const width of [420, 280]) {
            sidebar.width = width
            waitForRendering(sidebar)
            for (let i = 0; i < buttons.length; ++i) {
                const button = buttons[i]
                compare(button.width, 40)
                compare(button.height, 40)
                compare(button.mapToItem(footer, 0, 0).x, footer.width - 52 - (2 - i) * 44)
            }
            verify(findChild(sidebar, "sidebarPageTitle").x < gear.x)
        }
        buttons[1].forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Tab)
        verify(buttons[2].activeFocus)
        gear.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Space)
        compare(SettingsNavigationService.lastOpenedPage, "notifications")
        sidebar.selectTab("overview")
        verify(!gear.visible)
    }

    Component {
        id: narrowCard
        SidebarNotificationCard { width: 240 }
    }

    function test_narrow_notification_preview() {
        const card = createTemporaryObject(narrowCard, this, { notification: {
            appName: "Long application name".repeat(5), appIcon: "nonexistent-holonight-sidebar-icon",
            latestSummary: "Long summary".repeat(10), latestTimestampMs: Date.now(),
            latestBody: "Long body".repeat(10) + "\nNext line"
        } })
        verify(card)
        const summary = findChild(card, "notificationSummary")
        const body = findChild(card, "notificationBody")
        tryVerify(() => summary.truncated && body.truncated)
        compare(body.lineCount, 2)
        compare(summary.width, body.width)
        verify(body.mapToItem(card, body.width, body.height).x <= card.width - card.padding)
    }

    function findChildren(item, name) {
        let matches = []
        for (const child of item.children) {
            if (child.objectName === name)
                matches.push(child)
            matches = matches.concat(findChildren(child, name))
        }
        return matches
    }

    Component {
        id: historyTab
        SidebarNotifications { width: 400; height: 460 }
    }

    function historyGroup(app, today, ids) {
        const members = ids.map((id, index) => ({
            historyId: id, latestSummary: "Message " + id, latestBody: "Body " + id,
            latestTimestampMs: new Date(2026, 0, today ? 5 : 4 - index, 21, 16).getTime()
        }))
        return Object.assign({ appName: app, today, members, totalCount: ids.length }, members[0])
    }

    function test_history_dates() {
        const card = createTemporaryObject(narrowCard, this, {
            notification: historyGroup("Mail", false, ["1", "2", "3"]),
            dismissible: true, expanded: true, referenceDate: new Date(2026, 0, 5)
        })
        const row = findChild(card, "notificationRow")
        const locale = Qt.locale("en_US")
        const now = new Date(2026, 0, 5)
        const time = new Date(2026, 0, 5, 21, 16).toLocaleTimeString(locale, Locale.ShortFormat)
        for (const [day, prefix] of [[5, ""], [4, "Yesterday, "], [3, "Saturday, "],
                                     [0, "Wednesday, "], [-2, "Dec 29, 2025, "]])
            compare(row.timestampText(new Date(2026, 0, day, 21, 16), now, locale), prefix + time)
        compare(row.timestampText(now, new Date(2026, 0, 12), locale),
                "Jan 5, " + now.toLocaleTimeString(locale, Locale.ShortFormat))
        compare(row.timestampText(new Date(2026, 2, 29, 23), new Date(2026, 2, 30), locale),
                "Yesterday, " + new Date(2026, 2, 29, 23).toLocaleTimeString(locale, Locale.ShortFormat))
        compare(row.calendarDay(new Date(2026, 9, 26)) - row.calendarDay(new Date(2026, 9, 25)), 1)
        const german = Qt.locale("de_DE")
        compare(row.timestampText(new Date(2025, 11, 15, 21, 16), now, german),
                new Date(2025, 11, 15).toLocaleDateString(german, "d. MMM yyyy") + ", 21:16")
        const spanish = Qt.locale("es_ES")
        compare(row.timestampText(now, new Date(2026, 0, 12), spanish),
                now.toLocaleDateString(spanish, "d 'de' MMM") + ", " + now.toLocaleTimeString(spanish, Locale.ShortFormat))
        const stamps = findChildren(card, "notificationTimestamp")
        compare(stamps.length, 3)
        verify(stamps[0].rawText.startsWith("Yesterday"))
        verify(stamps[1].rawText.startsWith(new Date(2026, 0, 3).toLocaleDateString(Qt.locale(), "dddd")))
        card.referenceDate = new Date(2026, 0, 4)
        compare(stamps[0].rawText, new Date(2026, 0, 4, 21, 16).toLocaleTimeString(Qt.locale(), Locale.ShortFormat))
    }

    function test_history_refresh_and_keyboard_removal() {
        const groups = [0, 1, 2, 3, 4].map(i => historyGroup("App " + i, true, [i + "a", i + "b", i + "c"]))
        NotificationService.setHistoryGroups(groups)
        const tab = createTemporaryObject(historyTab, this)
        const scroll = findChild(tab, "notificationScroll")
        const cards = findChildren(tab, "sidebarNotificationCard")
        cards[0].expanded = true
        cards[2].expanded = true
        tryVerify(() => scroll.contentHeight > scroll.availableHeight + 100)
        scroll.contentItem.contentY = 100
        NotificationService.setHistoryGroups([groups[1], groups[0], ...groups.slice(2)])
        waitForRendering(tab)
        compare(scroll.contentItem.contentY, 100)
        verify(cards[0].expanded && cards[2].expanded)
        compare(cards[0].notification.appName, "App 0")
        cards[0].focusRow(1)
        keyClick(Qt.Key_Space)
        tryVerify(() => cards[0].notification.totalCount === 2)
        compare(cards[0].notification.members[1].historyId, "0c")
        tryVerify(() => findChildren(cards[0], "notificationDismiss")[1].visualFocus)
        verify(cards[2].expanded)
        const offscreen = findChild(cards[4], "notificationDismiss")
        cards[4].focusRow(0)
        tryVerify(() => offscreen.visualFocus && offscreen.mapToItem(scroll, 0, offscreen.height).y <= scroll.height)
        tab.referenceDate = new Date(2025, 11, 31, 23, 59)
        tab.checkDate(new Date(2026, 0, 1))
        compare(tab.referenceDate.getFullYear(), 2026)
        tab.visible = false
        tab.visible = true
        compare(tab.referenceDate.toDateString(), new Date().toDateString())
    }

    function test_history_selective_removal() {
        failOnWarning(/.*Binding loop detected.*/)
        NotificationService.setHistoryGroups([
            historyGroup("Mail", true, ["1", "2", "3"]),
            historyGroup("Chat", true, ["4", "5"]),
            historyGroup("Mail", false, ["6", "7"])
        ])
        const tab = createTemporaryObject(historyTab, this, { animate: false })
        tab.referenceDate = new Date(2026, 0, 5)
        const cards = findChildren(tab, "sidebarNotificationCard")
        compare(cards.length, 3)
        const mail = cards[0]
        const chat = cards[1]
        const clear = findChild(mail, "notificationDismiss")
        const stamp = findChild(mail, "notificationTimestamp")
        waitForRendering(tab)
        mouseMove(tab, 1, 1)
        verify(!clear.visible)
        const x = stamp.mapToItem(tab, 0, 0).x
        mouseMove(mail, 2, 2)
        tryCompare(clear, "visible", true)
        compare(clear.Accessible.name, "Clear 3 notifications")
        compare(stamp.mapToItem(tab, 0, 0).x, x)
        mouseMove(tab, 1, 1)
        const toolbar = findChild(tab, "sidebarClearHistory")
        toolbar.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Tab)
        tryVerify(() => clear.visualFocus && clear.visible)
        findChild(mail, "notificationDisclosure").clicked()
        findChild(chat, "notificationDisclosure").clicked()
        tryVerify(() => findChild(mail, "notificationClearGroup").visible)
        compare(clear.Accessible.name, "Clear notification")
        waitForRendering(mail)
        keyClick(Qt.Key_Space)
        tryVerify(() => mail.notification.totalCount === 2)
        compare(mail.notification.latestSummary, "Message 2")
        verify(mail.expanded && chat.expanded)
        compare(findChild(tab, "todayTotal").rawText, "4")
        tryVerify(() => clear.visualFocus)
        const last = findChildren(mail, "notificationDismiss")[1]
        mouseMove(findChildren(mail, "notificationRow")[1], 2, 2)
        tryVerify(() => last.visible)
        mouseClick(last)
        tryVerify(() => !mail.expanded && mail.notification.totalCount === 1)
        verify(chat.expanded)
        findChild(chat, "notificationClearGroup").clicked()
        tryCompare(findChild(tab, "todayTotal"), "rawText", "1")
        const earlier = cards[2]
        waitForRendering(tab)
        mouseMove(earlier, 2, 2)
        const groupClear = findChild(earlier, "notificationDismiss")
        tryVerify(() => groupClear.visible)
        mouseClick(groupClear)
        tryVerify(() => !findChild(tab, "earlierTotal").visible)
        compare(NotificationService.historyByDay().length, 1)
        mail.focusRow(0)
        keyClick(Qt.Key_Space)
        tryVerify(() => !findChild(tab, "notificationScroll").visible)
        tryVerify(() => findChild(tab, "historyDnd").visualFocus)
    }

    function test_clear_updates_history_and_overview() {
        failOnWarning(/.*Binding loop detected.*/)
        const sidebar = createTemporaryObject(sidebarComponent, this)
        verify(sidebar)
        const now = Date.now()
        const latest = { appName: "Ghostty", appIcon: "", latestSummary: "Build finished",
                         latestBody: "One\nTwo\nThree", latestTimestampMs: now }
        const previous = Object.assign({}, latest, { latestSummary: "Build started", latestBody: "",
                                                    latestTimestampMs: now - 1 })
        const mail = { appName: "Mail", latestSummary: "Inbox", latestTimestampMs: now - 2 }
        const earlier = Object.assign({}, mail, { latestTimestampMs: now - 86400000 })
        NotificationService.setHistoryGroups([
            Object.assign({}, latest, { today: true, totalCount: 2, members: [latest, previous] }),
            Object.assign({}, mail, { today: true, totalCount: 1 }),
            Object.assign({}, earlier, { today: false, totalCount: 1 })
        ])
        tryVerify(() => !!findChild(sidebar, "sidebarRecentNotifications"))
        const overview = findChild(sidebar, "sidebarRecentNotifications")
        verify(overview)
        NotificationService.setRecentHistory([latest, previous, mail, earlier])
        tryVerify(() => overview.entries.length === 3)
        const cards = findChildren(overview, "sidebarNotificationCard")
        compare(cards.length, 3)
        compare(cards[0].notification.latestSummary, "Build finished")
        compare(cards[1].notification.latestSummary, "Build started")
        compare(cards[2].notification.appName, "Mail")
        for (const card of cards) {
            verify(!findChild(card, "notificationDisclosure").visible)
            verify(!findChild(card, "notificationDismiss").visible)
        }
        compare(findChild(cards[0], "notificationBody").text, "One\nTwo…")
        verify(!findChild(cards[1], "notificationBody").visible)

        sidebar.selectTab("notifications")
        tryVerify(() => !!findChild(sidebar, "sidebarClearHistory"))
        const scroll = findChild(sidebar, "notificationScroll")
        compare(findChild(scroll, "todayTotal").rawText, "3")
        compare(findChild(scroll, "earlierTotal").rawText, "1")
        const groups = findChildren(scroll, "sidebarNotificationCard")
        compare(groups.length, 3)
        const group = groups[0]
        const button = findChild(group, "notificationDisclosure")
        tryVerify(() => button.visible)
        waitForRendering(button)
        const collapsed = group.height
        button.forceActiveFocus(Qt.TabFocusReason)
        verify(button.visualFocus)
        keyClick(Qt.Key_Space)
        tryVerify(() => group.height > collapsed)
        compare(findChildren(group, "notificationSummary")[1].rawText, "Build started")
        compare(findChildren(scroll, "sidebarNotificationCard").length, 3)
        tryVerify(() => scroll.contentHeight > scroll.availableHeight)
        scroll.contentItem.contentY = scroll.contentHeight - scroll.availableHeight
        verify(scroll.contentItem.contentY > 0)
        scroll.contentItem.contentY = 0
        keyClick(Qt.Key_Space)
        tryCompare(group, "height", collapsed)
        tryCompare(group, "expanded", false)

        const clear = findChild(sidebar, "sidebarClearHistory")
        verify(clear)
        verify(clear.enabled)
        verify(clear.mapToItem(sidebar, 0, 0).x > sidebar.width / 2)
        const toolbarY = clear.mapToItem(sidebar, 0, 0).y
        clear.clicked()
        tryCompare(clear, "enabled", false)
        verify(!scroll.visible)
        waitForPolish(sidebar)
        compare(clear.mapToItem(sidebar, 0, 0).y, toolbarY)

        sidebar.selectTab("overview")
        tryVerify(() => findChild(sidebar, "sidebarRecentNotifications")?.entries.length === 0)
    }

    Component {
        id: sidebarComponent
        RightSidebar {
            barMonitorName: "DP-1"
            active: true
            width: 420
            height: 640
        }
    }

    function test_close_cancels_pending_page_and_retains_ready_page_for_slide_out() {
        failOnWarning(/.*Binding loop detected.*/)
        const sidebar = createTemporaryObject(sidebarComponent, this)
        verify(sidebar)
        sidebar.selectTab("notifications")
        sidebar.active = false
        tryCompare(sidebar, "slide", 1)
        verify(!findChild(sidebar, "sidebarClearHistory"))

        sidebar.active = true
        tryCompare(sidebar, "slide", 0)
        tryVerify(() => !!findChild(sidebar, "sidebarClearHistory"))
        const clear = findChild(sidebar, "sidebarClearHistory")
        sidebar.active = false
        compare(findChild(sidebar, "sidebarClearHistory"), clear)
        tryCompare(sidebar, "slide", 1)
        tryVerify(() => !findChild(sidebar, "sidebarClearHistory"))
    }

    function test_brightness_preserves_throttled_control() {
        const brightness = createTemporaryObject(brightnessComponent, this)
        verify(brightness)
        compare(brightness.objectName, "brightnessSettingsRow")
        verify(brightness.stacked)
        verify(findChild(brightness, "brightnessControl"))
        verify(findChild(brightness, "writeThrottle"))
    }

    function test_default_app_syncs_after_shared_combo_loader_is_ready() {
        const row = createTemporaryObject(defaultAppComponent, this)
        verify(row)
        const combo = findChild(row, "defaultAppCombo")
        verify(combo)
        tryCompare(combo, "currentIndex", 1)
        compare(combo.displayText, "Selected Candidate")
        compare(combo.currentIconSource, "image://icon/selected-candidate-icon")

        row.currentDefault = "first.desktop"
        compare(combo.currentIndex, 0)
        compare(combo.displayText, "First Candidate")
        compare(combo.currentIconSource, "image://icon/first-candidate-icon")

        row.currentDefault = "missing.desktop"
        compare(combo.currentIndex, -1)
        compare(combo.displayText, "Current app unavailable")
        compare(combo.currentIconSource, "")
    }

    function test_resources_navigation_layout_and_demand() {
        failOnWarning(/.*Binding loop detected.*/)
        ShellRuntime.setResourcesPinned(false)
        const sidebar = createTemporaryObject(sidebarComponent, this)
        verify(sidebar)
        sidebar.width = 460
        const rail = findChild(sidebar, "sidebarRail")
        const more = findChild(rail, "sidebarMore")
        const samples = signalSpy.createObject(sidebar, {target: ResourceMonitorService, signalName: "sampled"})

        more.clicked()
        const menuEntry = findChild(sidebar.Window.window.contentItem, "sidebarMorePage-resources")
        verify(menuEntry)
        menuEntry.clicked()
        tryVerify(() => !!findChild(sidebar, "sidebarResources"))
        const page = findChild(sidebar, "sidebarResources")
        verify(page)
        compare(samples.count, 1)
        compare(page.metrics.memoryUsed, 1048576)
        compare(page.metrics.cpu, -1)
        compare(page.percentage(page.metrics.cpu), page.unavailable)
        const charts = findChild(page, "resourceCharts")
        compare(charts.columns, 2)
        sidebar.width = 370
        compare(charts.columns, 1)

        tryCompare(sidebar, "slide", 0)
        const disclosure = findChild(page, "resourceCoreDisclosure")
        verify(!page.coresExpanded)
        disclosure.forceActiveFocus()
        keyClick(Qt.Key_Space)
        verify(page.coresExpanded)

        sidebar.selectTab("overview")
        const switched = samples.count
        wait(1100)
        compare(samples.count, switched)
        more.clicked()
        const pin = findChild(sidebar.Window.window.contentItem, "sidebarPin-resources")
        verify(pin)
        pin.clicked()
        compare(rail.pinned[0].id, "resources")
        findChild(rail, "sidebarPinnedPages").itemAt(0).clicked()
        compare(sidebar.page.id, "resources")
        sidebar.selectTab("overview")
        sidebar.height = 280
        compare(rail.pinned.length, 0)
        more.clicked()
        const overflow = findChild(sidebar.Window.window.contentItem, "sidebarMorePage-resources")
        verify(overflow.visible)
        overflow.clicked()
        compare(sidebar.page.id, "resources")
        sidebar.height = 640
        compare(rail.pinned[0].id, "resources")
        ShellRuntime.setResourcesPinned(false)

        sidebar.selectTab("resources")
        tryVerify(() => !!findChild(sidebar, "sidebarResources"))
        verify(!findChild(sidebar, "sidebarResources").coresExpanded)
        sidebar.active = false
        const closed = samples.count
        wait(1100)
        compare(samples.count, closed)
        sidebar.active = true
        compare(samples.count, closed + 1)
        verify(ResourceMonitorService.history[ResourceMonitorService.history.length - 1].gap)
    }

    Component {
        id: signalSpy

        SignalSpy {}
    }
}

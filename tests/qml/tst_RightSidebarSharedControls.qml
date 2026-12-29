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
        id: notificationsComponent

        SidebarNotifications {
            width: 380
            height: 640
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
        CalendarService.setCards(0, 0)
        CalendarService.calendarEvents = []
        CalendarService.hasCalendars = false
        CalendarService.upcomingState = CalendarService.Ready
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
        compare(days.length, 42)
        const today = days.find(day => day.modelData.isToday)
        const other = days.find(day => !day.modelData.isToday && day.modelData.isCurrentMonth)
        CalendarService.calendarEvents = [{firstDate: grid.selectedDate, lastDate: grid.selectedDate}]
        verify(today.contentItem.font.bold)
        verify(findChild(today, "eventMarker").visible)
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

    function test_notification_rules_use_shared_rows_and_combos() {
        const notifications = createTemporaryObject(notificationsComponent, this)
        verify(notifications)
        notifications.showRules = true
        tryVerify(function() {
            return findChild(notifications, "notificationRuleRow") !== null
        })
        verify(findChild(notifications, "notificationRuleEnabled"))
        verify(findChild(notifications, "notificationUrgencyCombo"))
        verify(findChild(notifications, "notificationEmptyState"))
    }

    function test_clear_updates_history_and_overview() {
        failOnWarning(/.*Binding loop detected.*/)
        const sidebar = createTemporaryObject(sidebarComponent, this)
        verify(sidebar)
        NotificationService.setHistoryGroups([{
            appName: "Test Mail", latestSummary: "Message received",
            appIcon: "nonexistent-holonight-sidebar-icon",
            latestTimestampMs: Date.now(), today: true, totalCount: 1
        }])
        tryVerify(() => !!findChild(sidebar, "sidebarRecentNotifications"))
        const overview = findChild(sidebar, "sidebarRecentNotifications")
        verify(overview)
        compare(overview.groups.length, 1)

        sidebar.selectTab("notifications")
        tryVerify(() => !!findChild(sidebar, "sidebarClearHistory"))
        const clear = findChild(sidebar, "sidebarClearHistory")
        verify(clear)
        verify(clear.enabled)
        clear.clicked()
        tryCompare(clear, "enabled", false)

        sidebar.selectTab("overview")
        tryVerify(() => findChild(sidebar, "sidebarRecentNotifications")?.groups.length === 0)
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

import QtQuick
import QtTest
import Holonight.Core

import HolonightShell

TestCase {
    name: "ComponentInstantiationTests"

    Component {
        id: launcherSearchFieldComponent

        LauncherSearchField {
            width: 720
            height: 62
        }
    }

    Component {
        id: sidebarTabBarComponent

        SidebarTabBar {
            currentTab: 2
            width: 56
            height: 420
        }
    }

    Component {
        id: sidebarCalendarComponent

        SidebarCalendarGrid {
            width: 380
        }
    }

    Component {
        id: rightSidebarComponent

        RightSidebar {
            barMonitorName: "DP-1"
            active: false
            width: 464
            height: 0
        }
    }

    Component {
        id: keyboardStatusPopupComponent

        StatusPopup {
            popupId: "keyboard-layout"
            width: 420
            height: 260
        }
    }

    Component {
        id: wifiPasswordDialogComponent

        WifiPasswordDialog {}
    }

    Component {
        id: toastActionBarComponent

        ToastActionBar {
            notifId: 42
            width: 300
            accentColor: HoloniightPalette.accentCyan
            actions: [
                { "key": "reply", "label": "Reply" },
                { "key": "ignore", "label": "Ignore" }
            ]
        }
    }

    Component {
        id: timeToEventWidgetComponent

        WidgetSurface {
            widgetType: "time-to-event"
            barMonitorName: "DP-1"
            titleText: "Launch Event"
            remainingText: "02:14:05"
            deadlineLabelText: "June 20, 2026"
        }
    }

    Component {
        id: clockWidgetComponent

        WidgetSurface {
            widgetType: "clock"
            barMonitorName: "DP-1"
            timeText: "12:34"
            secondsText: "56"
            dateText: "Saturday, June 20"
        }
    }

    function test_launcher_search_field_tracks_fake_service_query() {
        LauncherService.setQuery("firefox")

        var searchField = createTemporaryObject(launcherSearchFieldComponent, null)
        verify(searchField !== null, "LauncherSearchField should instantiate with fake launcher service")
        compare(LauncherService.query, "firefox")

        searchField.clearInput()
        compare(LauncherService.query, "")
    }

    function test_sidebar_tab_bar_exposes_stable_tab_metadata() {
        var tabBar = createTemporaryObject(sidebarTabBarComponent, null)
        verify(tabBar !== null, "SidebarTabBar should instantiate")
        compare(tabBar.width, 56)
        compare(tabBar.currentTab, 2)
        verify(tabBar.tabs.length >= 5)
        compare(tabBar.tabs[0].id, "overview")
        compare(tabBar.tabs[2].id, "notifications")
        compare(tabBar.tabs[4].id, "quick-settings")
    }

    function test_sidebar_moves_active_extension_into_more_when_rail_is_short() {
        const tabBar = createTemporaryObject(sidebarTabBarComponent, this, {
            currentTab: ShellRuntime.sidebarTabIndex("sidebar-test")
        })
        verify(tabBar)
        compare(tabBar.pinned.length, 1)
        compare(tabBar.pinned[0].id, "sidebar-test")
        verify(!tabBar.activeInMore)

        tabBar.height = 200
        compare(tabBar.pinned.length, 0)
        verify(tabBar.activeInMore)
    }

    function test_sidebar_navigates_by_registered_id() {
        const sidebar = createTemporaryObject(rightSidebarComponent, this)
        verify(sidebar)
        sidebar.selectTab("notifications")
        compare(sidebar.currentTab, 2)
        sidebar.selectTab("quick-settings")
        compare(sidebar.currentTab, 4)
        sidebar.selectTab("media")
        compare(sidebar.page.id, "overview")
    }

    function test_calendar_six_week_grid_contains_end_of_month() {
        const calendar = createTemporaryObject(sidebarCalendarComponent, this)
        verify(calendar)
        const days = calendar.buildDayModel(2026, 7, "Mon")
        compare(days.length, 42)
        compare(days[0].key, "2026-07-27")
        compare(days[35].key, "2026-08-31")
        verify(days[35].isCurrentMonth)
    }

    function test_sidebar_keeps_viewport_and_footer_fixed_through_navigation_and_reopen() {
        const sidebar = createTemporaryObject(rightSidebarComponent, this, {width: 1000, height: 900})
        verify(sidebar)
        sidebar.active = true
        const drawer = findChild(sidebar, "sidebarClipContainer")
        const title = findChild(sidebar, "sidebarPageTitle")
        const footer = findChild(sidebar, "sidebarFooter")
        verify(drawer && title && footer)
        // Fuzzy comparison can finish a frame before the exact geometry settles.
        tryVerify(() => sidebar.slide === 0)
        compare(drawer.width, 500)
        compare(drawer.height, 880)
        compare(drawer.x + drawer.width, 990)
        const titleY = title.y
        const footerY = footer.y
        for (const page of ["calendar", "sidebar-test", "notifications", "quick-settings"]) {
            sidebar.selectTab(page)
            compare(sidebar.page.id, page)
            if (page === "sidebar-test") {
                tryVerify(() => findChild(sidebar, "sidebarExtensionFixture") !== null)
                const extension = findChild(sidebar, "sidebarExtensionFixture")
                verify(extension.width <= 404)
                compare(extension.height, 1500)
            }
            compare(drawer.width, 500)
            compare(drawer.height, 880)
            compare(title.y, titleY)
            compare(footer.y, footerY)
        }
        sidebar.active = false
        tryVerify(() => sidebar.slide > 0)
        sidebar.active = true
        tryVerify(() => sidebar.slide === 0)
        sidebar.width = 280
        compare(drawer.width, 260)
        compare(drawer.x, 10)
        compare(footer.y, footerY)
    }

    function test_keyboard_status_popup() {
        var popup = createTemporaryObject(keyboardStatusPopupComponent, null)
        verify(popup !== null, "Keyboard status popup should instantiate")
        compare(popup.popupId, "keyboard-layout")
        compare(popup.displayTitle, "Keyboard Layout")
        verify(popup.contentSource.endsWith("KeyboardLayoutPopupContent.qml"))
        tryVerify(() => !!popup.loadedContent)
        compare(popup.showTitle, false)
        compare(popup.panelLeft, 24)
        compare(popup.panelTop, 15)
        compare(popup.panelRadius, 18)
        compare(popup.panelChamfer, 20)
        popup.height = popup.panelTop + popup.glowPadding + 20
        verify(popup.panelRadius <= popup.panelDrawableHeight / 2)
        verify(popup.panelChamfer <= popup.panelDrawableHeight / 2)
        compare(popup.panelShapeProfile.kind, HnShapeKind.Hybrid)
        compare(popup.panelChamferedCorners, HnCornerMask.TopRight | HnCornerMask.BottomLeft)
        compare(popup.panelFillColor, HoloniightPalette.surfaceRaised)
        compare(popup.panelBorderColor, HoloniightPalette.borderPassive)
        compare(popup.panelBorderWidth, HnMetrics.borderWidth)
    }

    function test_wifi_password_dialog_uses_semantic_popup_frame() {
        const dialog = createTemporaryObject(wifiPasswordDialogComponent, null)
        verify(dialog !== null, "Wi-Fi password dialog should instantiate")
        compare(dialog.background.surfaceRole, HnSurfaceRole.Popup)
        compare(dialog.background.fillColor, HoloniightPalette.surfaceRaised)
        compare(dialog.background.borderColor, HoloniightPalette.borderPassive)
        compare(dialog.background.borderWidth, HnMetrics.borderWidth)
    }

    function test_toast_action_bar_instantiates_actions() {
        var actionBar = createTemporaryObject(toastActionBarComponent, null)
        verify(actionBar !== null, "ToastActionBar should instantiate")
        compare(actionBar.notifId, 42)
        compare(actionBar.actions.length, 2)
        compare(actionBar.actions[0].key, "reply")
        compare(actionBar.actions[1].label, "Ignore")
    }

    function test_widget_surface_time_to_event_properties() {
        var widget = createTemporaryObject(timeToEventWidgetComponent, null)
        verify(widget !== null, "Time-to-event widget surface should instantiate")
        compare(widget.widgetType, "time-to-event")
        compare(widget.barMonitorName, "DP-1")
        compare(widget.titleText, "Launch Event")
        compare(widget.remainingText, "02:14:05")
        compare(widget.deadlineLabelText, "June 20, 2026")
    }

    function test_widget_surface_clock_properties() {
        var widget = createTemporaryObject(clockWidgetComponent, null)
        verify(widget !== null, "Clock widget surface should instantiate")
        compare(widget.widgetType, "clock")
        compare(widget.barMonitorName, "DP-1")
        compare(widget.timeText, "12:34")
        compare(widget.secondsText, "56")
        compare(widget.dateText, "Saturday, June 20")
    }
}

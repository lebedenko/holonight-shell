import QtQuick
import QtTest
import HolonightShell

TestCase {
    id: testCase
    name: "TopbarComposition"
    when: windowShown
    visible: true
    width: 1920
    height: 160

    TopBar {
        id: bar
        width: testCase.width
        height: 64
        barMonitorName: "TEST-1"
    }

    StatusesSection {
        id: statuses
        y: 90
        width: implicitWidth
        barMonitorName: "TEST-1"
    }

    BarFrame {
        id: reference
        x: 500
        y: 90
        width: statuses.width
        height: statuses.height
        leftBottomOffset: statuses.slantCut
    }

    function init() {
        StatusPopupSurface.setActivePopupId("")
        TopbarTestSeed.reset()
        tryVerify(function() { return statuses.width > 200 })
        waitForRendering(bar, 100)
    }

    function sectionBounds() {
        const bounds = []
        // The row's immediate children are the independently sized bar sections.
        const row = bar.children[1]
        for (let section of row.children) {
            if (!section.visible || section.width <= 0)
                continue
            const point = section.mapToItem(bar, 0, 0)
            verify(point.x >= 0, "section starts outside bar: " + section)
            verify(section.mapToItem(bar, section.width, 0).x <= bar.width + 0.01, "section ends outside bar: " + section)
            verify(point.y >= 0 && section.mapToItem(bar, 0, section.height).y <= bar.height + 0.01)
            bounds.push([point.x, point.y, section.width, section.height])
        }
        verify(bounds.length >= 4)
        return JSON.stringify(bounds)
    }

    function test_active_window_joins_statuses_without_taskbar() {
        try {
            CompositorTestSeed.setWindow(true, "TEST-1", "Editor", "example")
            TopbarTestSeed.setWeatherHasData(false)
            bar.disabled = ["player"]
            tryVerify(() => !bar.sections.weather.visible)
            const active = bar.sections.active_window
            const status = bar.sections.statuses
            verify(!bar.sections.taskbar.visible && !bar.sections.spacer.visible)
            verify(active.width > 320)
            compare(active.sectionGeometry.right, -active.slantCut)
            compare(status.sectionGeometry.left, -status.slantCut)
            compare(status.x, active.x + active.width - active.slantCut)
        } finally {
            bar.disabled = []
            CompositorTestSeed.reset()
            TopbarTestSeed.setWeatherHasData(true)
            tryVerify(() => bar.sections.weather.implicitWidth > 0)
        }
    }

    function test_conditional_neighbors() {
        const service = "org.mpris.MediaPlayer2.bar"
        const tray = bar.sections.systemtray
        const player = bar.sections.player
        try {
            TopbarTestSeed.setTrayItem("bar", "Active")
            tryVerify(() => tray.visible && tray.width > 0)
            TopbarTestSeed.setTrayItem("bar", "Passive")
            tryVerify(() => !tray.visible)
            MprisTestSeed.seedPlayer(service, { PlaybackStatus: "Paused", Identity: "Bar test" })
            tryVerify(() => player.visible && player.width > 24)
            compare(player.sectionGeometry.right, bar.sections.weather.sectionGeometry.left)
            bar.disabled = ["player"]
            verify(!player.visible && MprisService.hasActivePlayer)
            bar.disabled = []
            verify(player.visible)
            MprisTestSeed.removePlayer(service)
            tryVerify(() => !player.visible)
        } finally {
            MprisTestSeed.removePlayer(service)
            TopbarTestSeed.clearTray()
            bar.disabled = []
        }
    }

    function test_layout_changes() {
        const original = bar.order.slice()
        try {
            bar.order = original.slice().reverse()
            const clock = bar.sections.clock
            const logo = bar.sections.logo
            compare(clock.x, 0)
            compare(clock.sectionGeometry.left, null)
            compare(logo.sectionGeometry.right, null)
            bar.disabled = ["clock", "active_window", "workspaces", "statuses", "player", "systemtray"]
            TopbarTestSeed.setWeatherHasData(false)
            tryVerify(() => !bar.sections.weather.visible)
            compare(bar.expanding, "spacer")
            compare(logo.sectionGeometry.left, null)
            compare(logo.sectionGeometry.right, null)
            bar.disabled = bar.disabled.concat(["logo"])
            compare(bar.sections.spacer.width, bar.width)
            bar.disabled = []
            compare(bar.expanding, "active_window")
            bar.order = original
            testCase.width = 600
            sectionBounds()
        } finally {
            testCase.width = 1920
            bar.order = original
            bar.disabled = []
            TopbarTestSeed.setWeatherHasData(true)
            tryVerify(() => bar.sections.weather.implicitWidth > 0)
            wait(220)
        }
    }

    function test_settled_sections_remain_inside_bar() {
        // Observe several rendered frames with a constant service state.
        const initial = sectionBounds()
        for (let frame = 0; frame < 4; ++frame) {
            bar.update()
            waitForRendering(bar, 100)
            compare(sectionBounds(), initial)
        }
    }

    function test_status_backgrounds_preserve_frame_at_rest() {
        waitForRendering(statuses, 100)
        waitForRendering(reference, 100)
        const actual = controlsEvidence.captureItem(statuses)
        const expected = controlsEvidence.captureItem(reference)
        compare(actual.width, expected.width)
        compare(actual.height, expected.height)
        const ratio = actual.width / statuses.width
        // Sample the empty left strip of each status control within its feedback
        // rectangle. An opaque resting rectangle would overwrite the gradient.
        const row = statuses.children[1].children[1]
        for (let widget of row.children) {
            if (!widget.visible || widget.width <= 0)
                continue
            const point = widget.mapToItem(statuses, 1, 20)
            const x = Math.floor(point.x * ratio)
            const y = Math.floor(point.y * ratio)
            compare(actual.pixel(x, y), expected.pixel(x, y), "resting fill: " + widget)
        }
        // Compare the complete right edge against the isolated drawing.
        for (let y = 4; y < actual.height - 4; ++y)
            compare(actual.pixel(actual.width - 2, y), expected.pixel(expected.width - 2, y))
    }

    function test_status_order_and_availability() {
        const section = bar.sections.statuses
        const original = section.order.slice()
        const network = section.widgets.network
        try {
            section.order = original.slice().reverse()
            section.disabledStatuses = original.filter(key => !["network", "battery"].includes(key))
            tryCompare(network, "x", 46)
            compare(section.widgets.battery.x, 0)
            mouseClick(network)
            compare(StatusPopupSurface.activePopupId, "network")
            compare(StatusPopupSurface.monitor, bar.barMonitorName)
            compare(StatusPopupSurface.anchorX, Math.round(network.mapToGlobal(0, 0).x))
            compare(StatusPopupSurface.anchorWidth, 44)
            StatusPopupSurface.hide()
            section.disabledStatuses = original
            verify(!section.visible)
            verify(!bar.layout.statuses)
            section.disabledStatuses = original.filter(key => key !== "battery")
            TopbarTestSeed.setBatteryPresent(false)
            tryVerify(() => !section.visible)
            TopbarTestSeed.setBatteryPresent(true)
            tryVerify(() => section.visible && section.widgets.battery.width === 44)
            section.disabledStatuses = []
            compare(section.widgets.network, network)
        } finally {
            section.order = original
            section.disabledStatuses = []
            TopbarTestSeed.reset()
        }
    }

    function test_status_geometry() {
        const row = statuses.children[1].children[1]
        compare(row.children.length, 9)
        let left = 0
        for (const widget of row.children) {
            if (!widget.visible)
                continue
            compare(widget.x, left)
            compare(widget.width, 44)
            compare(widget.height, 44)
            left += widget.width + 2
        }
    }

    function test_active_feedback_returns_to_transparent_resting_fill() {
        const row = statuses.children[1].children[1]
        function feedbackStrip() {
            const image = controlsEvidence.captureItem(statuses)
            const ratio = image.width / statuses.width
            const pixels = []
            // Cover the rasterized left border rather than assuming its stroke
            // lands on one exact pixel at every fractional DPR.
            for (let offset = -1; offset <= 5; ++offset) {
                for (let height = 24; height <= 40; ++height) {
                    const point = row.children[1].mapToItem(statuses, offset, height)
                    pixels.push(String(image.pixel(Math.floor(point.x * ratio), Math.floor(point.y * ratio))))
                }
            }
            return JSON.stringify(pixels)
        }
        const resting = feedbackStrip()
        StatusPopupSurface.setActivePopupId("network")
        tryVerify(function() { return feedbackStrip() !== resting })
        StatusPopupSurface.setActivePopupId("")
        tryVerify(function() { return feedbackStrip() === resting })
    }

}

import QtQuick
import QtTest
import HolonightShell

TestCase {
    id: test
    name: "BarTooltipArea"
    when: windowShown
    visible: true
    width: 460
    height: 120

    Item {
        id: wide
        x: 20
        width: 410
        height: 60
        BarTooltipArea {
            id: activeWindow
            barMonitorName: "TEST-1"
            title: "Active window"
            showDelay: 60
            anchorToPointerX: true
            dismissOnPointerMovement: true
        }
    }

    Item {
        id: compact
        x: 20
        y: 70
        width: 80
        height: 48
        BarTooltipArea {
            id: other
            barMonitorName: "TEST-2"
            title: "Other widget"
            showDelay: 60
        }
    }

    function init() {
        mouseMove(test, 1, 1)
        TooltipSurface.suppressed = false
        TooltipSurface.cancelHovers()
        activeWindow.title = "Active window"
    }

    function test_pointerAnchorAndMovement_data() {
        return [{ tag: "left edge", x: 10, dx: 4 }, { tag: "right edge", x: 400, dx: -4 }]
    }

    function test_pointerAnchorAndMovement(data) {
        mouseMove(wide, data.x, 30)
        tryCompare(TooltipSurface, "tooltipVisible", true)
        const anchor = Math.round(wide.mapToGlobal(data.x, 30).x)
        compare(TooltipSurface.anchorX, anchor)
        compare(TooltipSurface.anchorWidth, 0)

        mouseMove(wide, data.x + data.dx, 30)
        verify(TooltipSurface.tooltipVisible)
        activeWindow.title = "Updated window"
        compare(TooltipSurface.title, "Updated window")
        compare(TooltipSurface.anchorX, anchor)

        // A diagonal motion exceeds the radius although each axis remains within four pixels.
        mouseMove(wide, data.x + data.dx, 31)
        tryCompare(TooltipSurface, "tooltipVisible", false)
        mouseMove(wide, data.x, 30)
        wait(2 * activeWindow.showDelay)
        verify(!TooltipSurface.tooltipVisible)
        mouseMove(test, 1, 1)
        mouseMove(wide, data.x, 30)
        tryCompare(TooltipSurface, "tooltipVisible", true)
    }

    function test_barPressAndSurfaceSuppressionRequireNewHover() {
        mouseMove(wide, 100, 30)
        TooltipSurface.cancelHovers()
        wait(2 * activeWindow.showDelay)
        verify(!TooltipSurface.tooltipVisible)
        mouseMove(test, 1, 1)
        mouseMove(wide, 100, 30)
        tryCompare(TooltipSurface, "tooltipVisible", true)
        TooltipSurface.suppressed = true
        verify(!TooltipSurface.tooltipVisible)
        TooltipSurface.suppressed = false
        wait(2 * activeWindow.showDelay)
        verify(!TooltipSurface.tooltipVisible)
    }

    function test_otherOutputCancellationCannotDismissOrRefreshCurrentOwner() {
        mouseMove(compact, 10, 10)
        tryCompare(TooltipSurface, "tooltipVisible", true)
        compare(TooltipSurface.anchorX, Math.round(compact.mapToGlobal(0, 0).x))
        compare(TooltipSurface.anchorWidth, compact.width)
        TooltipSurface.cancelHovers("TEST-1")
        TooltipSurface.updateFor(activeWindow, "Stale title", "", "", 100, false, 100)
        verify(TooltipSurface.tooltipVisible)
        compare(TooltipSurface.title, "Other widget")
        TooltipSurface.cancelHovers("TEST-2")
        verify(!TooltipSurface.tooltipVisible)
    }
}

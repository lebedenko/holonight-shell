import QtQuick
import QtTest
import HolonightShell

TestCase {
    id: test
    name: "WorkspaceOverview"
    when: windowShown
    visible: true
    width: 950
    height: 760

    Component {
        id: overviewComponent
        WorkspaceOverview { width: test.width; height: test.height }
    }

    SignalSpy {
        id: slotSpy
        target: NumberedTestProvider
        signalName: "slotActivated"
    }

    function cleanup() {
        WindowSurface.hide()
        NumberedTestProvider.eligible = true
        CompositorTestSeed.reset()
        slotSpy.clear()
    }

    function open(membership, numbered) {
        NumberedTestProvider.eligible = numbered
        CompositorTestSeed.seedWorkspaceOverview(membership)
        WindowSurface.toggle("TEST-1")
        const overview = createTemporaryObject(overviewComponent, test)
        verify(overview)
        tryCompare(overview, "activeFocus", true)
        return overview
    }

    function test_numberedSlotsAndKeyboardActivation() {
        const overview = open(true, true)
        compare(overview.workspaces.length, 10)
        compare(overview.selectedWorkspace.name, "1")
        compare(overview.selectedWorkspace.windows[0].rect.width, 0.5)
        compare(overview.selectedWorkspace.windows[1].rect.width, 0)
        keyClick(Qt.Key_L)
        compare(overview.selectedWorkspace.name, "2")
        verify(overview.selectedWorkspace.empty)
        keyClick(Qt.Key_Return)
        compare(slotSpy.count, 1)
        compare(slotSpy.signalArguments[0][0], 2)
        verify(!WindowSurface.visible)
    }

    function test_keyboardRetainsExactIdAndRejectsStaleSelection() {
        const overview = open(true, false)
        keyClick(Qt.Key_Tab)
        compare(overview.windowId, "first")
        CompositorTestSeed.seedWorkspaceOverview(true, true, true)
        compare(overview.windowId, "first")
        CompositorTestSeed.seedWorkspaceOverview(true, false)
        compare(overview.windowId, "")
        keyClick(Qt.Key_Return)
        verify(WindowSurface.visible)
        compare(CompositorTestSeed.activatedWindow(), "")
        keyClick(Qt.Key_Down)
        compare(overview.windowId, "second")
        keyClick(Qt.Key_Return)
        compare(CompositorTestSeed.activatedWindow(), "second")
        verify(!WindowSurface.visible)
    }

    function test_labwcUsesGlobalWindowsWithoutOccupancy() {
        const overview = open(false, false)
        compare(overview.workspaces.length, 1)
        verify(!overview.selectedWorkspace.countKnown)
        verify(!overview.selectedWorkspace.empty)
        compare(overview.selectedWorkspace.windows.length, 0)
        compare(overview.windowRows.length, 2)
        const tile = findChild(overview, "workspaceWindowTile-second")
        verify(tile)
        verify(waitForRendering(tile))
        mouseClick(tile)
        compare(CompositorTestSeed.activatedWindow(), "second")
        verify(!WindowSurface.visible)
    }

    function test_outsideClickAndEscapeDismiss() {
        const overview = open(false, false)
        mouseClick(overview, 1, 1)
        verify(!WindowSurface.visible)
        WindowSurface.toggle("TEST-1")
        keyClick(Qt.Key_Escape)
        verify(!WindowSurface.visible)
    }
}

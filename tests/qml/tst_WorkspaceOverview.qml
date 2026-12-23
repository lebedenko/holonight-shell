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

    function test_adaptive_data() {
        return [[1920,1080], [2560,1440], [3840,2160], [3440,1440], [1080,1920], [1536,864]]
            .map(size => ({tag: size.join("x"), w: size[0], h: size[1]}))
    }

    function test_adaptive(data) {
        const view = open(true, false)
        view.width = data.w
        view.height = data.h
        const panel = findChild(view, "workspaceOverviewPanel")
        compare(panel.width, data.w * 0.85)
        compare(panel.height, data.h * 0.85)
        for (const n of [1, 2, 4, 6, 9, 12]) {
            CompositorTestSeed.moveFixture(false, n)
            wait(10)
            const first = findChild(view, "workspaceCard-1")
            verify(first.width > 0 && first.height > 0)
            if (n === 4 && data.w > data.h)
                compare(first.parent.columns, 2)
        }
    }

    function test_keyHintsFollowNavigation() {
        const view = open(true, false)
        CompositorTestSeed.moveFixture()
        const enter = findChild(view, "workspaceEnterHint")
        const escape = findChild(view, "workspaceEscapeHint")
        const move = findChild(view, "workspaceMoveHint")
        compare(enter.keyGroups[0][0], Qt.Key_Return)
        compare(escape.keyGroups[0][0], Qt.Key_Escape)
        verify(!move.visible)
        keyClick(Qt.Key_Tab)
        verify(move.visible)
        keyClick(Qt.Key_Right)
        compare(enter.description, "Minimize window")
        keyClick(Qt.Key_Right)
        compare(enter.description, "Close window")
        keyClick(Qt.Key_M)
        compare(enter.description, "Move")
        compare(escape.description, "Cancel")
        keyClick(Qt.Key_Escape)
        compare(escape.description, "Close")
        compare(enter.description, "Activate")
    }

    function test_management() {
        const view = open(true, false)
        CompositorTestSeed.moveFixture()
        keyClick(Qt.Key_Tab)
        compare(view.inspected.id, "first")
        const row = findChild(findChild(view, "workspaceWindowList"), "workspaceWindowTile-first")
        verify(waitForRendering(row))
        mouseClick(findChild(row, "toggle-first"))
        compare(CompositorTestSeed.moveRequest(), ["first", String(view.selectedWindow.toggleCommand)])
        keyClick(Qt.Key_Left)
        keyClick(Qt.Key_Return)
        compare(CompositorTestSeed.moveRequest(), ["first", String(view.selectedWindow.closeCommand)])
        compare(CompositorTestSeed.activatedWindow(), "")
        verify(WindowSurface.visible)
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

    function test_emptyLabelPerMonitor() {
        const view = open(true, false)
        CompositorTestSeed.moveFixture()
        CompositorTestSeed.spatialFixture(false, true)
        const empty = (workspace, output) => findChild(view, "workspaceEmpty-" + workspace + "-" + output)
        // The first window ends exactly where the lower output starts.
        verify(!empty(1, 0).visible)
        verify(empty(1, 1).visible)
        verify(empty(2, 0).visible)
        verify(empty(2, 1).visible)
        CompositorTestSeed.spatialFixture(false)
        // With horizontal outputs the same window spans both.
        verify(!empty(1, 0).visible)
        verify(!empty(1, 1).visible)
    }

    function test_monitorOutlines() {
        const view = open(true, false)
        view.width = 2048
        view.height = 1280
        CompositorTestSeed.moveFixture(false, 4)
        CompositorTestSeed.spatialFixture(false, true)
        const top = findChild(view, "workspaceMonitor-1-0")
        const bottom = findChild(view, "workspaceMonitor-1-1")
        verify(waitForRendering(top))
        for (const monitor of [top, bottom]) {
            const diagram = monitor.parent.parent
            const start = monitor.mapToItem(diagram, 0, 0)
            const end = monitor.mapToItem(diagram, monitor.width, monitor.height)
            verify(start.x >= 0 && start.y >= 0)
            verify(end.x <= diagram.width && end.y <= diagram.height)
            const previews = monitor.childAt(monitor.width / 2, monitor.height / 2)
            verify(previews.clip)
            verify(previews.x >= 1 && previews.y >= 1)
            verify(previews.x + previews.width <= monitor.width - 1)
            verify(previews.y + previews.height <= monitor.height - 1)
        }
    }

    function test_spanningAndRestacking_data() {
        return [{ tag: "overlap", raised: false }, { tag: "raised", raised: true }]
    }

    function test_spanningAndRestacking(data) {
        const overview = open(true, false)
        CompositorTestSeed.moveFixture()
        keyClick(Qt.Key_Tab)
        const revision = WorkspacePresentation.revision
        CompositorTestSeed.spatialFixture(false, true)
        compare(overview.desktop.aspect, 0.4)
        compare(overview.desktop.monitors[1].y, 0.4)
        CompositorTestSeed.spatialFixture(data.raised)
        compare(WorkspacePresentation.revision, revision)
        compare(overview.windowId, "first")
        compare(overview.windowRows[0].id, "first")
        compare(overview.desktop.aspect, 2)
        compare(overview.desktop.placements.first.rect.x, -0.1)
        compare(overview.desktop.placements.first.rect.width, 1)
        verify(!overview.desktop.placements.missing)
        const left = findChild(overview, "workspaceMonitor-1-0")
        const right = findChild(overview, "workspaceMonitor-1-1")
        verify(waitForRendering(left))
        verify(right.x > left.x + left.width)
        const previews = right.childAt(right.width / 2, right.height / 2)
        compare(previews.childAt(right.width * 0.1, right.height * 0.2).window.id, "first")
        compare(left.parent.childAt(left.width * 1.1, left.height / 2), null)
        mouseClick(left, left.width / 2, left.height / 2)
        compare(CompositorTestSeed.activatedWindow(), data.raised ? "first" : "second")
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

    function startMove() {
        const overview = open(true, false)
        CompositorTestSeed.moveFixture()
        keyClick(Qt.Key_Tab)
        keyClick(Qt.Key_M)
        keyClick(Qt.Key_L)
        compare(overview.destinationId, "2")
        compare(overview.selectedWorkspace.id, "1")
        return overview
    }

    function test_keyboardMoveWaitsForMembership() {
        const overview = startMove()
        keyClick(Qt.Key_Return)
        const serial = overview.pendingSerial
        verify(serial > 0)
        compare(CompositorTestSeed.moveRequest(), ["first", "1", "2"])
        keyClick(Qt.Key_Return)
        compare(overview.pendingSerial, serial)
        verify(overview.workspaces[1].empty)
        CompositorTestSeed.moveFixture(true)
        compare(overview.pendingSerial, 0)
        compare(overview.selectedWorkspace.id, "2")
        compare(overview.windowId, "first")
        verify(overview.workspaces[0].active)
        compare(CompositorTestSeed.activatedWindow(), "")
        verify(WindowSurface.visible)
    }

    function test_cancelRejectAndDisconnect() {
        const overview = startMove()
        keyClick(Qt.Key_Escape)
        verify(!overview.movingWindow)
        compare(overview.windowId, "first")
        verify(WindowSurface.visible)
        keyClick(Qt.Key_M)
        keyClick(Qt.Key_Right)
        keyClick(Qt.Key_Return)
        CompositorTestSeed.rejectMove(overview.pendingSerial)
        compare(overview.pendingSerial, 0)
        keyClick(Qt.Key_M)
        keyClick(Qt.Key_Right)
        keyClick(Qt.Key_Return)
        verify(overview.pendingSerial > 0)
        CompositorTestSeed.reset()
        compare(overview.pendingSerial, 0)
    }

    function test_inspectionDwell() {
        const view = open(true, false)
        CompositorTestSeed.moveFixture()
        const card = findChild(view, "workspaceCard-2")
        verify(waitForRendering(card))
        mouseMove(card, 15, 10)
        wait(75)
        compare(view.inspectedCard.id, "1")
        tryCompare(view, "inspectedKey", view.workspaces[1].key)
        compare(view.selectedWorkspace.id, "1")
        mouseMove(findChild(view, "workspaceInspector"), 30, 20)
        compare(view.inspectedCard.id, "2")
        keyClick(Qt.Key_Tab)
        compare(view.inspected.id, "first")
    }

    function test_spatialDrop_data() {
        return ["same", "other", "gap", "removed", "rejected", "header"].map(tag => ({tag: tag}))
    }

    function test_spatialDrop(data) {
        const view = open(true, false)
        CompositorTestSeed.moveFixture()
        CompositorTestSeed.spatialFixture(false)
        CompositorTestSeed.enablePlacement(7)
        const row = findChild(findChild(view, "workspaceWindowList"), "workspaceWindowTile-second")
        const target = data.tag === "same" ? "1" : "2"
        const monitor = findChild(view, "workspaceMonitor-" + target + "-1")
        verify(waitForRendering(row))
        const start = row.mapToItem(view, 18, 18)
        const card = findChild(view, "workspaceCard-2")
        const end = data.tag === "header" ? card.mapToItem(view, 20, 10)
            : monitor.mapToItem(view, data.tag === "gap" ? -monitor.width / 10 : monitor.width / 2, monitor.height / 2)
        mousePress(view, start.x, start.y)
        mouseMove(view, end.x, end.y)
        verify(view.dragging)
        compare(CompositorTestSeed.moveRequest(), [])
        if (data.tag === "removed")
            CompositorTestSeed.enablePlacement(8)
        mouseRelease(view, end.x, end.y)
        const request = CompositorTestSeed.moveRequest()
        if (data.tag === "gap" || data.tag === "removed") {
            compare(request, [])
            verify(!view.movingWindow)
        } else if (data.tag === "header") {
            compare(request, ["second", "1", "2"])
        } else {
            compare(request.slice(0, 5), ["second", "1", target, "22", "7"])
            verify(Math.abs(Number(request[5]) - 100) < 8)
            verify(Math.abs(Number(request[6]) - 100) < 8)
            verify(view.pendingSerial > 0)
            CompositorTestSeed.finishPlacement(view.pendingSerial, data.tag !== "rejected")
            if (data.tag === "other")
                verify(view.pendingSerial > 0)
            else
                compare(view.pendingSerial, 0)
        }
    }

    function test_dragToEmptyCard() {
        const overview = open(true, false)
        CompositorTestSeed.moveFixture()
        const tile = findChild(overview, "workspaceWindowTile-first")
        const card = findChild(overview, "workspaceCard-2")
        verify(waitForRendering(tile))
        const start = tile.mapToItem(overview, tile.width / 2, tile.height / 2)
        const end = card.mapToItem(overview, card.width / 2, card.height / 2)
        mousePress(overview, start.x, start.y)
        mouseMove(overview, start.x + 1, start.y)
        verify(!overview.dragging)
        mouseMove(overview, end.x, end.y)
        verify(overview.dragging)
        CompositorTestSeed.moveFixture()
        mouseRelease(overview, end.x, end.y)
        compare(CompositorTestSeed.moveRequest(), ["first", "1", "2"])
        verify(overview.pendingSerial > 0)
        WindowSurface.hide()
        compare(overview.pendingSerial, 0)
    }

    function test_dragListCancelAndClick() {
        const overview = open(true, false)
        CompositorTestSeed.moveFixture()
        const list = findChild(overview, "workspaceWindowList")
        const tile = findChild(list, "workspaceWindowTile-first")
        verify(waitForRendering(tile))
        const pos = tile.mapToItem(overview, tile.width / 2, tile.height / 2)
        for (const escape of [false, true]) {
            mousePress(overview, pos.x, pos.y)
            mouseMove(overview, 2, 2)
            verify(overview.dragging)
            if (escape)
                keyClick(Qt.Key_Escape)
            mouseRelease(overview, 2, 2)
            verify(!overview.movingWindow)
            verify(WindowSurface.visible)
            compare(CompositorTestSeed.moveRequest(), [])
        }
        mouseClick(tile)
        compare(CompositorTestSeed.activatedWindow(), "first")
    }

    function test_scrollAndSourceClosure() {
        const overview = open(true, false)
        CompositorTestSeed.moveFixture(false, 30)
        const scroller = findChild(overview, "workspaceScroller")
        const tile = findChild(findChild(overview, "workspaceCard-1"), "workspaceWindowTile-first")
        verify(waitForRendering(tile))
        const start = tile.mapToItem(overview, tile.width / 2, tile.height / 2)
        const edge = scroller.mapToItem(overview, 80, scroller.height - 2)
        mousePress(overview, start.x, start.y)
        mouseMove(overview, edge.x, edge.y)
        tryVerify(() => scroller.contentY > 0)
        CompositorTestSeed.seedWorkspaceOverview(true, false)
        verify(!overview.dragging)
        mouseRelease(overview, edge.x, edge.y)
        compare(CompositorTestSeed.moveRequest(), [])
    }

    function test_timeoutAndStaleTargets() {
        const overview = startMove()
        verify(!WorkspacePresentation.moveOverviewWindow("first", "2", "1"))
        verify(!WorkspacePresentation.moveOverviewWindow("first", "1", "missing"))
        keyClick(Qt.Key_Return)
        verify(overview.pendingSerial)
        tryCompare(overview, "pendingSerial", 0, 3000)
        compare(overview.selectedWorkspace.id, "1")
        compare(overview.windowId, "first")
        keyClick(Qt.Key_M)
        keyClick(Qt.Key_Right)
        CompositorTestSeed.moveFixture(false, 1)
        verify(!overview.movingWindow)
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

import QtQuick
import QtTest
import Holonight.Core
import HolonightShell

TestCase {
    id: test
    name: "LauncherInput"
    when: windowShown
    visible: true
    width: 1200
    height: 800

    Component {
        id: launcherComponent
        Launcher { width: 1200; height: 800 }
    }

    function init() {
        LauncherSurface.clipboardMode = false
        ClipboardHistory.available = true
        ClipboardHistory.seed([])
        LauncherService.setQuery("")
        LauncherService.seedResults([
            {name: "Alpha", desktopFile: "alpha.desktop"},
            {name: "Beta", desktopFile: "beta.desktop"},
            {name: "Gamma", desktopFile: "gamma.desktop"}
        ])
        LauncherService.resetLaunchRecord()
    }

    function test_immediate_typing_and_repeated_clear() {
        failOnWarning(/.*Binding loop detected.*/)
        const launcher = createTemporaryObject(launcherComponent, test)
        verify(launcher)
        const browse = findChild(launcher, "launcherBrowseList")
        const search = findChild(launcher, "launcherSearchList")
        const field = findChild(launcher, "launcherSearchField")
        const observers = []
        function recordObservers() {
            observers.push([browse.count, search.count])
        }
        LauncherService.results.resultsChanging.connect(recordObservers)
        try {
            for (const clearKey of [Qt.Key_Backspace, Qt.Key_Escape]) {
                keyClick(Qt.Key_A)
                compare(LauncherService.query, "a")
                compare(search.count, 3)
                compare(browse.count, 0)
                keyClick(Qt.Key_Down)
                compare(search.currentIndex, 1)
                keyClick(clearKey)
                compare(field.text, "")
                verify(field.activeFocus)
                compare(search.count, 0)
                compare(browse.count, 3)
                compare(browse.currentIndex, 0)
            }
            compare(observers, [[0, 0], [0, 0], [0, 0], [0, 0]])
        } finally {
            LauncherService.results.resultsChanging.disconnect(recordObservers)
        }
    }

    function test_search_refresh_empty_then_action_and_pointer_after_clear() {
        const launcher = createLauncher()
        const search = findChild(launcher, "launcherSearchList")
        keyClick(Qt.Key_A)
        LauncherService.seedResults([])
        compare(search.count, 0)
        compare(LauncherService.selectedIndex, -1)
        verify(findChild(search, "searchResultsEmptyState").visible)
        LauncherService.seedResults([
            {name: "Editor"},
            {name: "Open file", isAction: true, actionParent: "Editor", actionIndex: 0}
        ])
        keyClick(Qt.Key_Down)
        tryVerify(() => !!search.itemAtIndex(1)?.item?.keyboardCursor)
        verify(findChild(search.itemAtIndex(1), "launcherActionRow"))
        keyClick(Qt.Key_Escape)
        LauncherService.seedResults([{name: "Alpha"}, {name: "Beta"}])
        waitForRendering(launcher)
        const browse = findChild(launcher, "launcherBrowseList")
        tryVerify(() => !!browse.itemAtIndex(1))
        const row = browse.itemAtIndex(1)
        mouseMove(test, 1, 1)
        mouseMove(row, row.width / 2, row.height / 2)
        compare(LauncherService.selectedIndex, 1)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(LauncherService.lastLaunchedIndex, 1)
    }

    function test_immediate_close_cancels_browse_panel_and_reopen_loads_it() {
        failOnWarning(/.*Binding loop detected.*/)
        const launcher = createTemporaryObject(launcherComponent, test)
        verify(launcher)
        launcher.startClose()
        verify(!findChild(launcher, "launcherRecentHeading"))
        launcher.forceReopen()
        tryVerify(() => !!findChild(launcher, "launcherRecentHeading"))
    }

    function test_rapid_reopen_and_mode_switch_before_first_frame() {
        failOnWarning(/.*Binding loop detected.*/)
        const launcher = createTemporaryObject(launcherComponent, test)
        verify(launcher)
        const field = findChild(launcher, "launcherSearchField")
        for (let i = 0; i < 3; ++i) {
            launcher.startClose()
            verify(!findChild(launcher, "launcherRecentHeading"))
            verify(!findChild(launcher, "launcherSearchPanel"))
            launcher.forceReopen()
        }
        LauncherSurface.clipboardMode = true
        keyClick(Qt.Key_B)
        compare(ClipboardHistory.query, "b")
        compare(LauncherService.query, "")
        LauncherSurface.clipboardMode = false
        verify(field.activeFocus)
        keyClick(Qt.Key_A)
        compare(LauncherService.query, "a")
        keyClick(Qt.Key_Down)
        compare(LauncherService.selectedIndex, 1)
        const panel = findChild(launcher, "launcherSearchPanel")
        verify(panel && panel.visible)
        panel.activeFilter = "apps"
        keyClick(Qt.Key_Escape)
        keyClick(Qt.Key_A)
        compare(findChild(launcher, "launcherSearchPanel").activeFilter, "apps")
        LauncherSurface.clipboardMode = true
        LauncherSurface.clipboardMode = false
        keyClick(Qt.Key_A)
        compare(findChild(launcher, "launcherSearchPanel").activeFilter, "")
        waitForRendering(launcher)
        verify(!findChild(launcher, "launcherRecentHeading"))
        verify(field.activeFocus)
    }

    function test_hidden_search_details_load_without_moving_browse_results() {
        const launcher = createTemporaryObject(launcherComponent, test, {width: 0, height: 0})
        verify(launcher)
        verify(!findChild(launcher, "launcherSearchPanel"))
        launcher.width = 1200
        launcher.height = 800
        const list = findChild(launcher, "launcherBrowseList")
        waitForRendering(launcher)
        const firstHeight = list.height
        verify(firstHeight > 0)
        tryVerify(() => !!findChild(launcher, "launcherSearchPanel"))
        verify(!findChild(launcher, "launcherSearchPanel").visible)
        compare(list.height, firstHeight)
        compare(list.currentIndex, 0)
    }

    function test_input_and_catalog_change_before_first_layout() {
        const launcher = createTemporaryObject(launcherComponent, test, {width: 0, height: 0})
        verify(launcher)
        const field = findChild(launcher, "launcherSearchField")
        verify(field.activeFocus)
        keyClick(Qt.Key_A)
        compare(LauncherService.query, "a")
        keyClick(Qt.Key_Backspace)
        LauncherService.seedResults([{name: "New"}, {name: "Alpha"}, {name: "Beta"}])
        keyClick(Qt.Key_Down)
        compare(LauncherService.selectedIndex, 1)
        launcher.width = 1200
        launcher.height = 800
        waitForRendering(launcher)
        const list = findChild(launcher, "launcherBrowseList")
        compare(list.currentIndex, 1)
        compare(list.currentItem.appName, "Alpha")
        verify(field.activeFocus)
        keyClick(Qt.Key_Return)
        compare(LauncherService.lastLaunchedIndex, 1)
    }

    function test_first_layout_uses_final_footer_height_data() {
        return [{tag: "wide", width: 1200}, {tag: "wrapped", width: 640}]
    }

    function test_first_layout_uses_final_footer_height(data) {
        failOnWarning(/.*Binding loop detected.*/)
        const results = []
        for (let i = 0; i < 30; ++i)
            results.push({name: "App " + i, desktopFile: i + ".desktop"})
        LauncherService.seedResults(results)
        const launcher = createTemporaryObject(launcherComponent, test, {width: 0, height: 0})
        verify(launcher)
        const list = findChild(launcher, "launcherBrowseList")
        compare(list.itemAtIndex(0), null)
        const heights = []
        list.heightChanged.connect(() => {
            if (list.height > 0)
                heights.push(list.height)
        })
        launcher.width = data.width
        launcher.height = 800
        waitForRendering(launcher)
        verify(list.height > 0)
        compare(heights, [list.height])
        const first = list.itemAtIndex(0)
        verify(first)
        const count = Math.ceil(list.height / first.height)
        for (let index = 0; index < count; ++index) {
            const row = list.itemAtIndex(index)
            verify(row && row.visible && row.y < list.contentY + list.height)
        }
        const next = list.itemAtIndex(count)
        verify(!next || next.y >= list.contentY + list.height)
        const launch = findChild(launcher, "launcher-launchKey").parent
        const escape = findChild(launcher, "launcher-escKey").parent
        compare(escape.y > launch.y, data.tag === "wrapped")
        verify(escape.y + escape.height <= escape.parent.height + 1)
    }

    function test_footer_uses_semantic_hints_within_its_bounds() {
        const launcher = createTemporaryObject(launcherComponent, test)
        verify(launcher)
        waitForRendering(launcher)
        const expected = [
            ["launchKey", "Return"], ["termKey", "Ctrl plus Return"],
            ["navKey", "Up or Down"], ["escKey", "Esc"]
        ]
        for (const hint of expected) {
            const badge = findChild(launcher, "launcher-" + hint[0])
            verify(badge)
            compare(badge.accessibleText, hint[1])
            verify(badge.parent.x + badge.parent.width <= badge.parent.parent.width)
            verify(badge.height <= badge.parent.parent.parent.height)
        }
    }

    function test_stationary_open_preserves_initial_enter_target() {
        let launcher = createTemporaryObject(launcherComponent, test)
        verify(launcher)
        waitForRendering(launcher)
        // Known row geometry is discovered through the real result delegate tree.
        tryVerify(() => findRows(launcher).length >= 2)
        const rows = findRows(launcher)
        const row = rows[1]
        mouseMove(row, row.width / 2, row.height / 2)
        launcher.destroy()
        wait(0)
        LauncherService.setSelectedIndex(0)
        launcher = createTemporaryObject(launcherComponent, test)
        verify(launcher)
        wait(200) // Wait through the production 150 ms opening animation.
        compare(findChild(launcher, "launcherBrowseList").itemAtIndex(0).trailingItem, null)
        compare(LauncherService.selectedIndex, 0)
        keyClick(Qt.Key_Return)
        compare(LauncherService.lastLaunchedIndex, 0)
    }

    function createLauncher() {
        const launcher = createTemporaryObject(launcherComponent, test)
        verify(launcher)
        const list = findChild(launcher, "launcherBrowseList")
        verify(list)
        tryCompare(list, "count", 3)
        tryVerify(() => list.itemAtIndex(1) !== null)
        wait(200)
        return launcher
    }

    function test_initial_browse_navigation_data() {
        return [
            {tag: "down", key: Qt.Key_Down, first: 0},
            {tag: "tab", key: Qt.Key_Tab, first: 0},
            {tag: "up", key: Qt.Key_Up, first: 2},
            {tag: "backtab", key: Qt.Key_Backtab, first: 2}
        ]
    }

    function test_initial_browse_navigation(data) {
        const list = findChild(createLauncher(), "launcherBrowseList")
        verify(!list.currentItem.keyboardCursor)
        keyClick(data.key)
        compare(list.currentIndex, data.first)
        const row = list.currentItem
        verify(row.keyboardCursor && row.trailingItem)
        keyClick(data.key)
        compare(list.currentIndex, 1)
        verify(list.currentItem.keyboardCursor && list.currentItem.trailingItem)
        verify(!row.keyboardCursor && !row.trailingItem)
    }

    function test_down_advances_from_pointer_target() {
        const list = findChild(createLauncher(), "launcherBrowseList")
        const row = list.itemAtIndex(0)
        mouseMove(list, 1, list.height - 1)
        mouseMove(row, row.width / 2, row.height / 2)
        compare(list.currentIndex, 0)
        verify(!row.keyboardCursor)
        keyClick(Qt.Key_Down)
        compare(list.currentIndex, 1)
        verify(list.currentItem.keyboardCursor)
    }

    function test_movement_within_hovered_row_restores_pointer_after_keyboard() {
        const launcher = createLauncher()
        const row = findChild(launcher, "launcherBrowseList").itemAtIndex(1)
        mouseMove(row, row.width / 2, row.height / 2)
        compare(LauncherService.selectedIndex, 1)
        keyClick(Qt.Key_Up)
        compare(LauncherService.selectedIndex, 0)
        compare(launcher.HnInputInteraction.hoverAllowed, false)
        const first = findChild(launcher, "launcherBrowseList").itemAtIndex(0)
        verify(first.keyboardCursor && first.candidate && !first.selected)
        verify(first.trailingItem)
        mouseMove(row, row.width / 2 + 2, row.height / 2)
        compare(LauncherService.selectedIndex, 1)
        verify(row.candidate && !row.selected && !row.keyboardCursor)
        compare(row.trailingItem, null)
        compare(first.trailingItem, null)
        keyClick(Qt.Key_Return)
        compare(LauncherService.lastLaunchedIndex, 1)
    }

    function test_search_action_is_only_a_keyboard_candidate() {
        const launcher = createLauncher()
        LauncherService.setQuery("open")
        LauncherService.seedResults([
            {name: "Editor"},
            {name: "Open file", isAction: true, actionParent: "Editor", actionIndex: 0}
        ])
        const list = findChild(launcher, "launcherSearchList")
        tryVerify(() => list.itemAtIndex(1)?.isAction === true)
        const app = findChild(list.itemAtIndex(0), "launcherResultRow")
        const action = findChild(list.itemAtIndex(1), "launcherActionRow")
        verify(app.candidate && !app.selected)
        keyClick(Qt.Key_Down)
        tryCompare(action, "keyboardCursor", true)
        verify(!action.selected && !action.currentItemSelects)
        verify(!app.candidate && !app.keyboardCursor)
    }

    function test_click_is_immediate_while_keyboard_has_authority() {
        const launcher = createLauncher()
        const row = findChild(launcher, "launcherBrowseList").itemAtIndex(1)
        mouseMove(row, row.width / 2, row.height / 2)
        keyClick(Qt.Key_Up)
        compare(LauncherService.selectedIndex, 0)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(LauncherService.lastLaunchedIndex, 1)
    }

    function test_filtering_and_search_keep_keyboard_target_until_movement() {
        const launcher = createLauncher()
        const browseRow = findChild(launcher, "launcherBrowseList").itemAtIndex(1)
        mouseMove(browseRow, browseRow.width / 2, browseRow.height / 2)
        LauncherService.setQuery("a")
        const list = findChild(launcher, "launcherSearchList")
        tryVerify(() => list.itemAtIndex(1) !== null)
        waitForRendering(launcher)
        compare(LauncherService.selectedIndex, 0)
        const row = list.itemAtIndex(1)
        mouseMove(row, row.width / 2, row.height / 2)
        compare(LauncherService.selectedIndex, 1)
        keyClick(Qt.Key_Up)
        compare(LauncherService.selectedIndex, 0)
        findChild(launcher, "launcherSearchPanel").activeFilter = "apps"
        waitForRendering(launcher)
        compare(LauncherService.selectedIndex, 0)
        compare(launcher.HnInputInteraction.hoverAllowed, false)
        keyClick(Qt.Key_Return)
        compare(LauncherService.lastLaunchedIndex, 0)
        mouseMove(row, row.width / 2 + 2, row.height / 2)
        compare(LauncherService.selectedIndex, 1)
    }

    function test_headers_empty_space_and_disabled_rows_do_not_select() {
        const launcher = createLauncher()
        LauncherService.setQuery("a")
        const list = findChild(launcher, "launcherSearchList")
        tryVerify(() => list.itemAtIndex(1) !== null)
        waitForRendering(launcher)
        LauncherService.setSelectedIndex(1)
        mouseMove(list, list.width / 2, 2)
        compare(LauncherService.selectedIndex, 1)
        mouseMove(list, list.width / 2, list.height - 2)
        compare(LauncherService.selectedIndex, 1)
        const row = list.itemAtIndex(0)
        row.enabled = false
        mouseMove(row, row.width / 2, row.height / 2)
        compare(LauncherService.selectedIndex, 1)
    }

    function test_reopen_after_keyboard_navigation_hides_hint() {
        const launcher = createLauncher()
        const list = findChild(launcher, "launcherBrowseList")
        keyClick(Qt.Key_Down)
        keyClick(Qt.Key_Down)
        verify(list.itemAtIndex(1).trailingItem)
        launcher.resetAndFocus()
        launcher.forceReopen()
        wait(200)
        compare(list.itemAtIndex(0).trailingItem, null)
        keyClick(Qt.Key_Down)
        verify(list.itemAtIndex(0).trailingItem)
        keyClick(Qt.Key_Return)
        compare(LauncherService.lastLaunchedIndex, 0)
    }

    function test_reentry_and_reopen_require_movement_for_selection() {
        const launcher = createLauncher()
        const row = findChild(launcher, "launcherBrowseList").itemAtIndex(1)
        mouseMove(row, row.width / 2, row.height / 2)
        launcher.resetAndFocus()
        launcher.forceReopen()
        wait(200)
        compare(LauncherService.selectedIndex, 0)
        mouseMove(test, 1, 1)
        compare(LauncherService.selectedIndex, 0)
        mouseMove(row, row.width / 2, row.height / 2)
        compare(LauncherService.selectedIndex, 1)
    }

    function test_action_rows_and_filtered_layout_use_the_current_hit_target() {
        const launcher = createLauncher()
        LauncherService.seedResults([
            {name: "Alpha", desktopFile: "alpha.desktop"},
            {name: "New window", isAction: true, actionParent: "Alpha", actionExec: "test-only", actionIndex: 7},
            {name: "Beta", desktopFile: "beta.desktop"}
        ])
        LauncherService.setQuery("a")
        const list = findChild(launcher, "launcherSearchList")
        const panel = findChild(launcher, "launcherSearchPanel")
        panel.activeFilter = "actions"
        tryVerify(() => list.itemAtIndex(1) !== null && list.itemAtIndex(1).height > 0)
        compare(list.itemAtIndex(0).height, 0)
        waitForRendering(launcher)
        const row = list.itemAtIndex(1)
        verify(findChild(row, "launcherActionRow"))
        verify(!findChild(row, "launcherResultRow"))
        mouseMove(test, 1, 1)
        mouseMove(row, row.width / 2, row.height / 2)
        compare(LauncherService.selectedIndex, 1)
        mouseClick(row, row.width / 2, row.height / 2)
        compare(LauncherService.lastLaunchedIndex, 1)
        LauncherService.setSelectedIndex(0)
        panel.activeFilter = "apps"
        waitForRendering(launcher)
        tryVerify(() => list.itemAtIndex(0) !== null && list.itemAtIndex(0).height > 0)
        const appRow = list.itemAtIndex(0)
        verify(findChild(appRow, "launcherResultRow"))
        verify(!findChild(appRow, "launcherActionRow"))
        compare(LauncherService.selectedIndex, 0)
        compare(launcher.HnInputInteraction.hoverAllowed, false)
        keyClick(Qt.Key_Return)
        compare(LauncherService.lastLaunchedIndex, 0)
    }

    function test_clipboard_menu_switches_mode_and_restores_search_focus() {
        const launcher = createLauncher()
        const search = findChild(launcher, "launcherSearchField")
        verify(!findChild(launcher, "launcherModeMenu"))
        ClipboardHistory.seed([
            {entryId: "first", title: "Alpha", subtitle: "Text", image: false, files: false, lastUsedAtMs: Date.now()},
            {entryId: "second", title: "Beta", subtitle: "Text", image: false, files: false, lastUsedAtMs: Date.now()}
        ])
        LauncherService.setQuery("a")
        keyClick(Qt.Key_Down, Qt.AltModifier)
        const modeMenu = findChild(launcher, "launcherModeMenu")
        verify(modeMenu)
        tryCompare(modeMenu, "opened", true)
        const clipboardChoice = modeMenu.itemAt(1)
        mouseClick(clipboardChoice, clipboardChoice.width / 2, clipboardChoice.height / 2)
        tryCompare(launcher, "clipboardMode", true)
        tryCompare(modeMenu, "opened", false)
        tryCompare(search, "activeFocus", true)
        compare(search.text, "")
        keyClick(Qt.Key_B)
        tryCompare(findChild(launcher, "launcherClipboardList"), "count", 1)
        keyClick(Qt.Key_Return)
        compare(ClipboardHistory.recalled, "second")
        LauncherSurface.clipboardMode = false
        tryCompare(search, "activeFocus", true)
        compare(search.text, "")
        keyClick(Qt.Key_Return)
        compare(LauncherService.lastLaunchedIndex, 0)
    }

    function test_clipboard_row_labels_and_keyboard_recall() {
        const launcher = createLauncher()
        const list = findChild(launcher, "launcherClipboardList")
        const now = Date.now()
        ClipboardHistory.seed([
            {entryId: "text", title: "Note", subtitle: "Text", image: false, files: false, lastUsedAtMs: now},
            {entryId: "image", title: "Image", subtitle: "990 × 339 · PNG", image: true, files: false, lastUsedAtMs: now - 150000},
            {entryId: "files", title: "Notes.txt", subtitle: "Files", image: false, files: true, lastUsedAtMs: now - 7200000},
            {entryId: "older", title: "Older note", subtitle: "Text", image: false, files: false, lastUsedAtMs: now - 172800000}
        ])
        LauncherSurface.clipboardMode = true
        tryCompare(list, "count", 4)
        tryVerify(() => list.itemAtIndex(3) !== null)
        tryCompare(list.itemAtIndex(0), "metadata", "Just now")
        compare(list.itemAtIndex(1).title, "Image")
        compare(list.itemAtIndex(1).subtitle, "990 × 339 · PNG")
        compare(list.itemAtIndex(1).metadata, "2 min ago")
        compare(list.itemAtIndex(2).metadata, "2 hr ago")
        compare(list.itemAtIndex(3).metadata, "2 days ago")

        keyClick(Qt.Key_Down)
        tryCompare(list, "currentIndex", 1)
        tryVerify(() => list.currentItem.trailingItem !== null)
        compare(list.currentItem.metadata, "2 min ago")
        verify(list.currentItem.keyboardCursor)
        verify(!list.currentItem.selected)
        keyClick(Qt.Key_Return)
        compare(ClipboardHistory.recalled, "image")
    }

    function test_clipboard_status_distinguishes_unavailable_empty_and_no_matches() {
        const launcher = createLauncher()
        const state = () => findChild(launcher, "launcherClipboardEmptyState")
        verify(!state())
        const search = findChild(launcher, "launcherSearchField")
        LauncherSurface.clipboardMode = true
        tryCompare(state(), "titleText", "Clipboard history is empty")
        ClipboardHistory.available = false
        tryCompare(state(), "titleText", "Clipboard history is unavailable")
        ClipboardHistory.available = true
        ClipboardHistory.seed([{entryId: "first", title: "Alpha", subtitle: "Text", image: false, files: false, lastUsedAtMs: Date.now()}])
        tryVerify(() => !state())
        keyClick(Qt.Key_Z)
        tryCompare(search, "text", "z")
        tryCompare(state(), "titleText", "No matches")
        tryCompare(state(), "visible", true)
    }

    function cleanupTestCase() {
        LauncherSurface.clipboardMode = false
        LauncherService.setQuery("")
        LauncherService.seedResults([{name: "App 1"}, {name: "App 2"}])
        LauncherService.resetLaunchRecord()
    }

    function findRows(item) {
        let rows = []
        if (item.appName !== undefined && item.appName.length > 0 && item.visible)
            rows.push(item)
        for (const child of item.children)
            rows = rows.concat(findRows(child))
        return rows
    }
}

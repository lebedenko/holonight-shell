import QtQuick
import QtTest
import Holonight.Core
import HolonightShell

TestCase {
    id: test
    name: "SessionOverlay"
    width: 800
    height: 500
    visible: true
    when: windowShown

    Component {
        id: overlayComponent
        SessionOverlay { width: test.width; height: test.height }
    }
    Component {
        id: footerComponent
        SidebarFooter { width: 420; height: 48; monitorName: "DP-test" }
    }
    SignalSpy { id: commands; target: SessionService; signalName: "dispatched" }
    SignalSpy { id: opened; target: SessionOverlaySurface; signalName: "opened" }
    SignalSpy { id: dismissed; target: SessionOverlaySurface; signalName: "dismissed" }

    function init() {
        commands.clear();
        opened.clear();
        dismissed.clear();
        SessionService.lockerAvailable = true;
        SessionService.logoutSupported = true;
    }

    function overlay(properties) {
        const item = createTemporaryObject(overlayComponent, test, properties || {});
        verify(item);
        item.presented = true;
        verify(waitForRendering(item));
        return item;
    }

    function test_footer() {
        const footer = createTemporaryObject(footerComponent, test);
        const button = findChild(footer, "sidebarSessionButton");
        compare(button.label, "Session");
        button.forceActiveFocus(Qt.TabFocusReason);
        compare(button.contentItem.children[0].normalColor, HoloniightPalette.textSecondary);
        const row = button.parent;
        compare(row.children.filter(child => child.label !== undefined).map(child => child.label),
                ["Settings", "Session"]);
        mouseClick(button);
        compare(opened.count, 1);
        compare(opened.signalArguments[0][0], "DP-test");
        compare(commands.count, 0);
    }

    function test_disabled_and_keyboard() {
        SessionService.lockerAvailable = false;
        SessionService.logoutSupported = false;
        const item = overlay();
        verify(!findChild(item, "sessionTile0").enabled);
        verify(!findChild(item, "sessionTile1").enabled);
        tryCompare(findChild(item, "sessionTile2"), "activeFocus", true);
        keyClick(Qt.Key_End);
        verify(findChild(item, "sessionTile4").activeFocus);
        keyClick(Qt.Key_Home);
        verify(findChild(item, "sessionTile2").activeFocus);
        keyClick(Qt.Key_Space);
        compare(commands.count, 1);
        compare(commands.signalArguments[0][0], "sleep");
    }

    function test_confirmation_data() {
        return [{tag: "logout", index: 1, command: "logout"}, {tag: "restart", index: 3, command: "reboot"},
                {tag: "shutdown", index: 4, command: "shutdown"}];
    }

    function test_confirmation(data) {
        const item = overlay();
        const tile = findChild(item, "sessionTile" + data.index);
        mouseClick(tile);
        const cancel = findChild(item, "sessionCancel");
        const confirm = findChild(item, "sessionConfirm");
        tryCompare(cancel, "activeFocus", true);
        compare(confirm.text, tile.text);
        verify(!findChild(item, "sessionClose").visible);
        compare(commands.count, 0);
        keyClick(Qt.Key_Backtab);
        verify(confirm.activeFocus);
        keyClick(Qt.Key_Tab);
        verify(cancel.activeFocus);
        keyClick(Qt.Key_Escape);
        tryCompare(tile, "activeFocus", true);
        keyPress(Qt.Key_Return);
        tryCompare(cancel, "activeFocus", true);
        keyClick(Qt.Key_Tab);
        tryCompare(confirm, "activeFocus", true);
        // QtTest's second key press is synthetic. Exercise the auto-repeat path explicitly.
        verify(item.handleKey(Qt.Key_Return, Qt.NoModifier, true, confirm));
        keyRelease(Qt.Key_Return);
        compare(commands.count, 0);
        keyClick(Qt.Key_Return);
        compare(commands.count, 1);
        compare(commands.signalArguments[0][0], data.command);
        confirm.clicked();
        compare(commands.count, 1);
    }

    function test_narrow_output_wraps_and_scrolls_to_focus() {
        const item = overlay({width: 320, height: 260});
        const first = findChild(item, "sessionTile0");
        const last = findChild(item, "sessionTile4");
        const scroll = findChild(item, "sessionScroll");
        verify(last.y > first.y);
        verify(scroll.contentHeight > scroll.height);
        keyClick(Qt.Key_End);
        verify(last.activeFocus);
        verify(scroll.contentY > 0);
        keyClick(Qt.Key_Tab);
        verify(findChild(item, "sessionClose").activeFocus);
        keyClick(Qt.Key_Tab);
        verify(first.activeFocus);
    }

    function test_dismiss_and_lock() {
        const item = overlay();
        mouseClick(item, 4, 4);
        compare(dismissed.count, 1);
        keyClick(Qt.Key_Escape);
        compare(dismissed.count, 2);
        mouseClick(findChild(item, "sessionClose"));
        compare(dismissed.count, 3);
        mouseClick(findChild(item, "sessionTile0"));
        compare(commands.count, 1);
        compare(commands.signalArguments[0][0], "lock");
    }
}

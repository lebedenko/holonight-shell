import QtQuick
import QtTest
import Holonight.Core
import HolonightShell

TestCase {
    id: root
    name: "KeyboardLayoutPopup"
    width: 500
    height: 500
    visible: true
    when: windowShown

    Component { id: keyboard; KeyboardLayoutPopupContent { width: 390; height: 400 } }
    Component { id: network; NetworkToggleRow { width: 330 } }

    function cleanup() {
        KeyboardLayoutService.pending = false
        KeyboardLayoutService.error = ""
        KeyboardLayoutService.canSwitch = true
        KeyboardLayoutService.requested = -1
        KeyboardLayoutService.activeIndex = 0
        KeyboardLayoutService.layoutName = "English (US)"
    }

    function test_configuredNavigation() {
        const popup = createTemporaryObject(keyboard, root)
        popup.forceActiveFocus()
        keyClick(Qt.Key_J, Qt.AltModifier)
        compare(popup.cursor, 0)
        keyClick(Qt.Key_J)
        compare(popup.cursor, HnInputPreferences.vimNavigation ? 1 : 0)
        keyClick(Qt.Key_K)
        compare(popup.cursor, 0)
    }

    function test_navigationAndRetry() {
        const popup = createTemporaryObject(keyboard, root)
        popup.forceActiveFocus()
        const first = findChild(popup, "layoutRow0")
        const second = findChild(popup, "layoutRow1")
        const hides = StatusPopupSurface.hideCount
        keyClick(Qt.Key_Down)
        compare(popup.cursor, 1)
        verify(first.highlighted && !second.highlighted)
        keyClick(Qt.Key_Return)
        compare(KeyboardLayoutService.requested, 1)
        verify(!first.enabled)
        keyClick(Qt.Key_Up)
        keyClick(Qt.Key_Space)
        compare(KeyboardLayoutService.requested, 1)
        KeyboardLayoutService.error = "Switch failed"
        KeyboardLayoutService.pending = false
        compare(findChild(popup, "layoutMessage").rawText, "Switch failed")
        compare(StatusPopupSurface.hideCount, hides)
        keyClick(Qt.Key_Space)
        compare(KeyboardLayoutService.requested, 0)
        KeyboardLayoutService.selectionSucceeded()
        compare(StatusPopupSurface.hideCount, hides + 1)
    }

    function test_externalChangeAndPointer() {
        const popup = createTemporaryObject(keyboard, root)
        popup.forceActiveFocus()
        KeyboardLayoutService.activeIndex = 1
        KeyboardLayoutService.layoutName = "German"
        compare(popup.cursor, 0)
        compare(findChild(popup, "popupSubtitle").rawText, "German")
        verify(findChild(popup, "layoutRow1").highlighted)
        mouseClick(findChild(popup, "layoutRow0"))
        compare(KeyboardLayoutService.requested, 0)
    }

    function test_readOnlyAndEscape() {
        KeyboardLayoutService.canSwitch = false
        const popup = createTemporaryObject(keyboard, root)
        popup.forceActiveFocus()
        verify(!findChild(popup, "layoutRow0").enabled)
        keyClick(Qt.Key_Return)
        compare(KeyboardLayoutService.requested, -1)
        const hides = StatusPopupSurface.hideCount
        keyClick(Qt.Key_Escape)
        compare(StatusPopupSurface.hideCount, hides + 1)
    }

    function test_sharedHeader() {
        const header = createTemporaryObject(network, root)
        const title = findChild(header, "popupTitle")
        const subtitle = findChild(header, "popupSubtitle")
        const icon = findChild(header, "popupIconBackground")
        const divider = findChild(header, "popupHeaderSeparator")
        const toggle = findChild(header, "wifiSwitch")
        waitForRendering(header)
        compare(icon.width, 56)
        compare(icon.height, 56)
        compare(title.role, HnTypographyRole.Heading)
        compare(title.font.weight, Font.Medium)
        compare(subtitle.role, HnTypographyRole.Caption)
        compare(title.mapToItem(header, 0, 0).x, 72)
        compare(subtitle.y - title.y - title.height, 4)
        compare(divider.width, header.width)
        compare(divider.y, 2 * icon.y + icon.height + 12)
        mouseClick(toggle)
        compare(subtitle.rawText, "Wi-Fi disabled")
        mouseClick(toggle)
        compare(subtitle.rawText, "Wi-Fi enabled")
        const x = toggle.mapToItem(header, 0, 0).x
        header.title = "Long name ".repeat(30)
        tryVerify(() => title.truncated)
        compare(toggle.mapToItem(header, 0, 0).x, x)
    }
}

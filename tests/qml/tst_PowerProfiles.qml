import QtQuick
import QtTest
import HolonightShell

TestCase {
    id: root
    name: "PowerProfiles"
    visible: true
    when: windowShown
    width: 360
    height: 480

    SidebarQuickSettings {
        id: settings
        width: parent.width
    }

    SignalSpy {
        id: requests
        target: PowerProfilesService
        signalName: "requested"
    }

    readonly property var section: findChild(settings, "powerProfilesSection")
    readonly property var saver: findChild(settings, "saverProfileButton")
    readonly property var balanced: findChild(settings, "balancedProfileButton")
    readonly property var performance: findChild(settings, "performanceProfileButton")
    readonly property var caption: findChild(settings, "profileCaption")

    function init() {
        requests.clear()
        root.forceActiveFocus()
        mouseMove(root, 1, 1)
        PowerProfilesService.available = true
        waitForRendering(settings)
    }

    function cleanup() {
        settings.visible = true
        PowerProfilesService.available = false
        PowerProfilesService.hasPerformance = true
        PowerProfilesService.activeProfile = "balanced"
        PopupTestSeed.setBatteryPower(true, false)
    }

    function test_request_data() {
        return [
            { tag: "desktop", present: false, charging: false },
            { tag: "battery", present: true, charging: false },
            { tag: "AC", present: true, charging: true }
        ]
    }

    function test_request(data) {
        PopupTestSeed.setBatteryPower(data.present, data.charging)
        verify(section.visible)
        mouseClick(saver)
        compare(requests.count, 1)
        compare(requests.signalArguments[0][0], "power-saver")
        // Without confirmation the old selection must survive.
        verify(balanced.checked)
        verify(!saver.checked)
        PowerProfilesService.activeProfile = "power-saver"
        verify(saver.checked)
        verify(!balanced.checked)
    }

    function test_externalChanges() {
        compare(caption.rawText, "Balanced")
        PowerProfilesService.activeProfile = "performance"
        verify(performance.checked)
        compare(caption.rawText, "Performance")
        PowerProfilesService.activeProfile = "unknown"
        verify(!saver.checked && !balanced.checked && !performance.checked)
        compare(caption.rawText.trim(), "")
        PowerProfilesService.hasPerformance = false
        verify(performance.visible && !performance.enabled)
        mouseClick(performance)
        compare(requests.count, 0)
    }

    function test_preview() {
        const initialHeight = settings.implicitHeight
        keyClick(Qt.Key_Tab)
        verify(saver.activeFocus)
        verify(saver.Accessible.checkable)
        compare(caption.rawText, "Power Saver")
        keyClick(Qt.Key_Space)
        compare(requests.count, 1)
        mouseMove(performance, 25, 25)
        tryCompare(performance, "hovered", true)
        tryCompare(caption, "rawText", "Performance")
        waitForRendering(settings)
        compare(settings.implicitHeight, initialHeight)
        mouseMove(root, 1, 1)
        tryCompare(caption, "rawText", "Power Saver")
        root.forceActiveFocus()
        compare(caption.rawText, "Balanced")
    }

    Component {
        id: smallSidebar
        SidebarContent {
            width: 360
            height: 180
            active: true
            page: ({ id: "quick-settings", extension: false,
                     source: "qrc:/HolonightShell/RightSidebar/Tabs/QuickSettings/SidebarQuickSettings.qml" })
        }
    }

    function test_availabilityAndScrolling() {
        settings.visible = false
        const sidebar = createTemporaryObject(smallSidebar, root)
        const scroll = findChild(sidebar, "sidebarContentScrollView")
        const profiles = findChild(sidebar, "powerProfilesSection")
        tryVerify(() => scroll.contentHeight > scroll.height)
        const full = scroll.contentHeight
        scroll.contentItem.contentY = full - scroll.height
        verify(scroll.contentItem.atYEnd)
        PowerProfilesService.available = false
        verify(!profiles.visible)
        tryVerify(() => scroll.contentHeight < full)
        PowerProfilesService.available = true
        verify(profiles.visible)
        tryCompare(scroll, "contentHeight", full)
    }
}

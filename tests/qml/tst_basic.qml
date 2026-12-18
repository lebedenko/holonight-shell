import QtQuick
import QtTest
import Holonight.Core
import HolonightShell

TestCase {
    id: testCase
    name: "BasicQmlTests"
    visible: true
    when: windowShown

    Component {
        id: batteryIndicatorComponent

        BatteryIndicator {
            percent: 90
            discharging: true
        }
    }

    Component {
        id: notificationsComponent

        NotificationsWidget {
            barMonitorName: "test"
        }
    }

    function test_battery_service() {
        compare(BatteryService.percent, 74, "Initial battery percent should be 74")
    }

    function test_battery_initial_steady_state_data() {
        return [
            { tag: "discharging", properties: {}, glow: 0.28 },
            { tag: "critical", properties: { percent: 9 }, glow: 0.34 },
            { tag: "charging", properties: { charging: true, discharging: false }, glow: 0.55 }
        ]
    }

    function test_battery_initial_steady_state(data) {
        const indicator = createTemporaryObject(batteryIndicatorComponent, testCase, data.properties)
        const icon = findChild(indicator, "batteryIcon")
        verify(icon.glowEnabled)
        ensureSteadyBattery(icon, data.glow)
    }

    function ensureSteadyBattery(icon, glow) {
        compare(icon.glowOpacity, glow)
        compare(icon.glyphScale, 1.0)
        const glowChanges = createTemporaryObject(spyComponent, testCase, {
            target: icon, signalName: "glowOpacityChanged"
        })
        verify(glowChanges.valid)
        wait(100)
        compare(glowChanges.count, 0)
        compare(icon.glyphScale, 1.0)
    }

    Component {
        id: spyComponent
        SignalSpy {}
    }

    function test_battery_state_cues() {
        const indicator = createTemporaryObject(batteryIndicatorComponent, testCase)
        const icon = findChild(indicator, "batteryIcon")
        indicator.percent = 19
        tryVerify(() => icon.glowOpacity > 0.35)
        tryCompare(icon, "glowOpacity", 0.28)
        indicator.percent = 18
        indicator.percent = 17
        compare(icon.name, "battery-20")
        ensureSteadyBattery(icon, 0.28)

        indicator.percent = 9
        tryVerify(() => icon.glyphScale > 1.01 && icon.glowOpacity > 0.4)
        tryCompare(icon, "glowOpacity", 0.34)
        ensureSteadyBattery(icon, 0.34)

        indicator.percent = 10
        tryVerify(() => icon.glowOpacity > 0.35)
        compare(icon.glyphScale, 1.0)
        indicator.percent = 20
        compare(icon.glowOpacity, 0.28)
        tryVerify(() => icon.glowOpacity > 0.35)
        tryCompare(icon, "glowOpacity", 0.28)
        ensureSteadyBattery(icon, 0.28)
    }

    function test_battery_cue_cancellation() {
        const indicator = createTemporaryObject(batteryIndicatorComponent, testCase)
        const icon = findChild(indicator, "batteryIcon")
        indicator.percent = 8
        tryVerify(() => icon.glyphScale > 1.01)
        indicator.present = false
        ensureSteadyBattery(icon, 0.34)
        indicator.present = true
        ensureSteadyBattery(icon, 0.34)

        indicator.discharging = false
        indicator.charging = true
        compare(icon.glowOpacity, 0.55)
        tryVerify(() => icon.glowOpacity > 0.60)
        indicator.charging = false
        indicator.fullyCharged = true
        verify(!icon.glowEnabled)
        ensureSteadyBattery(icon, 0.28)
    }

    function test_notification_cues() {
        NotificationService.setUnreadState(1, "Test")
        const widget = createTemporaryObject(notificationsComponent, testCase)
        const bell = findChild(widget, "statusContent").children[0]
        compare(bell.normalColor, HoloniightPalette.textPrimary)
        compare(widget.iconName, "notifications-unread")
        compare(widget.tooltipTitle, "1 unread")
        compare(widget.tooltipDescription, "Test")
        compare(widget.attention, 0)
        NotificationService.setUnreadState(2, "")
        verify(widget.tooltipDescription.length > 0)
        tryVerify(() => widget.attention > 0.4)
        tryCompare(widget, "attention", 0)
        compare(widget.iconName, "notifications-unread")
        NotificationService.setUnreadState(1, "Test")
        NotificationService.setUnreadState(0, "")
        wait(100)
        compare(widget.attention, 0)
        compare(widget.iconName, "notifications-normal")
        compare(bell.normalColor, HoloniightPalette.textPrimary)
        compare(widget.tooltipTitle, "Notifications")
        compare(widget.tooltipDescription, "No unread notifications")
    }

    function cleanup() {
        NotificationService.setUnreadState(0, "")
    }
}

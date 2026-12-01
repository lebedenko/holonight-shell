import QtQuick
import QtTest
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
        tryCompare(icon, "batteryPercent", 17)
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
        const glow = findChild(widget, "notificationBadgeGlow")
        verify(glow.visible)
        compare(glow.shadowOpacity, 0.25)
        const glowChanges = createTemporaryObject(spyComponent, testCase, {
            target: glow, signalName: "shadowOpacityChanged"
        })
        wait(100)
        compare(glowChanges.count, 0)

        NotificationService.setUnreadState(2, "Test")
        tryVerify(() => glow.shadowOpacity > 0.40)
        NotificationService.setUnreadState(3, "Test")
        compare(glow.shadowOpacity, 0.25)
        tryVerify(() => glow.shadowOpacity > 0.40)
        NotificationService.setUnreadState(1, "Test")
        verify(glow.shadowOpacity > 0.40)
        tryCompare(glow, "shadowOpacity", 0.25)
        glowChanges.clear()
        wait(100)
        compare(glowChanges.count, 0)
        verify(glow.visible)

        NotificationService.setUnreadState(2, "Test")
        tryVerify(() => glow.shadowOpacity > 0.40)
        NotificationService.setUnreadState(0, "")
        verify(!glow.visible)
        compare(glow.shadowOpacity, 0.25)
    }

    function cleanup() {
        NotificationService.setUnreadState(0, "")
    }
}

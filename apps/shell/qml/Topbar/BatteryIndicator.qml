import QtQuick
import Holonight.Core
import HolonightShell

import "../Controls"

Item {
    id: root

    property int percent: 0
    property bool charging: false
    property bool discharging: false
    property bool fullyCharged: false
    property bool present: true

    readonly property string cueState: fullyCharged ? "idle"
        : charging ? "charging"
        : !discharging ? "idle"
        : percent < 10 ? "critical"
        : percent < 20 ? "low" : "discharging"
    readonly property bool low: cueState === "low" || cueState === "critical"
    readonly property bool critical: cueState === "critical"
    readonly property real restingGlow: cueState === "charging" ? 0.55
        : cueState === "critical" ? 0.34 : 0.28
    readonly property int glowDuration: cueState === "critical" ? 320
        : cueState === "charging" ? 620 : 700
    property bool completed: false
    readonly property color statusGlowColor: charging
        ? HoloniightPalette.accentViolet
        : low
            ? HoloniightPalette.error
            : HoloniightPalette.accentCyan

    visible: present
    width: 40
    height: 24

    Component.onCompleted: completed = true

    function resetCue() {
        glowPulse.stop()
        glowPulse.intensity = 0
        criticalPulse.stop()
        batteryIcon.glyphScale = 1.0
    }

    onCueStateChanged: {
        if (!completed)
            return

        resetCue()
        if (visible && cueState !== "idle") {
            glowPulse.start()
            if (cueState === "critical")
                criticalPulse.start()
        }
    }

    onVisibleChanged: {
        if (completed && !visible)
            resetCue()
    }

    BarIcon {
        id: batteryIcon
        objectName: "batteryIcon"
        anchors.fill: parent
        name: root.low ? "battery_low" : "battery"
        batteryPercent: root.percent
        charging: root.charging
        glowEnabled: root.cueState !== "idle"
        glowOpacity: root.restingGlow + glowPulse.intensity
        glowColor: root.statusGlowColor
        glowBlur: root.charging ? 0.92 : (root.critical ? 0.86 : 0.78)
        glowScale: root.charging ? 1.32 : (root.critical ? 1.28 : 1.22)

        Behavior on batteryPercent {
            NumberAnimation { duration: 250; easing.type: Easing.OutCubic }
        }
    }

    SequentialAnimation {
        id: glowPulse
        property real intensity: 0

        NumberAnimation {
            target: glowPulse
            property: "intensity"
            to: (root.cueState === "critical" ? 0.94 : 0.72) - root.restingGlow
            duration: root.glowDuration
            easing.type: Easing.InOutSine
        }
        NumberAnimation {
            target: glowPulse
            property: "intensity"
            to: 0
            duration: root.glowDuration
            easing.type: Easing.InOutSine
        }
    }

    SequentialAnimation {
        id: criticalPulse

        NumberAnimation {
            target: batteryIcon
            property: "glyphScale"
            to: 1.08
            duration: 260
            easing.type: Easing.InOutSine
        }
        NumberAnimation {
            target: batteryIcon
            property: "glyphScale"
            to: 1.0
            duration: 260
            easing.type: Easing.InOutSine
        }
    }
}

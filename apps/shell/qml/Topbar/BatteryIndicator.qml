import QtQuick
import QtQuick.Effects
import Holonight.Core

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
    readonly property string iconName: charging ? "battery-charging" : "battery-" + 10 * Math.round(percent / 10)
    width: 24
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

    HnIcon {
        id: batteryIcon
        objectName: "batteryIcon"
        anchors.centerIn: parent
        name: root.iconName
        size: 24
        normalColor: root.low ? HoloniightPalette.error : HoloniightPalette.textPrimary
        property real glyphScale: 1
        readonly property bool glowEnabled: root.cueState !== "idle"
        readonly property real glowOpacity: root.restingGlow + glowPulse.intensity
        scale: glyphScale
        layer.enabled: GraphicsInfo.api !== GraphicsInfo.Software && glowEnabled
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowOpacity: batteryIcon.glowOpacity
            shadowColor: root.statusGlowColor
            shadowBlur: root.charging ? 0.92 : (root.critical ? 0.86 : 0.78)
            shadowScale: root.charging ? 1.32 : (root.critical ? 1.28 : 1.22)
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

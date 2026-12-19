import QtQuick
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root
    popupId: "audio"
    implicitWidth: AudioService.available ? 44 : 0
    available: implicitWidth > 0
    enabled: AudioService.available

    Behavior on implicitWidth {
        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
    }

    readonly property int stepSize: 5
    iconName: AudioService.muted
        ? "audio-volume-muted"
        : AudioService.volume >= 67
            ? "audio-volume-high"
        : AudioService.volume >= 34
            ? "audio-volume-medium"
            : "audio-volume-low"

    tooltipTitle: AudioService.muted ? "Audio muted" : "Audio"
    tooltipDescription: AudioService.muted
        ? "Output is muted at " + AudioService.volume + "%. Scroll to adjust volume in " + root.stepSize + "% steps."
        : "Output volume " + AudioService.volume + "%. Scroll to adjust in " + root.stepSize + "% steps."

    HnIcon {
        id: icon
        anchors.centerIn: parent
        name: root.iconName
        size: 24
        normalColor: HoloniightPalette.textPrimary
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        onWheel: wheel => {
            const delta = wheel.angleDelta.y > 0 ? root.stepSize : -root.stepSize
            AudioService.setVolume(Math.max(0, Math.min(100, AudioService.volume + delta)))
        }
    }
}

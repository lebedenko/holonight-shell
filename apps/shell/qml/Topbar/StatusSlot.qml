pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import Holonight.Core
import HolonightShell

Item {
    id: root

    required property string barMonitorName
    default property alias content: visual.data
    property string popupId
    property string iconName
    property alias tooltipTitle: tooltip.title
    property alias tooltipDescription: tooltip.description
    readonly property bool hovered: hover.hovered
    readonly property bool pressed: trigger.pressed
    readonly property bool selected: trigger.isActivePopup
    readonly property real hoverOutlineOpacity: 0.088
    readonly property real hoverShadowOpacity: 0.23
    readonly property real attention: pulse.intensity
    signal activated()

    property bool available: true
    visible: available
    implicitWidth: available ? 44 : 0
    implicitHeight: 44
    enabled: visible

    // A negative count marks the gap between service snapshots.
    property int trackedCount: -1
    property int previousCount: -1
    signal countTransition(int before, int after)
    property bool initialized: false
    Component.onCompleted: {
        previousCount = trackedCount
        initialized = true
    }
    onTrackedCountChanged: {
        if (!initialized)
            return
        if (previousCount >= 0 && trackedCount >= 0 && previousCount !== trackedCount)
            countTransition(previousCount, trackedCount)
        previousCount = trackedCount
    }

    function pulseAttention(): void {
        if (visible)
            pulse.restart()
    }

    onVisibleChanged: {
        if (!visible) {
            pulse.stop()
            pulse.intensity = 0
            tooltip.dismissForClick()
        }
    }

    SequentialAnimation {
        id: pulse
        property real intensity: 0
        NumberAnimation { target: pulse; property: "intensity"; to: 1; duration: 300; easing.type: Easing.InOutSine }
        NumberAnimation { target: pulse; property: "intensity"; to: 0; duration: 900; easing.type: Easing.InOutSine }
    }

    Rectangle {
        id: frame
        anchors.fill: parent
        radius: 7
        readonly property color violet: Qt.alpha(HoloniightPalette.accentViolet, root.attention)
        property color outline: root.selected ? HoloniightPalette.borderActive
            : Qt.alpha(HoloniightPalette.borderActive, root.pressed ? 0.5 : root.hovered ? root.hoverOutlineOpacity : 0)
        property real glow: root.pressed ? 0.36 : root.selected ? 0.26 : root.hovered ? root.hoverShadowOpacity : 0
        color: Qt.alpha(HoloniightPalette.surface, root.pressed ? 0.78 : root.selected ? 0.6 : root.hovered ? 0.5 : 0)
        border.width: 1
        border.color: Qt.tint(outline, violet)
        Behavior on color { ColorAnimation { duration: 120; easing.type: Easing.OutCubic } }
        Behavior on outline { ColorAnimation { duration: 120; easing.type: Easing.OutCubic } }
        Behavior on glow { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }

        layer.enabled: GraphicsInfo.api !== GraphicsInfo.Software && (glow > 0 || root.attention > 0)
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowColor: Qt.tint(HoloniightPalette.accentCyan, frame.violet)
            shadowBlur: 0.58
            shadowOpacity: frame.glow + (0.9 - frame.glow) * root.attention
            shadowScale: 1.02
        }
    }

    Item {
        id: visual
        objectName: "statusContent"
        anchors.fill: parent
        scale: root.pressed ? 0.92 : root.hovered ? 1.04 : 1
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
    }

    HoverHandler { id: hover }

    BarTooltipArea {
        id: tooltip
        barMonitorName: root.barMonitorName
        iconName: "status:" + root.iconName
    }

    StatusPopupTriggerArea {
        id: trigger
        popupId: root.popupId
        barMonitorName: root.barMonitorName
        onActivated: {
            tooltip.dismissForClick()
            root.activated()
        }
    }
}

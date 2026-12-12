pragma ComponentBehavior: Bound
import QtQuick
import HolonightShell

Item {
    id: root

    required property string barMonitorName
    property string title
    property string description
    property string iconName
    property int batteryPercent: 100
    property bool charging: false
    property int signalStrength: 100
    property int showDelay: 450
    property bool anchorToPointerX: false
    property bool dismissOnPointerMovement: false

    property bool blockedUntilExit: false
    property bool revealed: false
    property point revealPosition

    anchors.fill: parent

    HoverHandler {
        id: hoverHandler
        onHoveredChanged: {
            if (hovered) {
                if (TooltipSurface.suppressed)
                    root.blockedUntilExit = true
                if (root.enabled && !root.blockedUntilExit)
                    showTimer.restart()
            } else {
                root.dismissForClick()
                root.blockedUntilExit = false
            }
        }
        onPointChanged: {
            if (!root.dismissOnPointerMovement || !root.revealed)
                return
            const position = root.mapToGlobal(point.position)
            const dx = position.x - root.revealPosition.x
            const dy = position.y - root.revealPosition.y
            if (dx * dx + dy * dy > 16)
                root.dismissForClick()
        }
    }

    onEnabledChanged: {
        if (!enabled)
            dismissForClick()
    }
    onTitleChanged: refreshVisibleTooltip()
    onDescriptionChanged: refreshVisibleTooltip()
    onIconNameChanged: refreshVisibleTooltip()
    onBatteryPercentChanged: refreshVisibleTooltip()
    onChargingChanged: refreshVisibleTooltip()
    onSignalStrengthChanged: refreshVisibleTooltip()

    Timer {
        id: showTimer
        interval: root.showDelay
        onTriggered: {
            if (!root.enabled || !hoverHandler.hovered || root.blockedUntilExit
                    || TooltipSurface.suppressed || root.title.length === 0)
                return
            root.revealPosition = root.mapToGlobal(hoverHandler.point.position)
            root.revealed = true
            root.blockedUntilExit = true
            const anchorX = root.anchorToPointerX ? root.revealPosition.x : root.mapToGlobal(0, 0).x
            TooltipSurface.showFor(root, root.barMonitorName, Math.round(anchorX),
                                   root.anchorToPointerX ? 0 : Math.round(root.width),
                                   root.title, root.description, root.iconName, root.batteryPercent,
                                   root.charging, root.signalStrength)
        }
    }

    Connections {
        target: TooltipSurface
        function onHoversCancelled(output) {
            if (output.length === 0 || output === root.barMonitorName)
                root.dismissForClick()
        }
    }

    function dismissForClick() {
        showTimer.stop()
        if (hoverHandler.hovered)
            blockedUntilExit = true
        revealed = false
        TooltipSurface.hideFor(root)
    }

    function refreshVisibleTooltip() {
        if (revealed)
            TooltipSurface.updateFor(root, title, description, iconName, batteryPercent, charging, signalStrength)
    }
}

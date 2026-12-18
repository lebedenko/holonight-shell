pragma ComponentBehavior: Bound
import QtQuick
import HolonightShell
import "../Tray" as Tray
import "../Utility" as Utility

Item {
    id: root

    required property string barMonitorName
    property list<string> order: BarLayoutPresentation.order
    property list<string> disabled: BarLayoutPresentation.disabled
    property string fillWidth: BarLayoutPresentation.fillWidth
    readonly property var sections: ({
        logo, workspaces, taskbar, active_window: activeWindowSection, spacer,
        player, weather, statuses, systemtray: tray, clock
    })
    readonly property string expanding: fillWidth !== "spacer" && sections[fillWidth].visible
        ? fillWidth : "spacer"

    function join(left: string, right: string): int {
        if (!left || !right || left === "spacer" || right === "spacer")
            return 0
        if (["clock", "systemtray", "statuses"].includes(left) || ["clock", "systemtray"].includes(right))
            return 0
        return ["logo", "workspaces", "taskbar"].includes(left) ? 12 : -12
    }

    // Position existing instances so moving a section retains its popup and hover state.
    readonly property var layout: {
        const ids = order.filter(key => sections[key].visible)
        const result = {}
        let remaining = width
        let previous = ""
        for (const key of ids) {
            const section = sections[key]
            const slope = join(previous, key)
            const overlap = Math.min(Math.abs(slope), section.implicitWidth,
                                     previous ? sections[previous].implicitWidth : 0)
            const edge = slope < 0 ? -overlap : overlap
            const gap = key === "spacer" || previous === "spacer"
            if (previous)
                result[previous].right = gap ? null : edge
            const natural = key === expanding ? 0 : section.implicitWidth
            result[key] = { left: !previous || gap ? null : edge, right: null, width: natural, overlap }
            remaining += overlap - natural
            previous = key
        }
        // Shrink bounded window content before scaling an overfull fixed row.
        const minimum = expanding === "taskbar" ? taskbar.minimumContentWidth
                      : expanding === "active_window" ? activeWindowSection.minimumContentWidth : 0
        for (const key of ["active_window", "taskbar"]) {
            if (remaining >= minimum || key === expanding || !result[key])
                continue
            const limit = key === "taskbar" ? taskbar.minimumContentWidth : activeWindowSection.minimumContentWidth
            const shrink = Math.min(minimum - remaining, Math.max(0, result[key].width - limit))
            result[key].width -= shrink
            remaining += shrink
        }
        if (result[expanding])
            result[expanding].width = Math.max(minimum, remaining)
        let offset = 0
        for (const key of ids) {
            const box = result[key]
            offset -= box.overlap
            box.x = offset
            offset += box.width
        }
        result.total = offset
        return result
    }

    Utility.AppearanceReloadBridge {}

    Item {
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        height: parent.height
        width: root.layout.total
        transformOrigin: Item.Left
        scale: width > root.width ? root.width / width : 1

        LogoSection {
            id: logo
            shown: !root.disabled.includes("logo")
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.logo ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        WorkspaceSection {
            id: workspaces
            shown: !root.disabled.includes("workspaces")
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.workspaces ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        WindowTaskbar {
            id: taskbar
            objectName: "taskbarSection"
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.taskbar ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        ActiveWindowSection {
            id: activeWindowSection
            objectName: "activeWindowSection"
            shown: !root.disabled.includes("active_window")
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.active_window ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        Item {
            id: spacer
            objectName: "activeWindowSpacer"
            visible: root.expanding === "spacer"
            readonly property var sectionGeometry: root.layout.spacer ?? {}
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        MprisSection {
            id: player
            shown: !root.disabled.includes("player")
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.player ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        WeatherSection {
            id: weather
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.weather ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        StatusesSection {
            id: statuses
            shown: !root.disabled.includes("statuses")
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.statuses ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        Tray.TraySection {
            id: tray
            shown: !root.disabled.includes("systemtray")
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.systemtray ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
        ClockSection {
            id: clock
            shown: !root.disabled.includes("clock")
            barMonitorName: root.barMonitorName
            sectionGeometry: root.layout.clock ?? ({ left: 0, right: 0 })
            anchors.verticalCenter: parent.verticalCenter
            x: sectionGeometry.x ?? 0
            width: sectionGeometry.width ?? 0
        }
    }
}

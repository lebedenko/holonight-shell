import QtQuick
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root
    popupId: "battery"
    implicitWidth: BatteryService.present ? 44 : 0
    available: implicitWidth > 0
    enabled: BatteryService.present

    Behavior on implicitWidth {
        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
    }

    readonly property bool low: BatteryService.percent < 20 && BatteryService.discharging
    tooltipTitle: BatteryService.charging
        ? "Charging"
        : BatteryService.fullyCharged
            ? "Charged"
            : root.low
                ? "Low battery"
                : "Battery"
    tooltipDescription: BatteryService.charging || BatteryService.fullyCharged
        ? BatteryService.percent + "% charged"
        : BatteryService.discharging
            ? BatteryService.percent + "% remaining"
            : BatteryService.percent + "% charge"

    iconName: indicator.iconName

    BatteryIndicator {
        id: indicator
        anchors.centerIn: parent
        percent: BatteryService.percent
        charging: BatteryService.charging
        discharging: BatteryService.discharging
        fullyCharged: BatteryService.fullyCharged
        present: BatteryService.present
    }
}

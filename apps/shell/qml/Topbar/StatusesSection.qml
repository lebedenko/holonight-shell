import QtQuick

import HolonightShell

import "../Controls"

BarSection {
    id: root
    sectionGeometry: ({ left: -12, right: 0 })

    required property string barMonitorName
    readonly property int slantCut: 12
    readonly property int contentLeftMargin: 24 + root.slantCut
    readonly property int contentRightMargin: 24 + root.slantCut
    readonly property int inheritedSectionPadding: 8

    property list<string> order: BarLayoutPresentation.statusOrder
    property list<string> disabledStatuses: BarLayoutPresentation.disabledStatuses
    readonly property var widgets: ({
        package_updates: packages, network, bluetooth, storage, headset, audio, battery,
        notifications, keyboard_layout: keyboard
    })

    // Effective visibility includes the parent, so use availability to recover from an empty row.
    readonly property var positions: {
        const offsets = {}
        let offset = 0
        for (const key of order) {
            const widget = widgets[key]
            if (disabledStatuses.includes(key) || !widget.available)
                continue
            offsets[key] = offset
            offset += widget.implicitWidth + 2
        }
        return { offsets, width: Math.max(0, offset - 2) }
    }
    visible: shown && positions.width > 0
    implicitWidth: positions.width > 0 ? contentLeftMargin + positions.width + contentRightMargin : 0

    BarFrame {
        geometry: root.sectionGeometry

        anchors {
            fill: parent
            leftMargin: -root.inheritedSectionPadding
            rightMargin: -root.inheritedSectionPadding
        }
    }

    Item {
        id: statusRow

        anchors {
            left: parent.left
            leftMargin: root.contentLeftMargin - root.inheritedSectionPadding
            right: parent.right
            rightMargin: root.contentRightMargin - root.inheritedSectionPadding
            verticalCenter: parent.verticalCenter
        }
        height: 44

        PackageUpdatesWidget {
            id: packages
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.package_updates !== undefined
            x: root.positions.offsets.package_updates ?? 0
        }

        NetworkWidget {
            id: network
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.network !== undefined
            x: root.positions.offsets.network ?? 0
        }

        BluetoothWidget {
            id: bluetooth
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.bluetooth !== undefined
            x: root.positions.offsets.bluetooth ?? 0
        }

        StorageWidget {
            id: storage
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.storage !== undefined
            x: root.positions.offsets.storage ?? 0
        }

        HeadsetWidget {
            id: headset
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.headset !== undefined
            x: root.positions.offsets.headset ?? 0
        }

        AudioWidget {
            id: audio
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.audio !== undefined
            x: root.positions.offsets.audio ?? 0
        }

        BatteryWidget {
            id: battery
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.battery !== undefined
            x: root.positions.offsets.battery ?? 0
        }

        NotificationsWidget {
            id: notifications
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.notifications !== undefined
            x: root.positions.offsets.notifications ?? 0
        }

        KeyboardLayoutWidget {
            id: keyboard
            barMonitorName: root.barMonitorName
            visible: root.positions.offsets.keyboard_layout !== undefined
            x: root.positions.offsets.keyboard_layout ?? 0
        }
    }

}

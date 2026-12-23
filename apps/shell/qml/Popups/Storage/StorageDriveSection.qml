pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Holonight.Core
import HolonightShell

ColumnLayout {
    id: root

    required property string section
    property bool collapsed: true
    signal toggleCollapsed
    signal revealRequested(Item item)

    property var volumes: []
    property string capacity
    property string driveOperationText
    property string driveErrorText
    property bool driveCanEject
    property bool driveCanPowerOff
    property string driveIcon
    property string driveSubtitle
    readonly property bool multiple: volumes.length > 1
    readonly property var first: volumes[0] ?? ({})
    readonly property string title: first.driveName ?? ""

    // The QML compiler can discard a standalone read of StorageService.count.
    // Subscribe directly so mount and operation changes refresh existing rows.
    function refresh(): void {
        volumes = StorageService.driveVolumes(section);
        capacity = StorageService.driveCapacityText(section);
        driveOperationText = StorageService.driveOperationText(section);
        driveErrorText = StorageService.driveErrorText(section);
        driveCanEject = StorageService.driveCanEject(section);
        driveCanPowerOff = StorageService.driveCanPowerOff(section);
        driveIcon = StorageService.driveIconName(section);
        driveSubtitle = StorageService.driveSubtitle(section);
    }

    onSectionChanged: refresh()
    Connections {
        target: StorageService
        function onChanged() { root.refresh(); }
    }
    Connections {
        target: HolonightTheme
        function onThemeChanged() { root.driveIcon = StorageService.driveIconName(root.section); }
    }

    Layout.fillWidth: true
    spacing: 2

    StorageVolumeCard {
        Layout.fillWidth: true
        device: true
        volume: root.first
        title: root.title
        deviceIcon: root.driveIcon
        deviceMounted: root.volumes.some(record => record.mounted)
        multiple: root.multiple
        collapsed: root.collapsed
        subtitle: [!multiple && volume.name !== title ? volume.name : "", root.driveSubtitle,
                   multiple || !volume.mounted ? root.capacity : ""].filter(Boolean).join(" · ")
        operation: root.driveOperationText || (!multiple ? volume.operationText ?? "" : "")
        error: root.driveErrorText || (!multiple ? volume.errorText ?? "" : "")
        retryTarget: root.driveErrorText ? root.section : volume.targetId ?? ""
        removalEnabled: root.driveCanPowerOff || root.driveCanEject
        onToggleRequested: root.toggleCollapsed()
        onRemoveRequested: {
            if (root.driveCanPowerOff)
                StorageService.powerOff(root.section);
            else if (root.driveCanEject)
                StorageService.eject(root.section);
        }
        onRevealRequested: item => root.revealRequested(item)
    }

    Repeater {
        model: root.multiple && !root.collapsed ? root.volumes.length : 0
        delegate: StorageVolumeCard {
            required property int index
            Layout.fillWidth: true
            Layout.leftMargin: 52
            volume: root.volumes[index] ?? ({})
            title: volume.name ?? ""
            onRemoveRequested: StorageService.unmount(volume.targetId)
            onRevealRequested: item => root.revealRequested(item)
        }
    }
}

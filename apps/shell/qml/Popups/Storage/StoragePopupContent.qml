pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls
import Holonight.Components
import HolonightShell

PopupContentLayout {
    id: root
    alignToPixels: true
    naturalWidth: 480
    contentSpacing: 4

    property Item revealTarget
    function revealFocus(): void {
        if (revealTarget && revealTarget.activeFocus)
            reveal(revealTarget);
    }
    readonly property real targetTop: revealTarget ? contentTop(revealTarget) : 0
    onTargetTopChanged: Qt.callLater(revealFocus)
    onHeightChanged: Qt.callLater(revealFocus)
    onFullBodyHeightChanged: Qt.callLater(revealFocus)

    property var expandedDriveIds: ({})
    onVisibleChanged: {
        if (!visible)
            expandedDriveIds = {};
    }

    readonly property string statusIcon: {
        void HolonightTheme.iconTheme;
        void HolonightTheme.fallbackIconTheme;
        return StorageService.statusIconName();
    }

    function toggleDrive(driveId) {
        const next = Object.assign({}, root.expandedDriveIds);
        if (next[driveId]) {
            delete next[driveId];
        } else {
            next[driveId] = true;
        }
        root.expandedDriveIds = next;
    }

    header: Component {
        PopupHeader {
            extraPreferredWidth: 32
            title: qsTr("Removable Storage")
            subtitle: StorageService.deviceCount === 1 ? qsTr("1 device connected") : qsTr("%1 devices connected").arg(StorageService.deviceCount)
            objectName: "storageHeader"
            iconSource: root.statusIcon
        }
    }

    HnEmptyState {
        objectName: "storageEmptyState"
        Layout.fillWidth: true
        visible: StorageService.deviceCount === 0
        titleText: qsTr("No removable storage")
        descriptionText: qsTr("External drives and USB devices will appear here")

        graphicContent: Component {
            HnIcon {
                objectName: "storageEmptyIcon"
                name: root.statusIcon
                size: 48
                normalColor: HoloniightPalette.textMuted
            }
        }
    }

    // Preserve focused delegates when another drive is plugged in or removed.
    ListModel { id: drives }
    function syncDrives(): void {
        const ids = StorageService.driveIds;
        for (let i = drives.count - 1; i >= 0; --i) {
            if (!ids.includes(drives.get(i).driveId))
                drives.remove(i);
        }
        for (let i = 0; i < ids.length; ++i) {
            let index = i;
            while (index < drives.count && drives.get(index).driveId !== ids[i])
                ++index;
            if (index === drives.count)
                drives.insert(i, { driveId: ids[i] });
            else if (index !== i)
                drives.move(index, i, 1);
        }
    }
    Component.onCompleted: syncDrives()
    Connections {
        target: StorageService
        function onChanged() { root.syncDrives(); }
    }

    Repeater {
        model: drives
        delegate: StorageDriveSection {
            required property string driveId
            section: driveId
            collapsed: !root.expandedDriveIds[section]
            onToggleCollapsed: root.toggleDrive(section)
            onRevealRequested: item => {
                root.revealTarget = item;
                root.reveal(item);
            }
        }
    }
}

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

    Repeater {
        model: StorageService.driveIds
        delegate: StorageDriveSection {
            required property string modelData
            section: modelData
            collapsed: !root.expandedDriveIds[section]
            onToggleCollapsed: root.toggleDrive(section)
            onRevealRequested: item => {
                const view = root.viewportItem;
                const top = item.mapToItem(view.contentItem, 0, 0).y;
                if (top < view.contentY)
                    view.contentY = top;
                else if (top + item.height > view.contentY + view.height)
                    view.contentY = top + item.height - view.height;
            }
        }
    }
}

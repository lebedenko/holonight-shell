pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import HolonightShell
import Holonight.Core
import Holonight.Controls

// A drive and its sole volume share one activation target. The removal button
// is a sibling of the delegate and handles its own activation.
ColumnLayout {
    id: root

    required property var volume
    required property string title
    property bool device: false
    property string deviceIcon: ""
    property bool deviceMounted: mounted
    property bool multiple: false
    property bool collapsed: true
    property string subtitle: ""
    property string operation: volume.operationText ?? ""
    property string error: volume.errorText ?? ""
    property string retryTarget: volume.targetId ?? ""
    property bool removalEnabled: !!volume.canUnmount
    readonly property string target: (device ? volume.driveId : volume.targetId) ?? ""
    readonly property bool mounted: !multiple && !!volume.mounted
    readonly property bool canOpen: !volume.locked && (mounted || !!volume.canMount)
    readonly property bool hasCapacity: mounted && volume.totalBytes > 0 && volume.freeBytes >= 0
    readonly property string volumeState: {
        if (multiple || volume.busy)
            return "";
        if (!canOpen)
            return volume.stateText ?? "";
        return mounted && !hasCapacity ? qsTr("Mounted") : "";
    }
    readonly property string caption: [volumeState, subtitle].filter(Boolean).join(" · ")
    readonly property string actionName: {
        if (multiple)
            return (collapsed ? qsTr("Expand %1") : qsTr("Collapse %1")).arg(title);
        if (canOpen)
            return (mounted ? qsTr("Open %1 in Files") : qsTr("Mount and open %1 in Files")).arg(title);
        return title;
    }

    signal toggleRequested
    signal removeRequested
    signal revealRequested(Item item)

    spacing: 4

    Item {
        Layout.fillWidth: true
        implicitHeight: body.implicitHeight

        Controls.ItemDelegate {
            id: body
            objectName: "storageBody-" + root.target
            anchors.fill: parent
            implicitHeight: Math.max(root.device ? 64 : 36, implicitContentHeight + verticalPadding * 2)
            verticalPadding: root.device ? 10 : 6
            horizontalPadding: 12
            enabled: (root.multiple || root.canOpen) && !root.volume.busy
            hoverEnabled: true
            Accessible.name: [root.actionName, root.caption].filter(Boolean).join(", ")
            onVisualFocusChanged: if (visualFocus) root.revealRequested(body)
            Keys.onReturnPressed: click()
            Keys.onEnterPressed: click()
            onClicked: {
                if (root.multiple)
                    root.toggleRequested();
                else
                    StorageService.openVolume(root.volume.targetId);
            }

            background: Rectangle {
                radius: 8
                color: body.down ? HoloniightPalette.surfaceElevated
                     : body.hovered && body.HnInputInteraction.hoverAllowed ? HoloniightPalette.surfaceHover : "transparent"
                border.width: body.visualFocus ? HnMetrics.focusBorderWidth : 0
                border.color: HoloniightPalette.borderFocus
            }

            contentItem: RowLayout {
                spacing: root.device ? 16 : 8

                Item {
                    visible: root.device
                    Layout.preferredWidth: 36
                    Layout.preferredHeight: 36

                    HnIcon {
                        id: driveIcon
                        objectName: "storageDriveIcon"
                        anchors.centerIn: parent
                        name: root.deviceIcon
                        size: 32
                        iconState: root.deviceMounted ? HnIcon.Active : HnIcon.Normal
                        visible: !hasError
                    }
                    HnIcon {
                        anchors.centerIn: parent
                        visible: driveIcon.hasError
                        name: {
                            void HolonightTheme.iconTheme;
                            void HolonightTheme.fallbackIconTheme;
                            return StorageService.statusIconName();
                        }
                        size: 32
                        iconState: root.deviceMounted ? HnIcon.Active : HnIcon.Normal
                    }
                }

                Rectangle {
                    visible: !root.device
                    implicitWidth: 8
                    implicitHeight: 8
                    radius: 4
                    color: root.mounted ? HoloniightPalette.primary : "transparent"
                    border.color: root.mounted ? HoloniightPalette.primary : HoloniightPalette.borderStrong
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 4

                    HnLabel {
                        id: titleLabel
                        objectName: "storageTitle-" + root.target
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        rawText: root.title
                    }
                    HnLabel {
                        id: details
                        Layout.fillWidth: true
                        visible: root.caption.length > 0
                        elide: Text.ElideRight
                        role: HnTypographyRole.Caption
                        color: HoloniightPalette.textSecondary
                        rawText: root.caption
                    }
                    StorageCapacityBar {
                        objectName: "storageCapacity-" + root.target
                        Layout.fillWidth: true
                        visible: root.hasCapacity
                        usedBytes: root.volume.usedBytes ?? 0
                        totalBytes: root.volume.totalBytes ?? 0
                        freeBytes: root.volume.freeBytes ?? 0
                    }
                }

                Item {
                    visible: removeButton.visible
                    Layout.preferredWidth: removeButton.width
                }
                HnIcon {
                    id: chevron
                    objectName: "storageChevron-" + root.target
                    visible: root.multiple
                    name: root.collapsed ? "chevron-right" : "chevron-down"
                    size: HnMetrics.iconSize(HnControlSize.Normal)
                    normalColor: HoloniightPalette.textSecondary
                    Accessible.ignored: true
                }
            }
        }

        HoverHandler { id: hover }
        Controls.ToolTip.visible: hover.hovered && !removeButton.hovered && Controls.ToolTip.text.length > 0
        Controls.ToolTip.text: [titleLabel.truncated ? root.title : "", details.truncated ? root.caption : "",
                                root.mounted ? root.volume.mountPath : ""].filter(Boolean).join("\n")

        // A disabled button otherwise lets presses through to the delegate.
        MouseArea {
            anchors.fill: removeButton
            enabled: removeButton.visible && !removeButton.enabled
        }

        HnIconButton {
            id: removeButton
            objectName: "storageRemove-" + root.target
            anchors.right: parent.right
            anchors.rightMargin: 12 + (root.multiple ? chevron.width + 16 : 0)
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "media-eject-symbolic"
            icon.color: HoloniightPalette.textSecondary
            visible: root.device ? !!root.volume.supportsRemoval : root.mounted
            enabled: root.removalEnabled && !root.volume.busy
            Accessible.name: (root.device ? qsTr("Safely remove %1") : qsTr("Unmount %1")).arg(root.title)
            Controls.ToolTip.text: Accessible.name
            Controls.ToolTip.visible: hovered
            onVisualFocusChanged: if (visualFocus) root.revealRequested(body)
            onClicked: root.removeRequested()
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: root.device ? 64 : 28
        Layout.rightMargin: 12
        visible: root.operation.length > 0 || root.error.length > 0
        spacing: 8

        HnLabel {
            Layout.fillWidth: true
            rawText: root.operation || root.error
            wrapMode: Text.Wrap
            role: HnTypographyRole.Caption
            color: root.operation ? HoloniightPalette.textSecondary : HoloniightPalette.error
        }
        Controls.Button {
            objectName: "storageRetry-" + root.target
            text: qsTr("Try Again")
            visible: !root.operation && root.error.length > 0
            enabled: !root.volume.busy
            Accessible.name: qsTr("Try Again for %1").arg(root.title)
            onVisualFocusChanged: if (visualFocus) root.revealRequested(this)
            onClicked: StorageService.retry(root.retryTarget)
        }
    }
}

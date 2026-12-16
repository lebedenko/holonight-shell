pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls
import HolonightShell

FocusScope {
    id: root

    property bool presented: false
    property int pending: -1
    property bool committed: false
    readonly property var labels: [qsTr("Lock"), qsTr("Log out"), qsTr("Suspend"), qsTr("Restart"), qsTr("Shut down")]
    readonly property var icons: ["system-lock-screen-symbolic", "system-log-out-symbolic", "weather-clear-night-symbolic",
        "system-reboot-symbolic", "system-shutdown-symbolic"]
    readonly property var questions: ["", qsTr("Log out of this session?"), "", qsTr("Restart this computer?"),
        qsTr("Shut down your computer?")]

    function enabledTiles() {
        const items = [];
        for (let i = 0; i < tiles.count; ++i) {
            const tile = tiles.itemAt(i);
            if (tile && tile.enabled)
                items.push(tile);
        }
        return items;
    }

    function activate(index: int): void {
        if (!presented || committed)
            return;
        if (index === 0 || index === 2) {
            commit(index);
        } else {
            pending = index;
            focusButton(cancelButton);
        }
    }

    function commit(index: int): void {
        if (!presented || committed)
            return;
        committed = true;
        SessionOverlaySurface.commit(index);
    }

    function cancel(): void {
        const origin = tiles.itemAt(pending);
        pending = -1;
        const target = origin && origin.enabled ? origin : enabledTiles()[0];
        if (target)
            focusButton(target);
    }

    function focusButton(button: Item): void {
        button.forceActiveFocus(Qt.TabFocusReason);
    }

    function revealButton(button: Item): void {
        const y = button.mapToItem(flick.contentItem, 0, 0).y;
        if (y < flick.contentY)
            flick.contentY = y;
        else if (y + button.height > flick.contentY + flick.height)
            flick.contentY = Math.min(flick.contentHeight - flick.height, y + button.height - flick.height);
    }

    function handleKey(key: int, modifiers: int, autoRepeat: bool, button: Controls.Button): bool {
        switch (key) {
        case Qt.Key_Escape:
            if (!autoRepeat) {
                if (pending >= 0)
                    cancel();
                else
                    SessionOverlaySurface.dismiss();
            }
            break;
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_Space:
            if (!autoRepeat)
                button.clicked();
            break;
        case Qt.Key_Tab:
        case Qt.Key_Backtab: {
            const confirmation = confirmButton.enabled ? [cancelButton, confirmButton]
                : [cancelButton];
            const order = pending >= 0 ? confirmation : enabledTiles().concat([closeButton]);
            const step = key === Qt.Key_Backtab || (modifiers & Qt.ShiftModifier) ? -1 : 1;
            focusButton(order[(order.indexOf(button) + step + order.length) % order.length]);
            break;
        }
        case Qt.Key_Left:
        case Qt.Key_Right:
        case Qt.Key_H:
        case Qt.Key_L:
        case Qt.Key_Home:
        case Qt.Key_End: {
            if (pending >= 0)
                break;
            const order = enabledTiles();
            const index = order.indexOf(button);
            const backward = key === Qt.Key_Left || key === Qt.Key_H;
            let next = index < 0 ? (backward ? order.length - 1 : 0)
                : (index + (backward ? -1 : 1) + order.length) % order.length;
            if (key === Qt.Key_Home)
                next = 0;
            else if (key === Qt.Key_End)
                next = order.length - 1;
            focusButton(order[next]);
            break;
        }
        default:
            return false;
        }
        return true;
    }

    function focusFirstTile(): void {
        if (presented && pending < 0 && !committed) {
            const first = enabledTiles()[0];
            if (first)
                focusButton(first);
        }
    }

    onPresentedChanged: {
        if (presented) {
            committed = false;
            pending = -1;
            Qt.callLater(root.focusFirstTile);
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "black"
        opacity: root.presented ? 0.6 : 0
        Behavior on opacity { NumberAnimation { duration: root.presented ? 160 : 110 } }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: mouse => {
            const pos = panel.mapFromItem(root, mouse.x, mouse.y);
            if (!panel.contains(pos))
                SessionOverlaySurface.dismiss();
        }
    }

    component SessionButton: Controls.Button {
        id: button
        Keys.onPressed: event => {
            event.accepted = root.handleKey(event.key, event.modifiers, event.isAutoRepeat, button);
        }
        onActiveFocusChanged: {
            if (activeFocus)
                root.revealButton(button);
        }
    }

    Rectangle {
        id: panel
        anchors.centerIn: parent
        width: Math.max(0, Math.min(640, root.width - 24))
        height: Math.max(0, Math.min(body.implicitHeight + 48, root.height - 24))
        radius: 16
        color: HoloniightPalette.surfaceRaised
        border.color: HoloniightPalette.borderPassive
        opacity: root.presented ? 1 : 0
        enabled: root.presented && !root.committed
        Behavior on opacity { NumberAnimation { duration: root.presented ? 160 : 110 } }

        Flickable {
            id: flick
            objectName: "sessionScroll"
            anchors.fill: parent
            anchors.margins: 24
            clip: true
            contentWidth: width
            contentHeight: body.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            Controls.ScrollBar.vertical: Controls.ScrollBar {}

            ColumnLayout {
                id: body
                width: flick.width
                spacing: 20

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    visible: root.pending < 0

                    HnAvatar {
                        id: avatar
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        // Leave room for the ring's antialiasing at the scroll viewport edge.
                        Layout.topMargin: 1
                        source: SystemInfoService.avatarSource
                        fallbackSource: "qrc:/HolonightShell/qml/Authentication/user-avatar.svg"
                        Connections {
                            target: SystemInfoService
                            function onProfileChanged() {
                                avatar.source = "";
                                avatar.source = SystemInfoService.avatarSource;
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        HnLabel {
                            Layout.fillWidth: true
                            text: SystemInfoService.realName || SystemInfoService.userName || qsTr("Unknown user")
                            font.bold: true
                            font.pointSize: 16
                            elide: Text.ElideRight
                        }
                        HnLabel {
                            text: qsTr("Session")
                            color: HoloniightPalette.textSecondary
                        }
                    }

                    HnHeaderCloseButton {
                        id: closeButton
                        objectName: "sessionClose"
                        Layout.alignment: Qt.AlignTop
                        icon.width: HnMetrics.iconSize(HnControlSize.Normal)
                        icon.height: HnMetrics.iconSize(HnControlSize.Normal)
                        Keys.onPressed: event => {
                            event.accepted = root.handleKey(event.key, event.modifiers, event.isAutoRepeat, closeButton);
                        }
                        onActiveFocusChanged: {
                            if (activeFocus)
                                root.revealButton(closeButton);
                        }
                        onClicked: SessionOverlaySurface.dismiss()
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 18
                    visible: root.pending < 0

                    Repeater {
                        id: tiles
                        model: root.labels.length
                        SessionButton {
                            id: tile
                            required property int index
                            objectName: "sessionTile" + index
                            width: Math.min(104, body.width)
                            height: 104
                            padding: 6
                            enabled: index === 0 ? SessionService.lockerAvailable
                                : index === 1 ? SessionService.logoutSupported : true
                            text: root.labels[index]
                            onClicked: root.activate(index)

                            background: Rectangle {
                                radius: 12
                                color: tile.activeFocus || tile.hovered ? HoloniightPalette.surfaceElevated : HoloniightPalette.surface
                                border.color: tile.activeFocus ? HoloniightPalette.selectionIndicator : HoloniightPalette.borderPassive
                                border.width: tile.activeFocus ? 2 : 1
                            }

                            contentItem: ColumnLayout {
                                spacing: 8
                                HnIcon {
                                    Layout.alignment: Qt.AlignHCenter
                                    source: root.icons[tile.index]
                                    size: 32
                                    normalColor: tile.enabled ? HoloniightPalette.textPrimary : HoloniightPalette.textSecondary
                                }
                                HnLabel {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    wrapMode: Text.Wrap
                                    opacity: tile.enabled ? 1 : 0.6
                                    text: tile.text
                                }
                            }
                        }
                    }
                }

                Grid {
                    Layout.alignment: Qt.AlignHCenter
                    columns: body.width >= navigationHint.width + selectHint.width + closeHint.width + 2 * columnSpacing ? 3 : 1
                    columnSpacing: 16
                    rowSpacing: 8
                    visible: root.pending < 0

                    HnLabeledKeyHint {
                        id: navigationHint
                        keyGroups: [[Qt.Key_Left], [Qt.Key_Right]]
                        description: qsTr("Navigate")
                    }
                    HnLabeledKeyHint {
                        id: selectHint
                        keyGroups: [[Qt.Key_Return]]
                        description: qsTr("Select")
                    }
                    HnLabeledKeyHint {
                        id: closeHint
                        keyGroups: [[Qt.Key_Escape]]
                        description: qsTr("Close")
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    visible: root.pending >= 0

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 56
                        Layout.preferredHeight: 56
                        radius: width / 2
                        color: Qt.alpha(HoloniightPalette.error, 0.2)

                        HnIcon {
                            anchors.centerIn: parent
                            source: root.icons[root.pending] || ""
                            size: 32
                            normalColor: HoloniightPalette.error
                        }
                    }

                    HnLabel {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        font.bold: true
                        font.pointSize: 16
                        text: root.questions[root.pending] || ""
                    }

                    HnLabel {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        color: HoloniightPalette.textSecondary
                        text: qsTr("Make sure you have saved your work before continuing.")
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: body.width >= 240 ? 2 : 1
                    columnSpacing: 10
                    rowSpacing: 10
                    visible: root.pending >= 0

                    SessionButton {
                        id: cancelButton
                        objectName: "sessionCancel"
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.minimumHeight: 44
                        text: qsTr("Cancel")
                        onClicked: root.cancel()

                        background: HnButtonSurface {
                            cornerRadius: 8
                            focusVisible: cancelButton.visualFocus
                            color: cancelButton.hovered ? HoloniightPalette.surfaceHover : HoloniightPalette.surface
                            border.width: cancelButton.visualFocus ? HnMetrics.focusBorderWidth : 1
                            border.color: cancelButton.visualFocus ? HoloniightPalette.borderFocus : HoloniightPalette.borderPassive
                        }
                    }

                    SessionButton {
                        id: confirmButton
                        objectName: "sessionConfirm"
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.minimumHeight: 44
                        text: root.labels[root.pending] || ""
                        enabled: root.pending !== 1 || SessionService.logoutSupported
                        palette.buttonText: HoloniightPalette.onError
                        onClicked: root.commit(root.pending)

                        background: HnButtonSurface {
                            cornerRadius: 8
                            focusVisible: confirmButton.visualFocus
                            color: confirmButton.enabled
                                ? Qt.alpha(HoloniightPalette.error, confirmButton.hovered ? 1 : 0.8)
                                : HoloniightPalette.surfaceHover
                        }
                    }
                }

                HnLabeledKeyHint {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.maximumWidth: body.width
                    visible: root.pending >= 0
                    keyGroups: [[Qt.Key_Escape]]
                    description: qsTr("Return to session actions")
                }
            }
        }
    }
}

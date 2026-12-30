pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import Holonight.Core
import Holonight.Controls
import HolonightShell

HnSearchField {
    id: root

    property bool clipboardMode: false
    signal modeRequested(bool clipboard)
    signal moveSelection(int delta)
    signal launchRequested()
    signal closeRequested()

    objectName: "launcherSearchField"
    sizeRole: HnControlSize.Hero
    text: root.clipboardMode ? ClipboardHistory.query : LauncherService.query
    focus: true

    leadingContent: Component {
        Controls.ToolButton {
            objectName: "launcherModeButton"
            text: root.clipboardMode ? qsTr("Clipboard") : qsTr("Apps")
            focusPolicy: Qt.NoFocus
            onClicked: modeMenu.open()
        }
    }

    Loader {
        id: modeMenu
        active: false
        readonly property Controls.Menu menu: item as Controls.Menu

        function open(): void {
            active = true
            menu.open()
        }

        sourceComponent: Controls.Menu {
            parent: root
            objectName: "launcherModeMenu"
            y: root.height
            onClosed: root.forceInputFocus()

            Controls.MenuItem {
                text: qsTr("Apps")
                checkable: true
                checked: !root.clipboardMode
                onTriggered: root.modeRequested(false)
            }

            Controls.MenuItem {
                text: qsTr("Clipboard")
                checkable: true
                checked: root.clipboardMode
                onTriggered: root.modeRequested(true)
            }
        }
    }

    function forceInputFocus(): void {
        root.forceActiveFocus()
    }

    function clearInput(): void {
        modeMenu.menu?.close()
        root.clear()
    }

    onTextChanged: {
        if (root.clipboardMode) {
            if (ClipboardHistory.query !== root.text)
                ClipboardHistory.query = root.text
        } else if (LauncherService.query !== root.text) {
            LauncherService.setQuery(root.text)
        }
    }

    Connections {
        target: LauncherService

        function onQueryChanged(): void {
            if (!root.clipboardMode && root.text !== LauncherService.query)
                root.text = LauncherService.query
        }
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Down && (event.modifiers & Qt.AltModifier)) {
            modeMenu.open()
            event.accepted = true
        } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Tab) {
            root.moveSelection(1)
            event.accepted = true
        } else if (event.key === Qt.Key_Up || event.key === Qt.Key_Backtab) {
            root.moveSelection(-1)
            event.accepted = true
        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            root.launchRequested()
            event.accepted = true
        } else if (event.key === Qt.Key_Escape) {
            if (root.length > 0)
                root.clear()
            else
                root.closeRequested()
            event.accepted = true
        }
    }
}

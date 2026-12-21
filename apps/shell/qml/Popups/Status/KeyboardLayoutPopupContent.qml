pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import HolonightShell

PopupContentLayout {
    id: root

    focus: true
    property int cursor: 0
    property bool choosing: false
    readonly property bool interactive: KeyboardLayoutService.canSwitch && !KeyboardLayoutService.pending

    Component.onCompleted: {
        cursor = Math.max(0, KeyboardLayoutService.activeIndex)
        KeyboardLayoutService.refresh()
    }

    function choose(index: int): void {
        if (!interactive || index < 0 || index >= rows.count)
            return
        choosing = true
        KeyboardLayoutService.selectLayout(index)
    }

    Connections {
        target: KeyboardLayoutService
        function onSelectionSucceeded(): void {
            if (root.choosing)
                StatusPopupSurface.hide()
        }
        function onLayoutsChanged(): void {
            if (root.cursor >= KeyboardLayoutService.layouts.length)
                root.cursor = Math.max(0, KeyboardLayoutService.activeIndex)
        }
    }

    HnNavigation {
        id: navigation
        active: root.activeFocus
        vimNavigation: HnInputPreferences.vimNavigation
    }

    Keys.onEscapePressed: StatusPopupSurface.hide()
    Keys.onPressed: event => {
        if (event.modifiers === Qt.NoModifier && [Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space].includes(event.key)) {
            root.choose(root.cursor)
            event.accepted = true
            return
        }
        const intent = navigation.interpret(event.key, event.text, event.modifiers)
        if (!intent.consumed || !rows.count)
            return
        event.accepted = true
        if (intent.command <= HnNavigation.Pending || intent.command >= HnNavigation.Parent)
            return
        const row = rows.itemAt(0)
        root.cursor = navigation.target(root.cursor, intent, rows.count, 1, viewportItem.height,
                                        row.height + contentSpacing)
        const item = rows.itemAt(root.cursor)
        if (!item)
            return
        const top = item.mapToItem(viewportItem.contentItem, 0, 0).y
        viewportItem.contentY = Math.max(0, Math.min(top, Math.max(viewportItem.contentY,
                                         top + item.height - viewportItem.height)))
    }

    header: Component {
        PopupHeader {
            extraPreferredWidth: 32
            title: qsTr("Keyboard Layout")
            iconSource: "input-keyboard-symbolic"
            subtitle: KeyboardLayoutService.layoutName
            trailingContent: HnLabel {
                role: HnTypographyRole.Heading
                rawText: KeyboardLayoutService.layoutCode
            }
        }
    }

    PopupSectionLabel {
        rawText: qsTr("LAYOUTS")
    }

    Repeater {
        id: rows
        model: KeyboardLayoutService.layouts.length

        delegate: Controls.ItemDelegate {
            id: row
            required property int index
            readonly property var layoutInfo: KeyboardLayoutService.layouts[index]
            objectName: "layoutRow" + index
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            highlighted: index === KeyboardLayoutService.activeIndex
            Accessible.selected: highlighted
            enabled: root.interactive
            text: layoutInfo ? layoutInfo.name + "  ·  " + layoutInfo.code : ""
            icon.name: highlighted ? "object-select-symbolic" : ""
            onClicked: root.choose(index)

            Binding {
                target: row
                property: "keyboardCursor"
                when: "keyboardCursor" in row
                value: root.activeFocus && root.HnInputInteraction.keyboardInput && root.cursor === row.index
            }
        }
    }

    HnLabel {
        objectName: "layoutMessage"
        Layout.fillWidth: true
        visible: rawText.length > 0
        role: HnTypographyRole.Caption
        wrapMode: Text.Wrap
        color: KeyboardLayoutService.error ? HoloniightPalette.error : HoloniightPalette.textSecondary
        rawText: KeyboardLayoutService.pending ? qsTr("Switching layout…") : KeyboardLayoutService.error
    }
}

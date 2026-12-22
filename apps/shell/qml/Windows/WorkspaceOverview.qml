import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import HolonightShell

FocusScope {
    id: root

    focus: true
    readonly property var overview: WorkspacePresentation.overview
    readonly property var workspaces: overview.workspaces
    readonly property var selectedWorkspace: workspaces.find(card => card.key === workspaceKey)
    readonly property var windowRows: overview.membership
        ? (selectedWorkspace?.windows ?? []) : overview.otherWindows
    readonly property bool showOtherWindows: overview.membership && overview.otherWindows.length > 0
    readonly property var navigableWindows: showOtherWindows ? windowRows.concat(overview.otherWindows) : windowRows
    property string workspaceKey: ""
    property string windowId: ""
    property bool windowNavigation: false

    function requestVisiblePreviews(): void {
        if (!OverviewThumbnails.active)
            return
        const preferred = []
        const others = []
        for (let i = 0; i < workspaceRepeater.count; ++i) {
            const card = workspaceRepeater.itemAt(i)
            if (!card || !card.visible)
                continue
            const top = card.mapToItem(scroller.contentItem, 0, 0).y
            if (top >= scroller.contentY + scroller.height || top + card.height <= scroller.contentY)
                continue
            const workspace = workspaces[i]
            const ids = workspace.key === workspaceKey ? preferred : others
            for (const window of workspace.windows)
                ids.push(window.id)
        }
        OverviewThumbnails.setWindows(preferred.concat(others))
    }

    Timer {
        id: previewUpdate
        interval: 0
        onTriggered: root.requestVisiblePreviews()
    }

    Connections {
        target: OverviewThumbnails
        function onActiveChanged() { previewUpdate.restart() }
    }

    function chooseWorkspace(key: string): void {
        workspaceKey = key
        if (!navigableWindows.some(window => window.id === windowId))
            windowId = ""
    }

    function activateWorkspace(card: var): void {
        if (card?.actionable && WorkspacePresentation.activateOverviewWorkspace(card.id, card.slot))
            WindowSurface.hide()
    }

    function activateWindow(window: var): void {
        if (window && WorkspacePresentation.activateOverviewWindow(window.id, window.workspaceId))
            WindowSurface.hide()
    }

    function reveal(item: Item): void {
        if (!item)
            return
        const top = item.mapToItem(scroller.contentItem, 0, 0).y
        const target = Math.max(top + item.height - scroller.height, Math.min(scroller.contentY, top))
        scroller.contentY = Math.max(0, Math.min(target, scroller.contentHeight - scroller.height))
    }

    function move(dx: int, dy: int): void {
        const items = windowNavigation ? navigableWindows : workspaces
        if (items.length === 0)
            return

        const index = windowNavigation
            ? items.findIndex(window => window.id === windowId)
            : items.findIndex(card => card.key === workspaceKey)
        const columns = windowNavigation ? windowsGrid.columns : workspaceGrid.columns
        let next = 0
        if (index >= 0) {
            const rowStart = Math.floor(index / columns) * columns
            next = dy === 0
                ? Math.max(rowStart, Math.min(index + dx, rowStart + columns - 1, items.length - 1))
                : Math.max(0, Math.min(index + dy * columns, items.length - 1))
            if (dy !== 0 && Math.floor(next / columns) === Math.floor(index / columns))
                next = index
        }

        if (windowNavigation) {
            windowId = items[next].id
            reveal(next < windowRows.length ? windowRepeater.itemAt(next)
                                            : otherRepeater.itemAt(next - windowRows.length))
        } else {
            chooseWorkspace(items[next].key)
            reveal(workspaceRepeater.itemAt(next))
        }
    }

    onOverviewChanged: {
        // Reconcile both selections against the same revision, even during a move.
        const cards = overview.workspaces
        if (windowNavigation && windowId && overview.membership) {
            const owner = cards.find(card => card.windows.some(window => window.id === windowId))
            if (owner)
                workspaceKey = owner.key
        }
        const selected = cards.find(card => card.key === workspaceKey)
        if (!selected)
            workspaceKey = ""
        if (!selected?.windows.some(window => window.id === windowId)
                && !overview.otherWindows.some(window => window.id === windowId))
            windowId = ""
        previewUpdate.restart()
    }
    onWorkspaceKeyChanged: previewUpdate.restart()

    Component.onCompleted: {
        const initial = workspaces.find(card => card.focused)
            ?? workspaces.find(card => card.active && card.output === WindowSurface.screenName)
            ?? workspaces.find(card => card.active) ?? workspaces[0]
        chooseWorkspace(initial?.key ?? "")
        previewUpdate.restart()
        forceActiveFocus()
    }

    Keys.onPressed: event => {
        switch (event.key) {
        case Qt.Key_Escape:
            WindowSurface.hide()
            break
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            windowNavigation = !windowNavigation
            if (windowNavigation && !windowId)
                move(0, 0)
            else if (!windowNavigation)
                reveal(workspaceRepeater.itemAt(workspaces.findIndex(card => card.key === workspaceKey)))
            break
        case Qt.Key_Left:
        case Qt.Key_H:
            move(-1, 0)
            break
        case Qt.Key_Right:
        case Qt.Key_L:
            move(1, 0)
            break
        case Qt.Key_Up:
        case Qt.Key_K:
            move(0, -1)
            break
        case Qt.Key_Down:
        case Qt.Key_J:
            move(0, 1)
            break
        case Qt.Key_Return:
        case Qt.Key_Enter:
            if (windowNavigation)
                activateWindow(navigableWindows.find(window => window.id === windowId))
            else
                activateWorkspace(selectedWorkspace)
            break
        default:
            return
        }
        event.accepted = true
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.42)

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            onClicked: WindowSurface.hide()
        }
    }

    Rectangle {
        id: panel
        objectName: "workspaceOverviewPanel"
        anchors.centerIn: parent
        readonly property real preferredWidth: root.overview.membership ? 1180
            : Math.max(470, 32 + 170 * Math.max(root.workspaces.length, root.windowRows.length))
        width: Math.min(1180, preferredWidth, Math.max(0, root.width - 32))
        height: Math.min(body.implicitHeight + 32, Math.max(0, root.height - 32))
        radius: 16
        color: HoloniightPalette.surface
        border.color: HoloniightPalette.borderPassive

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }

        ColumnLayout {
            id: body
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12

            Text {
                text: qsTr("Workspace overview")
                color: HoloniightPalette.textPrimary
                font.pixelSize: 18
                font.bold: true
            }

            Flickable {
                id: scroller
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: contentHeight
                Layout.minimumHeight: 0
                contentWidth: width
                contentHeight: content.implicitHeight
                boundsBehavior: Flickable.StopAtBounds
                onContentYChanged: previewUpdate.restart()
                onHeightChanged: previewUpdate.restart()
                clip: true

                Controls.ScrollBar.vertical: Controls.ScrollBar {
                    policy: Controls.ScrollBar.AsNeeded
                }

                ColumnLayout {
                    id: content
                    width: Math.max(0, scroller.width - 12)
                    spacing: 12

                    Item {
                        id: workspaceGrid
                        onCellHeightChanged: previewUpdate.restart()
                        Layout.fillWidth: true
                        readonly property int spacing: 10
                        readonly property int columns: Math.max(1, Math.min(5, Math.floor((width + spacing) / 170)))
                        readonly property real cellWidth: (width - (columns - 1) * spacing) / columns
                        readonly property real cellHeight: root.overview.membership ? Math.round(cellWidth * 0.58) + 42 : 56
                        implicitHeight: Math.max(0, Math.ceil(root.workspaces.length / columns) * (cellHeight + spacing) - spacing)

                        Repeater {
                            id: workspaceRepeater
                            model: root.workspaces

                            delegate: Rectangle {
                                id: card
                                required property int index
                                required property var modelData
                                readonly property bool selected: root.workspaceKey === modelData.key
                                readonly property var windows: modelData.windows
                                readonly property var spatial: windows.filter(window => window.rect.width > 0)
                                readonly property var symbolic: windows.filter(window => window.rect.width <= 0)
                                Component.onCompleted: previewUpdate.restart()

                                x: (index % workspaceGrid.columns) * (width + workspaceGrid.spacing)
                                y: Math.floor(index / workspaceGrid.columns) * (height + workspaceGrid.spacing)
                                width: workspaceGrid.cellWidth
                                height: workspaceGrid.cellHeight
                                radius: 10
                                color: selected ? HoloniightPalette.surfaceRaised : HoloniightPalette.surface
                                border.width: selected && !root.windowNavigation ? 2 : 1
                                border.color: selected && !root.windowNavigation
                                    ? HoloniightPalette.borderActive : HoloniightPalette.borderPassive

                                Accessible.role: Accessible.Button
                                Accessible.name: modelData.name
                                Accessible.onPressAction: root.activateWorkspace(modelData)

                                MouseArea {
                                    anchors.fill: parent
                                    enabled: card.modelData.actionable
                                    onClicked: root.activateWorkspace(card.modelData)
                                }

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 6

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 6

                                        Text {
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                            text: card.modelData.name
                                            color: HoloniightPalette.textPrimary
                                            font.bold: true
                                        }
                                        Text {
                                            visible: card.modelData.active
                                            text: qsTr("Active")
                                            color: HoloniightPalette.textPrimary
                                            font.pixelSize: 11
                                        }
                                        Text {
                                            visible: card.modelData.countKnown && card.windows.length > 0
                                            text: card.windows.length === 1 ? qsTr("1 window") : qsTr("%n windows", "", card.windows.length)
                                            color: HoloniightPalette.textPrimary
                                            opacity: 0.74
                                            font.pixelSize: 11
                                        }
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        visible: card.modelData.output.length > 0
                                        text: card.modelData.output
                                        elide: Text.ElideRight
                                        color: HoloniightPalette.textPrimary
                                        opacity: 0.72
                                        font.pixelSize: 10
                                    }

                                    Rectangle {
                                        id: diagram
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        visible: root.overview.membership
                                        radius: 6
                                        color: HoloniightPalette.surfaceRaised
                                        clip: true

                                        Text {
                                            anchors.centerIn: parent
                                            visible: card.modelData.empty && card.windows.length === 0
                                            text: qsTr("Empty")
                                            color: HoloniightPalette.textPrimary
                                            opacity: 0.65
                                        }

                                        Item {
                                            id: arrangement
                                            readonly property real availableHeight: card.symbolic.length
                                                ? diagram.height * 0.64 : diagram.height
                                            width: Math.min(diagram.width, availableHeight * card.modelData.aspect)
                                            height: width / card.modelData.aspect
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            y: (availableHeight - height) / 2

                                            Repeater {
                                                model: card.spatial
                                                delegate: WindowTile {
                                                    required property var modelData
                                                    window: modelData
                                                    preview: true
                                                    x: modelData.rect.x * arrangement.width
                                                    y: modelData.rect.y * arrangement.height
                                                    width: modelData.rect.width * arrangement.width
                                                    height: modelData.rect.height * arrangement.height
                                                }
                                            }
                                        }

                                        Grid {
                                            id: symbols
                                            anchors.bottom: parent.bottom
                                            width: diagram.width
                                            height: card.spatial.length ? diagram.height - arrangement.availableHeight : diagram.height
                                            columns: Math.max(1, Math.ceil(Math.sqrt(card.symbolic.length)))
                                            spacing: 2
                                            readonly property int rowsNeeded: Math.max(1, Math.ceil(card.symbolic.length / columns))

                                            Repeater {
                                                model: card.symbolic
                                                delegate: WindowTile {
                                                    required property var modelData
                                                    window: modelData
                                                    preview: true
                                                    width: (symbols.width + symbols.spacing) / symbols.columns - symbols.spacing
                                                    height: Math.max(1, (symbols.height + symbols.spacing) / symbols.rowsNeeded - symbols.spacing)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Text {
                        visible: root.overview.membership ? !!root.selectedWorkspace : true
                        text: root.overview.membership
                            ? qsTr("Windows in %1").arg(root.selectedWorkspace?.name ?? "") : qsTr("All windows")
                        color: HoloniightPalette.textPrimary
                        font.bold: true
                    }

                    Item {
                        id: windowsGrid
                        Layout.fillWidth: true
                        visible: root.windowRows.length > 0
                        readonly property int spacing: 6
                        readonly property int columns: root.overview.membership ? 1 : Math.max(1, Math.floor((width + spacing) / 175))
                        readonly property real cellWidth: (width - (columns - 1) * spacing) / columns
                        readonly property int cellHeight: 38
                        implicitHeight: Math.max(0, Math.ceil(root.windowRows.length / columns) * (cellHeight + spacing) - spacing)

                        Repeater {
                            id: windowRepeater
                            model: root.windowRows
                            delegate: WindowTile {
                                required property int index
                                required property var modelData
                                window: modelData
                                selected: root.windowNavigation && root.windowId === modelData.id
                                x: (index % windowsGrid.columns) * (width + windowsGrid.spacing)
                                y: Math.floor(index / windowsGrid.columns) * (height + windowsGrid.spacing)
                                width: windowsGrid.cellWidth
                                height: windowsGrid.cellHeight
                            }
                        }
                    }

                    Text {
                        visible: root.showOtherWindows
                        text: qsTr("Other windows")
                        color: HoloniightPalette.textPrimary
                        font.bold: true
                    }

                    Column {
                        Layout.fillWidth: true
                        visible: root.showOtherWindows
                        spacing: 6

                        Repeater {
                            id: otherRepeater
                            model: root.overview.membership ? root.overview.otherWindows : []
                            delegate: WindowTile {
                                required property var modelData
                                window: modelData
                                selected: root.windowNavigation && root.windowId === modelData.id
                                width: parent.width
                                height: 38
                            }
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: qsTr("Tab  Switch between workspaces and windows   ·   Enter  Activate   ·   Esc  Close")
                wrapMode: Text.WordWrap
                color: HoloniightPalette.textPrimary
                opacity: 0.74
                font.pixelSize: 11
            }
        }
    }

    component WindowTile: Rectangle {
        id: tile
        objectName: "workspaceWindowTile-" + window.id
        required property var window
        property bool selected: false
        property bool preview: false
        readonly property string title: window.title || qsTr("Window")

        clip: true
        radius: 5
        color: HoloniightPalette.surface
        border.width: selected ? 2 : 1
        border.color: selected ? HoloniightPalette.borderActive : HoloniightPalette.borderPassive

        Accessible.role: Accessible.Button
        Accessible.name: title
        Accessible.onPressAction: root.activateWindow(window)

        MouseArea {
            anchors.fill: parent
            onClicked: root.activateWindow(tile.window)
        }

        Image {
            id: thumbnail
            anchors.fill: parent
            anchors.margins: 1
            source: tile.preview ? OverviewThumbnails.frameUrl(tile.window.id, OverviewThumbnails.revision) : ""
            cache: false
            fillMode: Image.PreserveAspectFit
            visible: status === Image.Ready
        }

        RowLayout {
            visible: !thumbnail.visible
            anchors.fill: parent
            anchors.margins: 4
            spacing: 5

            AppWindowIcon {
                visible: tile.width >= 16 && tile.height >= 16
                appId: tile.window.appId
                iconName: LauncherService.iconForAppId(appId)
                Layout.preferredWidth: Math.min(18, tile.width - 8, tile.height - 8)
                Layout.preferredHeight: Layout.preferredWidth
            }

            Text {
                Layout.fillWidth: true
                text: tile.title
                font.pixelSize: tile.height < 30 ? 10 : 13
                color: HoloniightPalette.textPrimary
                elide: Text.ElideRight
            }
        }
    }
}

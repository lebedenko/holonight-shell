import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls
import HolonightShell

FocusScope {
    id: root

    focus: true
    readonly property var overview: WorkspacePresentation.overview
    readonly property var desktop: WorkspacePresentation.desktopLayout
    readonly property var workspaces: overview.workspaces
    readonly property var selectedWorkspace: workspaces.find(card => card.key === workspaceKey)
    readonly property var windowRows: overview.membership
        ? (selectedWorkspace?.windows ?? []) : overview.otherWindows
    readonly property bool showOtherWindows: overview.membership && overview.otherWindows.length > 0
    readonly property var navigableWindows: showOtherWindows ? windowRows.concat(overview.otherWindows) : windowRows
    readonly property bool interactive: overview.interactive
    readonly property bool portrait: height > width
    property string inspectedKey: ""
    property string inspectedId: ""
    readonly property var inspectedCard: workspaces.find(card => card.key === inspectedKey) ?? selectedWorkspace
    readonly property var listed: interactive ? (inspectedCard?.windows ?? []) : windowRows
    readonly property var inspected: interactive
        ? (listed.concat(overview.otherWindows).find(entry => entry.id === inspectedId) ?? listed[0]) : null

    function inspect(key: string, id: string): void {
        if (!interactive || movingWindow)
            return
        dwell.stop()
        if (inspectedKey !== key)
            inspector.contentY = 0
        inspectedKey = key
        inspectedId = id
    }

    Timer {
        id: dwell
        interval: 200
        property string key
        onTriggered: {
            if (!root.inspected || root.inspectedCard?.key !== key)
                root.inspect(key, "")
        }
    }

    onInspectedChanged: previewUpdate.restart()
    property string workspaceKey: ""
    property string windowId: ""
    property int actionIndex: 0
    function manage(entry: var, command: int): void {
        if (!movingWindow && entry && command >= 0)
            WorkspacePresentation.manageOverviewWindow(entry.id, entry.workspaceId, command)
        actionIndex = 0
    }

    property bool windowNavigation: false

    // Keep the selection intact until the compositor commits a new owner.
    property var movingWindow: null
    property string destinationId: ""
    property double pendingSerial: 0
    property var drop: null
    property bool placementAccepted: false
    readonly property double topology: desktop.topology ?? 0
    onTopologyChanged: {
        if (pointer?.sourceWindow || dragging)
            cancelMove()
    }
    onDesktopChanged: previewUpdate.restart()
    property bool dragging: false
    readonly property var selectedWindow: navigableWindows.find(window => window.id === windowId)

    function cancelMove(): void {
        confirmation.stop()
        pendingSerial = 0
        drop = null
        placementAccepted = false
        dragging = false
        movingWindow = null
        destinationId = ""
        pointer.sourceWindow = null
    }

    function submitMove(): void {
        if (!movingWindow || pendingSerial || !destinationId || (!drop && destinationId === movingWindow.workspaceId))
            return
        dragging = false
        pendingSerial = drop
            ? WorkspacePresentation.placeOverviewWindow(movingWindow.id, movingWindow.workspaceId, destinationId,
                drop.output, drop.topology, drop.point)
            : WorkspacePresentation.moveOverviewWindow(movingWindow.id, movingWindow.workspaceId, destinationId)
        if (pendingSerial)
            confirmation.restart()
        else
            cancelMove()
    }

    function reconcileMove(cards: var): void {
        const source = cards.find(card => card.id === movingWindow.workspaceId)
        const target = cards.find(card => card.id === destinationId)
        if (pendingSerial && drop && !placementAccepted) {
            if (!cards.some(card => card.windows.some(entry => entry.id === movingWindow.id)))
                cancelMove()
            return
        }
        if (pendingSerial && target?.windows.some(window => window.id === movingWindow.id)) {
            workspaceKey = target.key
            windowId = movingWindow.id
            windowNavigation = true
            cancelMove()
            inspect(workspaceKey, windowId)
            Qt.callLater(() => reveal(workspaceRepeater.itemAt(workspaces.findIndex(card => card.key === workspaceKey))))
        } else if (!source?.windows.some(window => window.id === movingWindow.id && (window.movable || desktop.placements?.[window.id]?.policy))
                   || (destinationId && !target)) {
            cancelMove()
        }
    }

    Timer {
        id: confirmation
        interval: 2000
        onTriggered: {
            root.cancelMove()
            feedback.restart()
        }
    }

    Timer {
        id: feedback
        interval: 2000
    }

    Connections {
        target: WorkspacePresentation
        function onPlacementFinished(serial: double, accepted: bool) {
            if (serial !== root.pendingSerial || !root.drop)
                return
            if (!accepted) {
                root.cancelMove()
                feedback.restart()
                return
            }
            root.placementAccepted = true
            root.reconcileMove(root.workspaces)
        }
        function onMoveRejected(serial: double) {
            if (serial === root.pendingSerial)
                root.cancelMove()
        }
    }

    Connections {
        target: WindowSurface
        function onDismissed() { root.cancelMove() }
    }

    function previewEdge(card: var, rect: var): int {
        const size = card.desktopItem
        return Math.ceil(Screen.devicePixelRatio * (rect
            ? Math.max(size.width * rect.width, size.height * rect.height)
            : Math.max(card.width, card.height)))
    }

    function requestVisiblePreviews(): void {
        if (!OverviewThumbnails.active)
            return
        const preferred = []
        const edges = {}
        if (interactive && inspected)
            preferred.push(inspected.id)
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
            for (const window of workspace.windows) {
                if (interactive) {
                    const rect = desktop.placements?.[window.id]?.rect
                    edges[window.id] = previewEdge(card, rect)
                }
                if (!interactive && window.movable && window.id === windowId && workspace.key === workspaceKey)
                    preferred.unshift(window.id)
                else
                    ids.push(window.id)
            }
        }
        OverviewThumbnails.setPreviewSizes(edges, interactive ? (inspected?.id ?? "") : "")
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
        if (!movingWindow && card?.actionable && WorkspacePresentation.activateOverviewWorkspace(card.id, card.slot))
            WindowSurface.hide()
    }

    function activateWindow(window: var): void {
        if (!movingWindow && window && WorkspacePresentation.activateOverviewWindow(window.id, window.workspaceId))
            WindowSurface.hide()
    }

    function reveal(item, viewport = scroller) {
        if (!item)
            return
        const top = item.mapToItem(viewport.contentItem, 0, 0).y
        const target = Math.max(top + item.height - viewport.height, Math.min(viewport.contentY, top))
        viewport.contentY = Math.max(0, Math.min(target, viewport.contentHeight - viewport.height))
    }

    function move(dx: int, dy: int): void {
        if (interactive && windowNavigation && selectedWindow && !movingWindow && dx) {
            actionIndex = (actionIndex + dx + 3) % 3
            inspect(workspaceKey, windowId)
            return
        }
        actionIndex = 0
        const browseWindows = windowNavigation && !movingWindow
        const items = browseWindows ? navigableWindows : workspaces
        if (items.length === 0)
            return

        const index = browseWindows
            ? items.findIndex(window => window.id === windowId)
            : items.findIndex(card => movingWindow ? card.id === destinationId : card.key === workspaceKey)
        const columns = browseWindows ? windowsGrid.columns : workspaceGrid.columns
        if (!browseWindows && root.interactive && columns === 1 && dx) {
            dy = dx
            dx = 0
        }
        let next = 0
        if (index >= 0) {
            const rowStart = Math.floor(index / columns) * columns
            next = dy === 0
                ? Math.max(rowStart, Math.min(index + dx, rowStart + columns - 1, items.length - 1))
                : Math.max(0, Math.min(index + dy * columns, items.length - 1))
            if (dy !== 0 && Math.floor(next / columns) === Math.floor(index / columns))
                next = index
        }

        if (browseWindows) {
            windowId = items[next].id
            inspect(workspaceKey, windowId)
            Qt.callLater(() => reveal(next < windowRows.length ? windowRepeater.itemAt(next)
                : otherRepeater.itemAt(next - windowRows.length), interactive ? inspector : scroller))
        } else {
            if (movingWindow)
                destinationId = items[next].id
            else
                chooseWorkspace(items[next].key)
            reveal(workspaceRepeater.itemAt(next))
        }
    }

    onOverviewChanged: {
        // Reconcile both selections against the same revision, even during a move.
        actionIndex = 0
        const cards = overview.workspaces
        if (movingWindow)
            reconcileMove(cards)
        else if (pointer?.sourceWindow && !cards.some(card => card.id === pointer.sourceWindow.workspaceId
                 && card.windows.some(window => window.id === pointer.sourceWindow.id && (window.movable || desktop.placements?.[window.id]?.policy))))
            pointer.sourceWindow = null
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
    onWindowIdChanged: {
        if (selectedWindow?.movable)
            previewUpdate.restart()
    }

    Component.onCompleted: {
        const initial = workspaces.find(card => card.focused)
            ?? workspaces.find(card => card.active && card.output === WindowSurface.screenName)
            ?? workspaces.find(card => card.active) ?? workspaces[0]
        chooseWorkspace(initial?.key ?? "")
        previewUpdate.restart()
        forceActiveFocus()
    }

    Keys.onPressed: event => {
        if ((pendingSerial || pointer.sourceWindow) && event.key !== Qt.Key_Escape) {
            event.accepted = true
            return
        }
        if (actionIndex && selectedWindow && (event.key === Qt.Key_Enter || event.key === Qt.Key_Return || event.key === Qt.Key_Space)) {
            manage(selectedWindow, actionIndex === 1 ? selectedWindow.toggleCommand : selectedWindow.closeCommand)
            event.accepted = true
            return
        }
        if (![Qt.Key_Left, Qt.Key_Right, Qt.Key_H, Qt.Key_L].includes(event.key))
            actionIndex = 0
        switch (event.key) {
        case Qt.Key_Escape:
            if (movingWindow || pointer.sourceWindow)
                cancelMove()
            else
                WindowSurface.hide()
            break
        case Qt.Key_M:
            if (!movingWindow && windowNavigation && selectedWindow?.movable) {
                feedback.stop()
                movingWindow = selectedWindow
                destinationId = movingWindow.workspaceId
                reveal(workspaceRepeater.itemAt(workspaces.findIndex(card => card.id === destinationId)))
            }
            break
        case Qt.Key_Tab:
        case Qt.Key_Backtab:
            if (movingWindow)
                break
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
            if (movingWindow)
                submitMove()
            else if (windowNavigation)
                activateWindow(selectedWindow)
            else
                activateWorkspace(selectedWorkspace)
            break
        default:
            return
        }
        inspect(workspaceKey, windowNavigation ? windowId : "")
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
        width: root.interactive ? root.width * 0.85 : Math.min(1180, preferredWidth, Math.max(0, root.width - 32))
        height: root.interactive ? root.height * 0.85 : Math.min(body.implicitHeight + 32, Math.max(0, root.height - 32))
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
                font.pointSize: 13.5
                font.bold: true
            }

            GridLayout {
                columns: root.portrait ? 1 : 2
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 0

                Flickable {
                    id: scroller
                    objectName: "workspaceScroller"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredHeight: root.interactive ? 72 : contentHeight
                    Layout.preferredWidth: 72
                    Layout.minimumWidth: 0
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
                            readonly property int rows: Math.max(1, Math.ceil(root.workspaces.length / columns))
                            readonly property int columns: {
                                if (!root.interactive)
                                    return Math.max(1, Math.min(5, Math.floor((width + spacing) / 170)))
                                let best = 1
                                let largest = 0
                                const count = root.workspaces.length
                                if (count === 4 && !root.portrait)
                                    return 2
                                for (let c = 1; c <= count && c * 160 <= width + spacing; ++c) {
                                    const w = (width + spacing) / c - spacing - 16
                                    const h = (scroller.height + spacing) / Math.ceil(count / c) - spacing - 58
                                    const size = Math.min(w / (root.desktop.aspect ?? 1.78), Math.max(100, h))
                                    if (size > largest || (size === largest && Math.ceil(count / c) < Math.ceil(count / best))) {
                                        largest = size
                                        best = c
                                    }
                                }
                                return best
                            }
                            readonly property real cellWidth: (width - (columns - 1) * spacing) / columns
                            readonly property real cellHeight: root.interactive
                                ? Math.max(158, Math.floor((scroller.height + spacing) / rows) - spacing)
                                : root.overview.membership ? Math.round(cellWidth * 0.58) + 42 : 56
                            implicitHeight: Math.max(0, Math.ceil(root.workspaces.length / columns) * (cellHeight + spacing) - spacing)

                            Repeater {
                                id: workspaceRepeater
                                model: root.workspaces

                                delegate: Rectangle {
                                    id: card
                                    readonly property alias desktopItem: arrangement
                                    readonly property alias diagramItem: diagram
                                    HoverHandler {
                                        enabled: root.interactive
                                        onHoveredChanged: {
                                            if (hovered && !root.movingWindow && !pointer.sourceWindow) {
                                                dwell.key = card.modelData.key
                                                dwell.restart()
                                            } else if (dwell.key === card.modelData.key) {
                                                dwell.stop()
                                            }
                                        }
                                    }
                                    required property int index
                                    required property var modelData
                                    objectName: "workspaceCard-" + modelData.id
                                    readonly property bool candidate: !!root.movingWindow && !!modelData.id
                                        && modelData.id !== root.movingWindow.workspaceId
                                    readonly property bool targeted: root.dragging ? modelData.id === root.destinationId : candidate && modelData.id === root.destinationId
                                    readonly property bool selected: root.workspaceKey === modelData.key
                                    readonly property var windows: modelData.windows
                                    readonly property var placements: root.desktop.placements
                                    // childAt() follows child order even when z changes.
                                    readonly property var spatial: placements
                                        ? windows.filter(window => !!placements[window.id])
                                            .sort((a, b) => placements[a.id].stack - placements[b.id].stack)
                                        : windows.filter(window => window.rect.width > 0)
                                    readonly property var symbolic: windows.filter(window => placements
                                        ? !placements[window.id] : window.rect.width <= 0)
                                    Component.onCompleted: previewUpdate.restart()

                                    x: (index % workspaceGrid.columns) * (width + workspaceGrid.spacing)
                                    y: Math.floor(index / workspaceGrid.columns) * (height + workspaceGrid.spacing)
                                    width: workspaceGrid.cellWidth
                                    height: workspaceGrid.cellHeight
                                    radius: 10
                                    color: selected ? HoloniightPalette.surfaceRaised : HoloniightPalette.surface
                                    border.width: targeted ? HnMetrics.focusBorderWidth : selected && !root.windowNavigation ? 2 : 1
                                    border.color: targeted ? HoloniightPalette.borderFocus
                                        : candidate || (selected && !root.windowNavigation)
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
                                                font.pointSize: 8.25
                                            }
                                            Text {
                                                visible: card.modelData.countKnown && card.windows.length > 0
                                                text: card.windows.length === 1 ? qsTr("1 window") : qsTr("%n windows", "", card.windows.length)
                                                color: HoloniightPalette.textPrimary
                                                opacity: 0.74
                                                font.pointSize: 8.25
                                            }
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            visible: card.modelData.output.length > 0
                                            text: card.modelData.output
                                            elide: Text.ElideRight
                                            color: HoloniightPalette.textPrimary
                                            opacity: 0.72
                                            font.pointSize: 7.5
                                        }

                                        Rectangle {
                                            id: diagram
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            visible: root.overview.membership
                                            radius: 6
                                            color: HoloniightPalette.surfaceRaised
                                            clip: true

                                            Item {
                                                id: arrangement
                                                readonly property real availableHeight: card.symbolic.length
                                                    ? diagram.height * 0.64 : diagram.height
                                                readonly property real aspect: root.desktop.aspect ?? card.modelData.aspect
                                                // Leave room for rounding at the diagram clip, including fractional scales.
                                                readonly property int inset: card.placements ? 1 : 0
                                                width: Math.max(0, Math.min(diagram.width - 2 * inset, (availableHeight - 2 * inset) * aspect))
                                                height: width / aspect
                                                x: Math.round((diagram.width - width) / 2)
                                                y: Math.round((availableHeight - height) / 2)

                                                Repeater {
                                                    model: root.desktop.monitors?.length ?? 1
                                                    delegate: Rectangle {
                                                        id: monitor
                                                        required property int index
                                                        objectName: "workspaceMonitor-" + card.modelData.id + "-" + index
                                                        readonly property rect region: root.desktop.monitors?.[index] ?? Qt.rect(0, 0, 1, 1)
                                                        // Round shared clip edges together to keep the one-unit outline intact.
                                                        x: Math.round(region.x * arrangement.width)
                                                        y: Math.round(region.y * arrangement.height)
                                                        width: Math.round(region.right * arrangement.width) - x
                                                        height: Math.round(region.bottom * arrangement.height) - y
                                                        color: "transparent"
                                                        readonly property bool destination: root.dragging && card.targeted && root.drop?.index === index
                                                        border.width: destination ? HnMetrics.focusBorderWidth : card.placements ? 1 : 0
                                                        border.color: destination ? HoloniightPalette.borderFocus : HoloniightPalette.borderPassive
                                                        // Clip the previews independently. A maximized or spanning
                                                        // window must never paint over the monitor outline.
                                                        Item {
                                                            id: monitorClip
                                                            anchors.fill: parent
                                                            anchors.margins: monitor.border.width
                                                            clip: true

                                                            Text {
                                                                objectName: "workspaceEmpty-" + card.modelData.id + "-" + monitor.index
                                                                anchors.centerIn: parent
                                                                visible: card.placements ? !card.spatial.some(window => {
                                                                    const r = card.placements[window.id].rect
                                                                    const m = monitor.region
                                                                    return r.x < m.right && r.right > m.x && r.y < m.bottom && r.bottom > m.y
                                                                }) : card.modelData.empty && card.windows.length === 0
                                                                text: qsTr("Empty")
                                                                color: HoloniightPalette.textPrimary
                                                                opacity: 0.65
                                                            }

                                                            Repeater {
                                                                model: card.spatial.length
                                                                delegate: WindowTile {
                                                                    required property int index
                                                                    window: card.spatial[index]
                                                                    readonly property var placement: card.placements?.[window.id]
                                                                    readonly property rect frame: placement?.rect ?? window.rect
                                                                    x: frame.x * arrangement.width - monitor.x - monitorClip.x
                                                                    y: frame.y * arrangement.height - monitor.y - monitorClip.y
                                                                    width: frame.width * arrangement.width
                                                                    height: frame.height * arrangement.height
                                                                    visible: x < monitorClip.width && x + width > 0
                                                                        && y < monitorClip.height && y + height > 0
                                                                    exposed: x + width <= monitorClip.width && x + width - 70 >= 0
                                                                        && y >= 0 && y + 36 <= monitorClip.height
                                                                        && !card.spatial.slice(index + 1).some(other => {
                                                                            const r = card.placements?.[other.id]?.rect ?? other.rect
                                                                            return r.x < frame.right && r.right > frame.right - 70 / arrangement.width
                                                                                && r.y < frame.y + 36 / arrangement.height && r.bottom > frame.y
                                                                        })
                                                                    preview: visible
                                                                    Accessible.ignored: !!placement
                                                                }
                                                            }
                                                        }
                                                    }
                                                }
                                                Rectangle {
                                                    visible: root.dragging && card.targeted && !!root.drop
                                                    readonly property rect outline: visible ? root.drop.outline : Qt.rect(0, 0, 0, 0)
                                                    x: outline.x
                                                    y: outline.y
                                                    width: outline.width
                                                    height: outline.height
                                                    color: HoloniightPalette.primary
                                                    opacity: 0.45
                                                    border.color: HoloniightPalette.borderFocus
                                                    border.width: HnMetrics.focusBorderWidth
                                                }
                                            }

                                            Grid {
                                                id: symbols
                                                anchors.bottom: parent.bottom
                                                width: diagram.width
                                                height: card.placements || card.spatial.length ? diagram.height - arrangement.availableHeight : diagram.height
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

                    }
                }

                ColumnLayout {
                    id: pane
                    visible: root.interactive
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 0
                    Layout.minimumHeight: 0
                    Layout.preferredWidth: root.portrait ? 72 : 28
                    Layout.preferredHeight: root.portrait ? 28 : 72
                    spacing: 8

                    Text {
                        Layout.fillWidth: true
                        text: qsTr("Workspace %1").arg(root.inspectedCard?.name ?? "")
                        elide: Text.ElideRight
                        color: HoloniightPalette.textPrimary
                        font.bold: true
                    }

                    WindowTile {
                        visible: !!root.inspected
                        window: root.inspected ?? ({ id: "", appId: "", title: "" })
                        preview: true
                        enlarged: true
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(pane.height * 0.38, pane.width * 0.65)
                        Layout.minimumHeight: 0
                    }

                    RowLayout {
                        visible: !!root.inspected
                        AppWindowIcon {
                            appId: root.inspected?.appId ?? ""
                            iconName: LauncherService.iconForAppId(appId)
                            Layout.preferredWidth: 22
                            Layout.preferredHeight: 22
                        }
                        Flickable {
                            id: titleScroller
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(64, pane.height * 0.15)
                            contentHeight: fullTitle.implicitHeight
                            contentWidth: width
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            Controls.ScrollBar.vertical: Controls.ScrollBar {}
                            Text {
                                id: fullTitle
                                width: Math.max(0, parent.width - 10)
                                text: root.inspected?.title ?? ""
                                textFormat: Text.PlainText
                                wrapMode: Text.Wrap
                                color: HoloniightPalette.textPrimary
                                onTextChanged: titleScroller.contentY = 0
                            }
                        }
                    }

                    Flickable {
                        id: inspector
                        objectName: "workspaceInspector"
                        clip: true
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 0
                        contentWidth: width
                        contentHeight: details.implicitHeight
                        boundsBehavior: Flickable.StopAtBounds
                        Controls.ScrollBar.vertical: Controls.ScrollBar {}

                        ColumnLayout {
                            id: details
                            parent: root.interactive ? inspector.contentItem : content
                            width: Math.max(0, parent.width - 12)
                            Layout.fillWidth: true
                            spacing: 8

                            Text {
                                visible: root.overview.membership ? !!root.inspectedCard : true
                                text: root.interactive ? (root.listed.length ? qsTr("Windows") : qsTr("Empty")) : root.overview.membership
                                    ? qsTr("Windows in %1").arg(root.inspectedCard?.name ?? "") : qsTr("All windows")
                                color: HoloniightPalette.textPrimary
                                font.bold: true
                            }

                            Item {
                                id: windowsGrid
                                objectName: "workspaceWindowList"
                                Layout.fillWidth: true
                                visible: root.listed.length > 0
                                readonly property int spacing: 6
                                readonly property int columns: root.overview.membership ? 1 : Math.max(1, Math.floor((width + spacing) / 175))
                                readonly property real cellWidth: (width - (columns - 1) * spacing) / columns
                                readonly property int cellHeight: 38
                                implicitHeight: Math.max(0, Math.ceil(root.listed.length / columns) * (cellHeight + spacing) - spacing)

                                Repeater {
                                    id: windowRepeater
                                    model: root.listed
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
                }
            }

            Flow {
                id: hints
                objectName: "workspaceKeyHints"
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 12
                visible: root.interactive
                readonly property bool browsing: !root.movingWindow && !feedback.running
                readonly property bool choosing: !!root.movingWindow && !root.dragging && !root.pendingSerial

                Text {
                    visible: text.length > 0
                    width: Math.min(implicitWidth, hints.width)
                    text: root.pendingSerial ? qsTr("Moving window…")
                        : root.dragging && root.topology ? qsTr("Drop on a monitor to place or a workspace header to move")
                        : root.dragging ? qsTr("Drop on another workspace")
                        : feedback.running ? qsTr("The compositor did not confirm the move.") : ""
                    wrapMode: Text.WordWrap
                    color: HoloniightPalette.textSecondary
                }
                HnLabeledKeyHint {
                    visible: hints.browsing && !root.actionIndex
                    keyGroups: [[Qt.Key_Tab]]
                    description: root.windowNavigation ? qsTr("Workspaces") : qsTr("Windows")
                }
                HnLabeledKeyHint {
                    visible: hints.browsing && root.windowNavigation && !root.actionIndex
                    keyGroups: [[Qt.Key_Up], [Qt.Key_Down]]
                    description: qsTr("Windows")
                }
                HnLabeledKeyHint {
                    visible: hints.browsing && root.windowNavigation && !!root.selectedWindow
                    keyGroups: [[Qt.Key_Left], [Qt.Key_Right]]
                    description: root.actionIndex ? qsTr("Change action") : qsTr("Actions")
                }
                HnLabeledKeyHint {
                    objectName: "workspaceMoveHint"
                    visible: hints.browsing && root.windowNavigation && !root.actionIndex && !!root.selectedWindow?.movable
                    keyGroups: [[Qt.Key_M]]
                    description: qsTr("Move")
                }
                HnLabeledKeyHint {
                    visible: hints.choosing
                    keyGroups: [[Qt.Key_Left], [Qt.Key_Up], [Qt.Key_Down], [Qt.Key_Right],
                                [Qt.Key_H], [Qt.Key_J], [Qt.Key_K], [Qt.Key_L]]
                    description: qsTr("Choose workspace")
                }
                HnLabeledKeyHint {
                    objectName: "workspaceEnterHint"
                    visible: hints.browsing || hints.choosing
                    keyGroups: [[Qt.Key_Return]]
                    description: hints.choosing ? qsTr("Move")
                        : root.actionIndex === 2 ? qsTr("Close window")
                        : root.actionIndex === 1 ? (root.selectedWindow?.minimized ? qsTr("Restore window") : qsTr("Minimize window"))
                        : qsTr("Activate")
                }
                HnLabeledKeyHint {
                    objectName: "workspaceEscapeHint"
                    visible: !root.pendingSerial && !feedback.running
                    keyGroups: [[Qt.Key_Escape]]
                    description: root.movingWindow ? qsTr("Cancel") : qsTr("Close")
                }
            }

            Text {
                visible: !root.interactive
                Layout.fillWidth: true
                text: qsTr("Tab  Switch between workspaces and windows   ·   Enter  Activate   ·   Esc  Close")
                wrapMode: Text.WordWrap
                color: HoloniightPalette.textPrimary
                opacity: 0.74
                font.pointSize: 8.25
            }
        }
    }

    // Hold the grab outside the repeaters so a snapshot refresh can rebuild tiles.
    MouseArea {
        id: pointer
        anchors.fill: parent
        enabled: !!root.topology || root.overview.membership && root.workspaces.some(card => card.windows.some(window => window.movable))
        property var sourceWindow: null
        property point origin
        property point grab
        preventStealing: true

        function tileAt(xPos: real, yPos: real): var {
            const viewport = root.interactive && inspector.contains(mapToItem(inspector, xPos, yPos)) ? inspector : scroller
            const pos = mapToItem(viewport, xPos, yPos)
            if (!viewport.contains(pos))
                return null
            let item = viewport.contentItem
            while (item) {
                const local = mapToItem(item, xPos, yPos)
                item = item.childAt(local.x, local.y)
                if (item instanceof WindowTile)
                    return (item as WindowTile).overControls(mapToItem(item, xPos, yPos)) ? null : item
            }
            return null
        }

        function updateTarget(): void {
            const pos = mapToItem(workspaceGrid, mouseX, mouseY)
            const card = workspaceGrid.childAt(pos.x, pos.y)
            const index = card ? root.workspaces.findIndex((workspace, i) => workspaceRepeater.itemAt(i) === card) : -1
            const id = root.workspaces[index]?.id ?? ""
            root.drop = null
            root.destinationId = ""
            if (!id || !scroller.contains(mapToItem(scroller, mouseX, mouseY)))
                return
            const target = workspaceRepeater.itemAt(index)
            if (!root.topology || mapToItem(target.diagramItem, mouseX, mouseY).y < 0) {
                if (sourceWindow.movable && id !== sourceWindow.workspaceId)
                    root.destinationId = id
                return
            }
            const layout = root.desktop
            const placement = layout.placements?.[sourceWindow.id]
            if (!placement?.policy)
                return
            const scene = target.desktopItem
            const local = mapToItem(scene, mouseX, mouseY)
            const u = local.x / scene.width
            const v = local.y / scene.height
            const monitor = layout.monitors.findIndex(r => u >= r.x && u < r.right && v >= r.y && v < r.bottom)
            const output = layout.outputs[monitor]
            if (!output || output.usable.width <= 0 || output.usable.height <= 0)
                return
            const bounds = layout.bounds
            const area = output.usable
            const region = layout.monitors[monitor]
            let w = placement.rect.width * bounds.width
            let h = placement.rect.height * bounds.height
            let x = bounds.x + u * bounds.width - grab.x * w
            let y = bounds.y + v * bounds.height - grab.y * h
            if (placement.policy === 4) {
                const tile = placement.tiles[output.id]
                if (!tile)
                    return
                x = tile.x
                y = tile.y
                w = tile.width
                h = tile.height
            } else if (placement.policy === 3) {
                x = bounds.x + region.x * bounds.width
                y = bounds.y + region.y * bounds.height
                w = region.width * bounds.width
                h = region.height * bounds.height
            } else {
                if (placement.policy === 2) {
                    w = area.width
                    h = area.height
                }
                x = Math.max(area.x, Math.min(x, area.right - w))
                y = Math.max(area.y, Math.min(y, area.bottom - h))
            }
            root.destinationId = id
            root.drop = { index: monitor, output: output.id, topology: root.topology,
                point: Qt.point(Math.round(x), Math.round(y)),
                outline: Qt.rect((x - bounds.x) * scene.width / bounds.width, (y - bounds.y) * scene.height / bounds.height,
                    w * scene.width / bounds.width, h * scene.height / bounds.height) }
        }

        onPressed: mouse => {
            const tile = tileAt(mouse.x, mouse.y)
            const window = tile?.window
            if (!window || (!window.movable && !root.desktop.placements?.[window.id]?.policy) || root.movingWindow) {
                mouse.accepted = false
                return
            }
            dwell.stop()
            const pos = mapToItem(tile, mouse.x, mouse.y)
            grab = tile.preview && !tile.enlarged ? Qt.point(pos.x / tile.width, pos.y / tile.height) : Qt.point(0.5, 0.5)
            sourceWindow = window
            origin = Qt.point(mouse.x, mouse.y)
        }
        onPositionChanged: mouse => {
            if (!sourceWindow)
                return
            if (!root.dragging && Math.abs(mouse.x - origin.x) + Math.abs(mouse.y - origin.y)
                    >= Application.styleHints.startDragDistance) {
                feedback.stop()
                root.movingWindow = sourceWindow
                root.dragging = true
            }
            if (root.dragging)
                updateTarget()
        }
        onCanceled: { if (sourceWindow) root.cancelMove() }
        onReleased: mouse => {
            if (!sourceWindow)
                return
            if (root.dragging) {
                updateTarget()
                if (root.destinationId)
                    root.submitMove()
                else
                    root.cancelMove()
            } else if (tileAt(mouse.x, mouse.y)?.window?.id === sourceWindow.id) {
                root.activateWindow(sourceWindow)
            }
            sourceWindow = null
        }

        Timer {
            interval: 16
            repeat: true
            running: root.dragging
            onTriggered: {
                const pos = pointer.mapToItem(scroller, pointer.mouseX, pointer.mouseY)
                if (pos.x < 0 || pos.x > scroller.width)
                    return
                const delta = pos.y < 36 ? -12 : pos.y > scroller.height - 36 ? 12 : 0
                if (delta) {
                    scroller.contentY = Math.max(0, Math.min(scroller.contentY + delta, scroller.contentHeight - scroller.height))
                    pointer.updateTarget()
                }
            }
        }
    }

    Loader {
        active: root.dragging && !root.drop
        x: pointer.mouseX + 12
        y: pointer.mouseY + 12
        width: 150
        height: 90
        sourceComponent: WindowTile {
            window: root.movingWindow ?? ({ id: "", appId: "", title: "" })
            preview: true
            enabled: false
        }
    }

    component WindowTile: Rectangle {
        id: tile
        objectName: "workspaceWindowTile-" + window.id
        required property var window
        property bool selected: false
        property bool preview: false
        property bool enlarged: false
        HoverHandler {
            id: tileHover
            enabled: root.interactive && !tile.enlarged
            onHoveredChanged: {
                if (hovered && !pointer.sourceWindow) {
                    const owner = root.workspaces.find(card => card.id === tile.window.workspaceId)
                    root.inspect(owner?.key ?? root.inspectedCard?.key ?? "", tile.window.id)
                }
            }
        }
        property bool exposed: true
        function overControls(pos: point): bool {
            return actions.visible && pos.x >= actions.x && pos.y <= actions.y + actions.height
        }
        readonly property string title: window.title || qsTr("Window")

        clip: true
        radius: 5
        color: HoloniightPalette.surface
        readonly property bool sourceTile: root.movingWindow?.id === window.id
        border.width: sourceTile || (selected && !root.movingWindow) ? 2 : 1
        border.color: sourceTile ? HoloniightPalette.primary : selected && !root.movingWindow ? HoloniightPalette.borderActive : HoloniightPalette.borderPassive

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
            anchors.margins: tile.border.width
            source: tile.preview ? OverviewThumbnails.frameUrl(tile.window.id, OverviewThumbnails.revision) : ""
            cache: false
            fillMode: Image.PreserveAspectFit
            visible: status === Image.Ready
        }

        RowLayout {
            visible: !thumbnail.visible
            anchors.fill: parent
            anchors.margins: 4
            anchors.rightMargin: actions.visible ? 70 : 4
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
                textFormat: Text.PlainText
                font.pointSize: tile.height < 30 ? 7.5 : 9.75
                color: HoloniightPalette.textPrimary
                elide: Text.ElideRight
            }
        }

        Row {
            id: actions
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 3
            visible: root.interactive && !root.movingWindow && !tile.enlarged && tile.exposed
                && tile.width >= 92 && tile.height >= 36 && (tileHover.hovered || tile.selected
                    || (tile.preview && root.windowNavigation && root.windowId === tile.window.id))

            Repeater {
                model: root.interactive && !tile.enlarged ? 2 : 0
                delegate: Controls.ToolButton {
                    required property int index
                    objectName: (index ? "close-" : "toggle-") + tile.window.id
                    readonly property int command: (index ? tile.window.closeCommand : tile.window.toggleCommand) ?? -1
                    enabled: command >= 0
                    width: 31
                    height: 30
                    focusPolicy: Qt.NoFocus
                    text: index ? "×" : tile.window.minimized ? "▢" : "−"
                    Accessible.name: index ? qsTr("Close %1").arg(tile.title)
                        : tile.window.minimized ? qsTr("Restore %1").arg(tile.title) : qsTr("Minimize %1").arg(tile.title)
                    Controls.ToolTip.text: Accessible.name
                    Controls.ToolTip.visible: hovered
                    onClicked: root.manage(tile.window, command)
                    Rectangle {
                        anchors.fill: parent
                        visible: tile.selected && root.actionIndex === parent.index + 1
                        color: "transparent"
                        border.color: HoloniightPalette.borderFocus
                        border.width: HnMetrics.focusBorderWidth
                    }
                }
            }
        }
    }
}

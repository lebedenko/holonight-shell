pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import Holonight.Core
import Holonight.Controls
import HolonightShell
import "../../Tray"

import "../../Utility" as Utility

Item {
    id: root

    Utility.AppearanceReloadBridge {}

    property var menuModel: null
    property var menuClient: null
    property int depth: 0
    property int columnWidth: 244
    property int columnGap: 6
    property int columnCount: 1
    property int columnIndex: 0
    property int columnStep: 1
    property real requestedPanelY: 0
    property var activeSubmenuModel: null
    property real activeSubmenuAnchorY: 0
    property int paddingLeft: 0
    property int paddingTop: 0
    property int maxPanelHeight: root.height
    property bool geometryReady: false
    readonly property int panelPadding: 8
    readonly property real naturalPanelHeight: Math.min(root.maxPanelHeight,
                                                        Math.ceil(menuRows.height + 2 * root.panelPadding))
    readonly property real clampedPanelY: Math.max(0, Math.min(root.requestedPanelY,
                                                               Math.max(0, root.maxPanelHeight - root.naturalPanelHeight)))
    readonly property int nextColumnIndex: {
        var next = root.columnIndex + root.columnStep
        return next >= 0 && next < root.columnCount ? next : root.columnIndex
    }

    property alias panelItem: panel

    readonly property TrayMenuPopup submenu: submenuLoader.status === Loader.Ready
        ? submenuLoader.item as TrayMenuPopup : null

    readonly property var panelBounds: {
        if (!root.geometryReady) {
            return []
        }
        const frame = Qt.rect(panel.x, panel.y, panel.width, panel.height)
        return root.submenu
            ? [frame].concat(root.submenu.panelBounds)
            : [frame]
    }

    function syncSubmenu() {
        const submenu = root.submenu
        if (!submenu) {
            return
        }
        submenu.menuModel = Qt.binding(() => root.activeSubmenuModel)
        submenu.menuClient = root.menuClient
        submenu.depth = root.depth + 1
        submenu.columnWidth = root.columnWidth
        submenu.columnGap = root.columnGap
        submenu.columnCount = Qt.binding(() => root.columnCount)
        submenu.columnIndex = Qt.binding(() => root.nextColumnIndex)
        submenu.columnStep = root.columnStep
        submenu.requestedPanelY = Qt.binding(() => root.activeSubmenuAnchorY - root.panelPadding)
        submenu.paddingLeft = Qt.binding(() => root.paddingLeft)
        submenu.paddingTop = Qt.binding(() => root.paddingTop)
        submenu.maxPanelHeight = Qt.binding(() => root.maxPanelHeight)
        submenu.geometryReady = Qt.binding(() => root.geometryReady)
    }

    implicitWidth: (root.columnWidth * root.columnCount) + ((root.columnCount - 1) * root.columnGap)
    implicitHeight: root.naturalPanelHeight
    focus: true

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: "red"
        border.width: 1
        visible: AppearanceService.debugOverlays
        z: 99999
    }

    Item {
        objectName: "trayMenuPanel"
        anchors.fill: root
        opacity: 0

        NumberAnimation on opacity {
            running: root.geometryReady
            from: 0
            to: 1
            duration: 120
        }

        MultiEffect {
            source: panel
            anchors.fill: panel
            shadowEnabled: true
            shadowColor: HoloniightPalette.accentCyan
            shadowBlur: 0.5
            shadowOpacity: 0.12
            shadowScale: 1.01
            autoPaddingEnabled: true
        }

        HnSurfaceFrame {
            id: panel
            x: root.paddingLeft + (root.columnIndex * (root.columnWidth + root.columnGap))
            y: root.paddingTop + root.clampedPanelY
            width: root.columnWidth
            height: root.naturalPanelHeight
            surfaceRole: HnSurfaceRole.Menu
            fillColor: HoloniightPalette.surfaceRaised
            borderColor: HoloniightPalette.borderPassive
            borderWidth: HnMetrics.borderWidth
        }

        Flickable {
            id: menuList
            objectName: "trayMenuViewport"
            readonly property real horizontalPadding: Math.min(root.panelPadding, Math.max(0, panel.width - 1) / 2)
            readonly property real verticalPadding: Math.min(root.panelPadding, Math.max(0, panel.height - 1) / 2)
            anchors {
                fill: panel
                leftMargin: menuList.horizontalPadding
                rightMargin: menuList.horizontalPadding
                topMargin: menuList.verticalPadding
                bottomMargin: menuList.verticalPadding
            }
            contentWidth: width
            contentHeight: menuRows.height
            clip: interactive
            interactive: contentHeight > height
            flickableDirection: Flickable.VerticalFlick
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: menuRows
                width: menuList.width
                spacing: 1

                Repeater {
                    model: root.menuModel

                    delegate: TrayMenuItem {
                        id: row
                        required property int index

                        width: menuRows.width
                        submenuOpensLeft: root.nextColumnIndex < root.columnIndex

                        onClicked: {
                            if (root.menuClient) {
                                root.menuClient.activateItem(row.itemId)
                            }
                        }

                        onSubmenuRequested: (anchorY) => {
                            root.activeSubmenuAnchorY = anchorY - root.paddingTop
                            root.activeSubmenuModel = root.menuModel ? root.menuModel.submenuAt(row.index) : null
                        }
                    }
                }
            }
        }
    }

    Loader {
        id: submenuLoader
        anchors.fill: root
        active: root.activeSubmenuModel !== null
        source: "TrayMenuPopup.qml"
        onLoaded: root.syncSubmenu()
    }

    Keys.onEscapePressed: {
        if (root.menuClient) {
            root.menuClient.close()
        }
    }
}

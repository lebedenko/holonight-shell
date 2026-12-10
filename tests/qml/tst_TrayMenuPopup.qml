import QtQuick
import QtTest
import Holonight.Core
import Holonight.Controls

import HolonightShell

TestCase {
    id: root

    name: "TrayMenuPopup"
    visible: true
    width: 640
    height: 744
    when: windowShown

    Component {
        id: trayMenuComponent

        TrayMenuPopup {
            width: implicitWidth + 24
            height: maxPanelHeight + 24
            maxPanelHeight: 720
        }
    }

    function menuRows(count) {
        return Array.from({length: count}, (_, index) => ({
            itemId: index, label: "Row " + index, type: "standard", iconName: "",
            itemEnabled: true, itemVisible: true, hasSubmenu: false, toggleType: "", toggleState: 0
        }))
    }

    function test_panel_bounds_data() {
        return [
            {tag: "right", step: 1, index: 0, maxHeight: 480},
            {tag: "left", step: -1, index: 1, maxHeight: 480},
            {tag: "short", step: 1, index: 0, maxHeight: 80}
        ]
    }

    function test_panel_bounds(data) {
        const popup = createTemporaryObject(trayMenuComponent, root, {
            menuModel: menuRows(30), maxPanelHeight: data.maxHeight,
            paddingLeft: 12, paddingTop: 12, columnStep: data.step,
            columnCount: 2, columnIndex: data.index
        })
        verify(popup)
        compare(popup.panelBounds.length, 0)
        popup.geometryReady = true
        const parentPanel = findChild(popup, "trayMenuPanel")
        const parentViewport = findChild(popup, "trayMenuViewport")
        tryCompare(parentPanel, "opacity", 1)
        compare(popup.panelBounds.length, 1)
        const initial = popup.panelBounds[0]
        compare(initial.x, 12 + data.index * (popup.columnWidth + popup.columnGap))
        compare(initial.y, 12)
        parentViewport.contentY = 32

        popup.activeSubmenuAnchorY = 25
        popup.activeSubmenuModel = menuRows(5)
        verify(popup.submenu)
        const submenuPanel = findChild(popup.submenu, "trayMenuPanel")
        verify(submenuPanel.opacity < 1)
        compare(parentPanel.opacity, 1)
        compare(parentViewport.contentY, 32)
        compare(popup.panelBounds[0], initial)
        tryCompare(submenuPanel, "opacity", 1)

        const submenu = popup.panelBounds[1]
        compare(popup.panelBounds[0], initial)
        compare(parentPanel.opacity, 1)
        compare(parentViewport.contentY, 32)
        compare(submenu.x - initial.x, data.step * (popup.columnWidth + popup.columnGap))
        verify(submenu.y + submenu.height <= popup.paddingTop + data.maxHeight)
        if (data.tag === "short")
            compare(submenu.height, data.maxHeight)
    }

    function test_row_fit_data() {
        return [
            {tag: "mixed", count: 5, limit: 720, overflow: false},
            {tag: "exact", count: 5, limit: 0, overflow: false},
            {tag: "one_pixel_over", count: 5, limit: -1, overflow: true},
            {tag: "above_old_cap", count: 18, limit: 720, overflow: false}
        ]
    }

    function test_row_fit(data) {
        const rows = menuRows(data.count)
        rows[1].itemVisible = false
        rows[2].type = "separator"
        const popup = createTemporaryObject(trayMenuComponent, root, {
            menuModel: rows, geometryReady: true
        })
        verify(popup)
        const viewport = findChild(popup, "trayMenuViewport")
        const delegates = viewport.contentItem.children[0].children.filter(child => child.itemId !== undefined)
        compare(delegates.length, data.count)
        const [first, hidden, separator, next] = delegates
        const last = delegates[delegates.length - 1]
        tryCompare(separator, "y", first.height + 1)
        compare(hidden.visible, false)
        verify(separator.height < first.height)
        compare(next.y, separator.y + separator.height + 1)
        const rowsHeight = last.y + last.height
        compare(viewport.contentHeight, rowsHeight)
        const fittedHeight = Math.ceil(rowsHeight + 2 * popup.panelPadding)
        popup.maxPanelHeight = data.limit > 0 ? data.limit : fittedHeight + data.limit
        compare(popup.panelItem.height, Math.min(fittedHeight, popup.maxPanelHeight))
        tryCompare(viewport, "interactive", data.overflow)
        tryCompare(viewport, "clip", data.overflow)
        if (data.tag === "above_old_cap")
            verify(popup.panelItem.height > 480)
        if (data.overflow) {
            verify(rowsHeight > viewport.height)
            mouseWheel(viewport, 20, 20, 0, -120, Qt.NoButton)
            tryCompare(viewport, "contentY", rowsHeight - viewport.height)
        } else {
            compare(viewport.contentY, 0)
        }
        verify(last.y >= viewport.contentY)
        verify(rowsHeight - viewport.contentY <= viewport.height)
    }

    Component {
        id: submenuModelComponent

        ListModel {
            function submenuAt(index) {
                return index === 1 ? [{itemId: 2, label: "Child", type: "standard", iconName: "",
                                       itemEnabled: true, itemVisible: true, hasSubmenu: false,
                                       toggleType: "", toggleState: 0}] : null
            }
        }
    }

    function test_hidden_rows_preserve_submenu_model_index() {
        const model = createTemporaryObject(submenuModelComponent, root)
        const rows = menuRows(2)
        rows[0].itemVisible = false
        rows[1].hasSubmenu = true
        model.append(rows)
        const popup = createTemporaryObject(trayMenuComponent, root, {
            menuModel: model, geometryReady: true, columnCount: 2
        })
        const viewport = findChild(popup, "trayMenuViewport")
        tryVerify(() => viewport.height >= 30)
        mouseClick(viewport, 20, 15)
        tryCompare(popup, "activeSubmenuAnchorY", popup.panelPadding)
        tryVerify(() => popup.submenu !== null)
        compare(popup.submenu.menuModel[0].label, "Child")
    }

    function test_tray_menu_uses_hn_surface_frame_with_menu_role() {
        const popup = createTemporaryObject(trayMenuComponent, null)
        verify(popup !== null, "TrayMenuPopup should instantiate")

        const frame = popup.panelItem

        verify(frame !== null, "TrayMenuPopup should contain an HnSurfaceFrame panel")
        compare(frame.surfaceRole, HnSurfaceRole.Menu, "Surface role must be HnSurfaceRole.Menu")
        compare(frame.fillColor, HoloniightPalette.surfaceRaised, "Fill color must be surfaceRaised")
        compare(frame.borderColor, HoloniightPalette.borderPassive, "Border color must be borderPassive")
    }
}

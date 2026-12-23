import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import Holonight.Core
import "PopupMetrics.js" as PopupMetrics

// Measurement is independent of the allocated viewport. Consumers can allocate
// the body height to independently scrolling sections instead of scrolling it here.
Item {
    id: root
    objectName: "popupTraceLayout"

    default property alias contentData: body.data
    property bool scrollBody: true
    property Component header
    property Component footer
    property bool alignToPixels: false
    property real headerSpacing: PopupMetrics.sectionGap
    readonly property real sceneTop: alignToPixels ? PopupMetrics.restingOrigin(root).y : 0
    readonly property real dpr: Screen.devicePixelRatio

    function boundary(offset: real): real {
        return alignToPixels ? PopupMetrics.alignedBoundary(offset, sceneTop, dpr) : offset;
    }

    property real contentSpacing: PopupMetrics.sectionGap
    property real naturalWidth: body.implicitWidth
    readonly property Item headerItem: headerLoader.status === Loader.Ready ? headerLoader.item as Item : null
    readonly property Item footerItem: footerLoader.status === Loader.Ready ? footerLoader.item as Item : null
    readonly property alias viewportItem: viewport
    readonly property real headerExtent: headerLoader.item ? headerLoader.implicitHeight + root.headerSpacing : 0
    readonly property real footerExtent: footerLoader.item ? footerLoader.implicitHeight + root.contentSpacing : 0
    property real minimumBodyHeight: 64
    readonly property bool pinned: height >= headerExtent + footerExtent + minimumBodyHeight
    // Extra scrollable rows must not feed back into the popup's natural height.
    property real extraBodyHeight: 0
    readonly property real fullBodyHeight: body.implicitHeight + extraBodyHeight

    function contentTop(item: Item): real {
        let top = 0;
        let ancestor = item;
        while (ancestor && ancestor !== viewport.contentItem) {
            top += ancestor.y;
            ancestor = ancestor.parent;
        }
        return ancestor ? top : NaN;
    }

    function reveal(item: Item): void {
        if (!item || !item.visible || !scrollBody || viewport.height <= 0)
            return;
        const top = contentTop(item);
        if (!isFinite(top))
            return;
        const bottom = top + item.height - viewport.height;
        let destination = Math.round(viewport.contentY * dpr);
        if (top < viewport.contentY)
            destination = Math.floor(top * dpr + 0.0001);
        else if (bottom > viewport.contentY)
            destination = Math.ceil(bottom * dpr - 0.0001);
        viewport.contentY = Math.max(0, Math.min(destination / dpr, viewport.contentHeight - viewport.height));
    }

    readonly property real bodyTop: boundary(headerExtent)
    readonly property real viewportBottom: boundary(height - (pinned ? footerExtent : 0))

    implicitWidth: Math.max(naturalWidth, headerLoader.implicitWidth, footerLoader.implicitWidth)
    implicitHeight: headerExtent + body.implicitHeight + footerExtent

    data: [
        Loader {
            id: headerLoader
            objectName: "popupTraceHeader"
            parent: root.pinned ? root : viewport.contentItem
            width: root.width
            y: root.pinned ? root.boundary(0) : 0
            sourceComponent: root.header
        },
        Flickable {
            id: viewport
            objectName: "popupContentViewport"
            parent: root
            width: root.width
            y: root.pinned ? root.bodyTop : root.boundary(0)
            height: Math.max(0, root.viewportBottom - y)
            contentWidth: width
            readonly property real naturalExtent: root.fullBodyHeight + (root.pinned ? 0 : root.headerExtent + root.footerExtent)
            // Round outwards when scrolling so the last control can be fully revealed.
            contentHeight: !root.scrollBody ? height : !root.alignToPixels ? naturalExtent
                           : naturalExtent > height + 0.0001 ? Math.ceil(naturalExtent * root.dpr) / root.dpr
                           : Math.round(naturalExtent * root.dpr) / root.dpr
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            interactive: root.scrollBody && contentHeight > height
            onContentHeightChanged: {
                if (!root.alignToPixels || contentY < 0 || contentY > Math.max(0, contentHeight - height))
                    Qt.callLater(returnToBounds);
            }
            Controls.ScrollBar.vertical: Controls.ScrollBar {}

            ColumnLayout {
                id: body
                objectName: "popupTraceBody"
                y: root.pinned ? 0 : root.bodyTop - viewport.y
                width: viewport.width
                height: root.scrollBody ? root.fullBodyHeight : Math.max(0, viewport.height - (root.pinned ? 0 : root.headerExtent + root.footerExtent))
                spacing: root.contentSpacing
            }
        },
        Loader {
            id: footerLoader
            objectName: "popupTraceFooter"
            parent: root.pinned ? root : viewport.contentItem
            width: root.width
            y: root.pinned ? root.boundary(root.height - implicitHeight)
                           : root.boundary(root.headerExtent + body.height + root.contentSpacing) - viewport.y
            sourceComponent: root.footer
        }
    ]
}

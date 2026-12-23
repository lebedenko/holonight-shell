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
    readonly property bool pinned: height >= headerExtent + footerExtent + 64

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
            contentHeight: !root.scrollBody ? height : root.pinned
                           ? root.boundary(root.headerExtent + body.implicitHeight) - y
                           : root.boundary(root.implicitHeight) - y
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            interactive: root.scrollBody && contentHeight > height
            onContentHeightChanged: Qt.callLater(returnToBounds)
            Controls.ScrollBar.vertical: Controls.ScrollBar {}

            ColumnLayout {
                id: body
                objectName: "popupTraceBody"
                y: root.pinned ? 0 : root.bodyTop - viewport.y
                width: viewport.width
                height: root.scrollBody ? implicitHeight : Math.max(0, viewport.height - (root.pinned ? 0 : root.headerExtent + root.footerExtent))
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

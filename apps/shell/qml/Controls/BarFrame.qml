import QtQuick
import HolonightShell.Presentation as Presentation
Presentation.BarFrame {
    // Signed overlapping edges share a slope. A missing neighbor ends the group.
    property var geometry: ({ left: 0, right: 0 })
    leftCornerCut: geometry.left === null ? 12 : 0
    rightCornerCut: geometry.right === null ? 12 : 0
    leftTopOffset: Math.max(0, geometry.left)
    leftBottomOffset: Math.max(0, -geometry.left)
    rightTopOffset: Math.max(0, -geometry.right)
    rightBottomOffset: Math.max(0, geometry.right)
}

.pragma library

var contentInset = 16
var sectionGap = 16
var rowGap = 8
var textGap = 4

// Follow layout positions, excluding the popup's transient entry transform.
function restingOrigin(item) {
    let x = 0
    let y = 0
    for (let ancestor = item; ancestor; ancestor = ancestor.parent) {
        x += ancestor.x
        y += ancestor.y
    }
    return Qt.point(x, y)
}

function alignedBoundary(value, origin, dpr) {
    return Math.round((origin + value) * dpr) / dpr - origin
}

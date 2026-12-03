import QtQuick
import Holonight.Core

Item {
    id: root

    property string iconName: ""
    property string pixmapUrl: ""
    property int iconSize: 24
    property color tintColor: HoloniightPalette.textSecondary
    property bool asynchronous: false
    property bool preferSemanticTint: true
    property string fallbackIconName: ""

    readonly property string effectiveIconName: root._useFallbackAfterError || root.iconName.length === 0
                                                ? root.fallbackIconName : root.iconName
    readonly property bool hasNamedIcon: root.effectiveIconName.length > 0
    readonly property bool hasPixmap: root.pixmapUrl.length > 0
    readonly property bool usesSemanticTint: root.preferSemanticTint
                                         && root.hasNamedIcon
                                         && !root._isExactFileSource(root.effectiveIconName)
    readonly property url resolvedExactSource: {
        if (root._useFallbackAfterError && root.fallbackIconName.length > 0)
            return root._exactSource(root.fallbackIconName)
        if (root.usesSemanticTint)
            return ""
        if (root.hasNamedIcon)
            return root._exactSource(root.effectiveIconName)
        return root.pixmapUrl
    }

    property bool _useFallbackAfterError: false

    implicitWidth: root.iconSize
    implicitHeight: root.iconSize
    Accessible.ignored: true

    function _isExactFileSource(source) {
        return source.startsWith("/") || source.startsWith("file://") || source.startsWith("qrc:/")
    }

    function _exactSource(source) {
        if (source.startsWith("/"))
            return "file://" + source
        if (source.startsWith("file://"))
            return source
        if (source.startsWith("qrc:/"))
            return source
        return "image://icon/" + source
    }

    onIconNameChanged: root._useFallbackAfterError = false
    onPixmapUrlChanged: root._useFallbackAfterError = false
    onFallbackIconNameChanged: root._useFallbackAfterError = false

    HnIcon {
        id: semanticIcon
        anchors.fill: parent
        visible: root.usesSemanticTint
        name: root.usesSemanticTint ? root.effectiveIconName : ""
        size: root.iconSize
        rendering: HnIcon.Semantic
        normalColor: root.tintColor
        onHasErrorChanged: {
            if (hasError && !root._useFallbackAfterError && root.fallbackIconName.length > 0)
                root._useFallbackAfterError = true
        }
    }

    // A development shell may load the previous installed Core module.
    Binding {
        target: semanticIcon
        property: "asynchronous"
        when: "asynchronous" in semanticIcon
        value: root.asynchronous
    }

    Image {
        anchors.fill: parent
        visible: !root.usesSemanticTint && String(root.resolvedExactSource).length > 0
        sourceSize.width: root.iconSize
        sourceSize.height: root.iconSize
        fillMode: Image.PreserveAspectFit
        smooth: true
        asynchronous: root.asynchronous
        source: root.asynchronous && !visible ? "" : root.resolvedExactSource
        onStatusChanged: {
            if (status === Image.Error && !root._useFallbackAfterError
                    && root.iconName.length > 0 && root.fallbackIconName.length > 0) {
                root._useFallbackAfterError = true
            }
        }
    }
}

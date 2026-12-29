pragma ComponentBehavior: Bound

import QtQuick
import Holonight.Core
import Holonight.Controls
import HolonightShell

HnListDelegate {
    id: root

    required property bool isBestMatch
    required property string appName
    required property string appSubtitle
    required property string appIconName
    required property string appDesktopFile

    property bool candidate: false
    property url previewSource: ""

    signal activated()

    objectName: "launcherResultRow"
    currentItemSelects: false
    palette.windowText: root.enabled ? HoloniightPalette.textPrimary : HoloniightPalette.textDisabled
    palette.base: HoloniightPalette.surface
    title: root.appName
    subtitle: root.appSubtitle
    selectionStyle: HnListDelegate.Outline
    sizeRole: root.isBestMatch ? HnControlSize.Hero : HnControlSize.Large
    dividerVisible: !root.candidate && !root.isBestMatch
    implicitHeight: root.isBestMatch ? 76 : 60
    onClicked: root.activated()

    leadingContent: Component {
        Image {
            id: icon

            property bool usedFallback: false
            Connections {
                target: root
                function onAppIconNameChanged() { icon.usedFallback = false }
                function onPreviewSourceChanged() { icon.usedFallback = false }
            }
            readonly property bool hasPreview: root.previewSource.toString().length > 0

            width: root.isBestMatch ? 44 : 32
            height: width
            sourceSize: Qt.size(width, height)
            cache: !icon.hasPreview
            source: {
                if (!icon.visible)
                    return ""
                if (icon.hasPreview && !icon.usedFallback)
                    return root.previewSource
                const fallback = root.appIconName.length === 0 || (icon.usedFallback && !icon.hasPreview)
                return "image://icon/" + (fallback ? "application-x-executable" : root.appIconName)
            }
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            onStatusChanged: {
                if (status === Image.Error && !icon.usedFallback)
                    icon.usedFallback = true
            }
        }
    }

    trailingContent: root.candidate && root.enabled && (root.visualFocus || root.keyboardCursor) ? enterHintComponent : null

    Component {
        id: enterHintComponent

        HnKeyHint {
            keyGroups: [[Qt.Key_Return]]
            borderColor: root.outlineColor
            foregroundColor: root.outlineColor
        }
    }
}

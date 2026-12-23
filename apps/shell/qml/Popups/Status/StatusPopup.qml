import QtQuick
import QtQuick.Effects
import HolonightShell
import Holonight.Core
import Holonight.Controls

import "../../Utility" as Utility
import "PopupMetrics.js" as PopupMetrics

// The layer surface stays constant while open: resizing one is not atomic, and the compositor
// stretches stale buffers into the new size. The frame below moves inside it instead, in the same
// polish pass as the content, and publishes panelBounds for the surface's input region.
Item {
    id: root

    Utility.AppearanceReloadBridge {}

    // Injected from StatusPopupSurface::ensureSurface via setInitialProperties.
    required property string popupId

    readonly property var popupTitles: ({
        "audio": "Audio",
        "network": "Network",
        "battery": "Battery",
        "keyboard-layout": "Keyboard Layout"
    })
    readonly property string displayTitle: root.popupTitles[root.popupId] ?? root.popupId

    // Feature content is measured after loading; unknown IDs use the title fallback.
    readonly property var popupSources: ({
        "keyboard-layout": "qrc:/HolonightShell/Popups/Status/KeyboardLayoutPopupContent.qml",
        "headset": "qrc:/HolonightShell/Popups/Headset/HeadsetPopupContent.qml",
        "bluetooth": "qrc:/HolonightShell/Popups/Bluetooth/BluetoothPopupContent.qml",
        "storage": "qrc:/HolonightShell/Popups/Storage/StoragePopupContent.qml",
        "weather": "qrc:/HolonightShell/Popups/Weather/WeatherPopupContent.qml",
        "audio": "qrc:/HolonightShell/Popups/Audio/AudioPopupContent.qml",
        "network": "qrc:/HolonightShell/Popups/Network/NetworkPopupContent.qml",
        "battery": "qrc:/HolonightShell/Popups/Battery/BatteryPopupContent.qml"
    })
    readonly property string contentSource: root.popupSources[root.popupId] ?? ""
    readonly property bool showTitle: root.contentSource.length === 0 || contentLoader.status === Loader.Error
    property int maximumSurfaceHeight: 0
    // Anchor center in surface coordinates, injected by StatusPopupSurface.
    property int anchorCenter: width / 2
    readonly property int frameWidth: Math.max(1, Math.min(Math.ceil(implicitWidth), width))
    readonly property int frameHeight: maximumSurfaceHeight > 0
        ? Math.max(1, Math.min(Math.ceil(implicitHeight), maximumSurfaceHeight)) : Math.max(1, height)
    readonly property int frameX: Math.max(0, Math.min(anchorCenter - Math.floor(frameWidth / 2), width - frameWidth))
    readonly property int pointerInset: Math.min(Math.floor(frameWidth / 2), glowPadding + notchHalfWidth)
    readonly property int pointerX: Math.max(pointerInset, Math.min(anchorCenter - frameX, frameWidth - pointerInset))
    readonly property rect panelBounds: Qt.rect(frameX, 0, frameWidth, frameHeight)
    // A Controls.Popup lives on the window overlay, outside the panel's clipped body.
    readonly property HeadsetPopupContent headsetContent: loadedContent as HeadsetPopupContent
    readonly property BluetoothPopupContent bluetoothContent: loadedContent as BluetoothPopupContent
    readonly property rect dropdownBounds: headsetContent ? headsetContent.dropdownBounds
                                           : bluetoothContent ? bluetoothContent.dropdownBounds : Qt.rect(0, 0, 0, 0)
    property bool geometryReady: false
    readonly property int contentPadding: PopupMetrics.contentInset
    readonly property Item loadedContent: contentLoader.status === Loader.Ready ? contentLoader.item as Item : null
    implicitWidth: (loadedContent ? loadedContent.implicitWidth : titleText.implicitWidth) + 2 * (glowPadding + contentPadding)
    implicitHeight: (loadedContent ? loadedContent.implicitHeight : titleText.implicitHeight) + panelTop + glowPadding + 2 * contentPadding

    readonly property int glowPadding: 24       // transparent room left/right/bottom for the glow
    readonly property int topPadding: 6         // transparent room above the notch tip
    readonly property int notchBandHeight: 9    // tip-to-panel-top distance
    readonly property int notchHalfWidth: 9
    readonly property color panelFillColor: HoloniightPalette.surfaceRaised
    readonly property color panelBorderColor: HoloniightPalette.borderPassive
    readonly property color panelAccentColor: HoloniightPalette.accentCyan
    readonly property real panelBorderWidth: HnMetrics.borderWidth

    // Panel body geometry within the (padded) surface.
    readonly property int panelLeft: root.glowPadding
    readonly property int panelTop: root.topPadding + root.notchBandHeight
    readonly property int panelRight: root.frameWidth - root.glowPadding
    readonly property int panelBottom: root.frameHeight - root.glowPadding
    readonly property real panelDrawableWidth: Math.max(0, root.panelRight - root.panelLeft - root.panelBorderWidth)
    readonly property real panelDrawableHeight: Math.max(0, root.panelBottom - root.panelTop - root.panelBorderWidth)
    readonly property var panelShapeProfile: HnAppearance.resolve(HnSurfaceRole.Popup, HnCornerStyle.Inherit,
                                                                  root.panelDrawableWidth,
                                                                  root.panelDrawableHeight,
                                                                  NaN, NaN, HnCornerMask.Inherit,
                                                                  HnAppearance.revision)
    readonly property real panelRadius: Math.min(root.panelShapeProfile.radius * 1.5, root.panelDrawableWidth / 2, root.panelDrawableHeight / 2)
    readonly property real panelChamfer: Math.min(root.panelShapeProfile.chamfer * 2.0, root.panelDrawableWidth / 2, root.panelDrawableHeight / 2)
    readonly property int panelChamferedCorners: root.panelShapeProfile.corners

    focus: true

    Keys.onEscapePressed: StatusPopupSurface.hide()

    // Entry animation: fade in while sliding up a few pixels.
    property real entryProgress: 0.0
    opacity: root.entryProgress
    transform: Translate { y: (1.0 - root.entryProgress) * 8 }
    NumberAnimation on entryProgress {
        from: 0.0
        to: 1.0
        duration: 250
        easing.type: Easing.OutCubic
        running: root.geometryReady
    }

    Item {
        id: panelFrame
        objectName: "statusPopupFrame"
        x: root.frameX
        width: root.frameWidth
        height: root.frameHeight

        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.color: "red"
            border.width: 1
            visible: AppearanceService.debugOverlays
            z: 99999
        }

        // Glow declared before the panel shape and labels so it renders behind them
        //
        // HoloNight philosophy: geometry first, light second. The border carries the shape;
        // the glow is a soft ambient accent, not a neon emission. Keep shadowOpacity low and
        // the blur wide so it reads as energy around the panel rather than a bright halo.
        MultiEffect {
            source: panelShape
            anchors.fill: panelShape
            shadowEnabled: true
            shadowColor: HoloniightPalette.accentCyan
            shadowBlur: 0.6
            shadowOpacity: 0.2
            shadowScale: 1.0
            shadowHorizontalOffset: 0
            shadowVerticalOffset: 0
            autoPaddingEnabled: true
        }

        // Whole popup outline (rounded panel + upward notch) drawn as one continuous path so the
        // notch is seamless with the border.
        Canvas {
            id: panelShape
            anchors.fill: parent

            function hasChamfer(corner) {
                return (root.panelChamferedCorners & corner) !== 0
            }

            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()

            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()

                const half = root.notchHalfWidth
                const rad = root.panelRadius
                const chamfer = root.panelChamfer
                const topLeft = panelShape.hasChamfer(HnCornerMask.TopLeft)
                const topRight = panelShape.hasChamfer(HnCornerMask.TopRight)
                const bottomRight = panelShape.hasChamfer(HnCornerMask.BottomRight)
                const bottomLeft = panelShape.hasChamfer(HnCornerMask.BottomLeft)
                const frameInset = root.panelBorderWidth / 2
                const left = root.panelLeft + frameInset
                const right = root.panelRight - frameInset
                const top = root.panelTop + frameInset
                const bottom = root.panelBottom - frameInset
                const tipY = root.topPadding + frameInset
                const topLeftExtent = topLeft ? chamfer : rad
                const topRightExtent = topRight ? chamfer : rad

                const pointerMin = left + topLeftExtent + half
                const pointerMax = right - topRightExtent - half
                const ptr = pointerMin <= pointerMax
                    ? Math.max(pointerMin, Math.min(pointerMax, root.pointerX))
                    : (left + right) / 2

                ctx.beginPath()
                ctx.moveTo(left + topLeftExtent, top)
                ctx.lineTo(ptr - half, top)
                ctx.lineTo(ptr, tipY)
                ctx.lineTo(ptr + half, top)
                ctx.lineTo(right - topRightExtent, top)
                if (topRight) {
                    ctx.lineTo(right, top + chamfer)
                } else {
                    ctx.arcTo(right, top, right, top + rad, rad)
                }
                ctx.lineTo(right, bottom - (bottomRight ? chamfer : rad))
                if (bottomRight) {
                    ctx.lineTo(right - chamfer, bottom)
                } else {
                    ctx.arcTo(right, bottom, right - rad, bottom, rad)
                }
                ctx.lineTo(left + (bottomLeft ? chamfer : rad), bottom)
                if (bottomLeft) {
                    ctx.lineTo(left, bottom - chamfer)
                } else {
                    ctx.arcTo(left, bottom, left, bottom - rad, rad)
                }
                ctx.lineTo(left, top + topLeftExtent)
                if (topLeft) {
                    ctx.lineTo(left + chamfer, top)
                } else {
                    ctx.arcTo(left, top, left + rad, top, rad)
                }
                ctx.closePath()

                ctx.fillStyle = root.panelFillColor
                ctx.fill()
                ctx.lineWidth = root.panelBorderWidth
                ctx.strokeStyle = root.panelBorderColor
                ctx.stroke()
            }

            Connections {
                target: root
                function onPointerXChanged() { panelShape.requestPaint() }
                function onPanelShapeProfileChanged() { panelShape.requestPaint() }
                function onPanelFillColorChanged() { panelShape.requestPaint() }
                function onPanelBorderColorChanged() { panelShape.requestPaint() }
                function onPanelBorderWidthChanged() { panelShape.requestPaint() }
            }
        }

        HnLabel {
            id: titleText
            x: root.panelLeft + root.contentPadding
            y: root.panelTop + root.contentPadding
            width: Math.max(0, root.panelRight - root.panelLeft - 2 * root.contentPadding)
            visible: root.showTitle
            rawText: contentLoader.status === Loader.Error ? qsTr("Unable to load %1").arg(root.displayTitle) : root.displayTitle
            role: HnTypographyRole.Body
            color: HoloniightPalette.textPrimary
            font.weight: Font.Medium
            elide: Text.ElideRight
        }

        // Allocate the interior independently from the body's natural size.
        Loader {
            id: contentLoader
            objectName: "statusPopupContentLoader"
            x: root.panelLeft + root.contentPadding
            y: root.panelTop + root.contentPadding
            width: Math.max(0, root.panelRight - root.panelLeft - 2 * root.contentPadding)
            height: Math.max(0, root.frameHeight - root.glowPadding - y - root.contentPadding)
            active: root.contentSource.length > 0
            focus: active
            source: root.contentSource
        }
    }
}

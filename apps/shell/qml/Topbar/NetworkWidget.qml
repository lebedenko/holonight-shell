import QtQuick
import HolonightShell
import Holonight.Core

StatusSlot {
    id: root
    popupId: "network"
    readonly property bool offline: !NetworkService.available || !NetworkService.online || NetworkService.type === 0
    iconName: root.offline ? "network-wireless-disconnected"
        : NetworkService.type === 2 ? "network-wired-connected"
        : NetworkService.strength > 75 ? "network-wireless-excellent"
        : NetworkService.strength > 50 ? "network-wireless-good"
        : NetworkService.strength > 25 ? "network-wireless-weak"
        : "network-wireless-very-weak"
    tooltipTitle: NetworkService.online
        ? (NetworkService.type === 2 ? "Wired network" : "Wi-Fi network")
        : "Network offline"
    tooltipDescription: {
        if (!NetworkService.available) return "NetworkManager is unavailable."
        if (!NetworkService.online) return "No active network connection."
        if (NetworkService.type === 2) return NetworkService.vpnActive ? "Connected over Ethernet. VPN active." : "Connected over Ethernet."
        const name = NetworkService.ssid.length > 0 ? NetworkService.ssid : "Wi-Fi"
        const vpn = NetworkService.vpnActive ? " VPN active." : ""
        return name + " signal " + NetworkService.strength + "%." + vpn
    }

    HnIcon {
        id: networkIcon
        anchors.centerIn: parent
        name: root.iconName
        size: 24
        normalColor: root.offline ? HoloniightPalette.error : HoloniightPalette.textPrimary
    }

    Item {
        anchors {
            right: networkIcon.right
            bottom: networkIcon.bottom
            rightMargin: -1
            bottomMargin: 0
        }
        width: 16
        height: 18
        visible: NetworkService.vpnActive
        opacity: NetworkService.vpnActive ? (root.hovered ? 1.0 : 0.9) : 0.0
        scale: NetworkService.vpnActive ? 1.0 : 0.92

        Canvas {
            anchors.fill: parent

            readonly property color shieldColor: HoloniightPalette.accentCyan
            readonly property color innerColor: HoloniightPalette.surface

            onShieldColorChanged: requestPaint()
            onInnerColorChanged: requestPaint()

            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.lineCap = "round"
                ctx.lineJoin = "round"

                ctx.beginPath()
                ctx.moveTo(width / 2, 1.5)
                ctx.lineTo(width - 2.0, 4.0)
                ctx.lineTo(width - 2.4, 9.0)
                ctx.quadraticCurveTo(width - 2.8, 13.2, width / 2, height - 1.5)
                ctx.quadraticCurveTo(2.8, 13.2, 2.0, 9.0)
                ctx.lineTo(2.0, 4.0)
                ctx.closePath()
                ctx.fillStyle = shieldColor
                ctx.fill()

                ctx.beginPath()
                ctx.arc(width / 2, 8.0, 2.0, Math.PI, 0)
                ctx.lineTo(width / 2 + 2.0, 12.3)
                ctx.lineTo(width / 2 - 2.0, 12.3)
                ctx.closePath()
                ctx.fillStyle = innerColor
                ctx.globalAlpha = 0.86
                ctx.fill()
                ctx.globalAlpha = 1.0
            }
        }

        Behavior on opacity {
            NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
        }

        Behavior on scale {
            NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
        }
    }
}

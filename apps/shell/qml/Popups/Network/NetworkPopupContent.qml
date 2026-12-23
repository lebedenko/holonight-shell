import QtQuick
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls
import HolonightShell
import "../Status/PopupMetrics.js" as PopupMetrics

PopupContentLayout {
    id: root

    readonly property real sectionSeparatorOpacity: 0.48
    property WifiPasswordDialog passwordPrompt
    property bool infoOpen: false

    naturalWidth: currentCard.implicitWidth

    NetworkCurrentCard {
        id: currentCard
        objectName: "popupTraceHero"
    }

    HnLabel {
        Layout.fillWidth: true
        objectName: "networkError"
        visible: NetworkService.lastError.length > 0
        rawText: NetworkService.lastError
        role: HnTypographyRole.Caption
        color: NetworkService.lastError === qsTr("Password required") ? HoloniightPalette.textSecondary : HoloniightPalette.error
        elide: Text.ElideRight
    }

    Rectangle {
        objectName: "currentConnectionSeparator"
        Layout.fillWidth: true
        Layout.minimumHeight: 1
        Layout.preferredHeight: 1
        color: Qt.rgba(HoloniightPalette.borderPassive.r, HoloniightPalette.borderPassive.g, HoloniightPalette.borderPassive.b, root.sectionSeparatorOpacity)
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.preferredHeight: 20
        spacing: 12

        PopupSectionLabel {
            Layout.fillWidth: true
            rawText: qsTr("WI-FI NETWORKS")
            color: HoloniightPalette.accentBlue
            elide: Text.ElideRight
        }

        Item {
            id: rescanButton
            objectName: "rescanButton"

            readonly property bool available: NetworkService.available && NetworkService.wifiEnabled
                                              && NetworkService.wifiHardwareEnabled
            readonly property bool scanning: available && NetworkService.scanning
            readonly property color foreground: scanning || (enabled && rescanHover.hovered)
                                                 ? HoloniightPalette.accentCyan : HoloniightPalette.textSecondary

            enabled: available && !scanning

            implicitWidth: rescanRow.implicitWidth
            implicitHeight: rescanRow.implicitHeight
            opacity: available ? 1 : 0.55

            RowLayout {
                id: rescanRow

                anchors.fill: parent
                spacing: 5

                NetworkPopupIcon {
                    id: refreshIcon
                    objectName: "rescanIcon"
                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 16
                    name: "refresh"
                    iconColor: rescanButton.foreground
                    strokeWidth: 1.8

                    RotationAnimation on rotation {
                        from: 0
                        to: 360
                        duration: 1000
                        easing.type: Easing.Linear
                        loops: Animation.Infinite
                        running: rescanButton.scanning
                        onStopped: refreshIcon.rotation = 0
                    }
                }

                HnLabel {
                    id: rescanLabel
                    objectName: "rescanLabel"
                    Layout.preferredWidth: Math.ceil(Math.max(idleMetrics.advanceWidth, scanningMetrics.advanceWidth))
                    rawText: rescanButton.scanning ? scanningMetrics.text : idleMetrics.text
                    TextMetrics { id: idleMetrics; font: rescanLabel.font; text: qsTr("Rescan") }
                    TextMetrics { id: scanningMetrics; font: rescanLabel.font; text: qsTr("Scanning…") }
                    role: HnTypographyRole.Caption
                    color: rescanButton.foreground
                    font.weight: Font.Medium
                }

            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: NetworkService.rescanWifi()
            }

            HoverHandler {
                id: rescanHover
            }

        }

    }

    WifiNetworkList {
        Layout.fillWidth: true
        onPasswordRequested: (row, ssid) => {
            passwordDialog.row = row;
            passwordDialog.ssid = ssid;
            passwordDialog.open();
        }
    }

    footer: Component {
        ColumnLayout {
            spacing: PopupMetrics.rowGap

            HnSeparator {
                opacity: root.sectionSeparatorOpacity
                fadeMode: HnSeparator.Solid
                Layout.fillWidth: true
            }

            PopupSectionLabel {
                Layout.fillWidth: true
                rawText: qsTr("ACTIONS")
                color: HoloniightPalette.accentBlue
                elide: Text.ElideRight
            }

            NetworkActionRow {
                Layout.fillWidth: true
                infoOpen: root.infoOpen
                onSettingsRequested: NetworkService.openNetworkSettings()
                onInfoRequested: root.infoOpen = !root.infoOpen
            }

            HnLabel {
                Layout.fillWidth: true
                Layout.preferredHeight: root.infoOpen ? implicitHeight : 0
                objectName: "connectionDetails"
                visible: root.infoOpen
                rawText: qsTr("Connection: %1\nIPv4: %2").arg(NetworkService.activeConnectionName.length > 0 ? NetworkService.activeConnectionName : qsTr("Unknown")).arg(NetworkService.activeIp4Address.length > 0 ? NetworkService.activeIp4Address : qsTr("Unavailable"))
                role: HnTypographyRole.Caption
                color: HoloniightPalette.textSecondary
                elide: Text.ElideRight
            }

        }

    }

    passwordPrompt: WifiPasswordDialog {
        id: passwordDialog

        parent: root
        anchors.centerIn: parent
        onAccepted: (row, password) => {
            return NetworkService.connectNetworkWithPassword(row, password);
        }
    }

    header: Component {
        NetworkToggleRow {
        }

    }

}

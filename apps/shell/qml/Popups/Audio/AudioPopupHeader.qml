import QtQuick
import Holonight.Core
import Holonight.Controls
import HolonightShell

PopupHeader {
    id: root
    property Item nextTabItem: null
    readonly property Item settingsButtonItem: trailingItem
    asynchronousIcon: true
    title: qsTr("Audio")
    readonly property var output: AudioService.outputs.defaultDevice
    subtitle: !AudioService.available ? qsTr("Audio unavailable") : (output.displayName || output.description || output.name || qsTr("No output device"))
                + (AudioService.muted ? qsTr(" · Muted") : "")
    separatorObjectName: "audioHeaderSeparator"
    iconSource: "audio-volume-high-symbolic"
    trailingContent: Component {
        HnIconButton {
            id: settingsButton

            Binding {
                target: settingsButton
                property: "asynchronousIcon"
                when: "asynchronousIcon" in settingsButton
                value: true
            }
            objectName: "headerSettingsGear"
            icon.source: "qrc:/HolonightShell/common/network-settings.svg"
            icon.color: HoloniightPalette.textSecondary
            Accessible.name: qsTr("Open Audio settings")
            activeFocusOnTab: true
            KeyNavigation.tab: root.nextTabItem
            KeyNavigation.priority: KeyNavigation.BeforeItem
            onClicked: {
                SettingsNavigationService.openPage("audio")
                StatusPopupSurface.hide()
            }
        }
    }
}

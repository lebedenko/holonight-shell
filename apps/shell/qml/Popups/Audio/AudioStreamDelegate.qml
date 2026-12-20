pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Holonight.Core
import Holonight.Components
import Holonight.Controls

import HolonightShell
import "../../Controls"

// One grouped playback application row: app icon, application name,
// stream-count or media subtitle, volume slider, percentage, disabled "..." placeholder.
ShellCurrentRow {
  id: root

  required property var model

  width: ListView.view ? ListView.view.width : implicitWidth
  implicitWidth: 480
  implicitHeight: 64

  // The list cursor selects a stream without marking it as a default device.
  checked: false
  currentItemSelects: true
  current: root.selected
  selectionAccent: HoloniightPalette.accentBlue
  readonly property int volumePct: root.model.volume ?? 0
  readonly property string iconName: root.model.iconName ?? ""
  readonly property string appName: root.model.application ?? ""

  title: root.appName
  subtitle: root.model.subtitle ?? ""
  leadingContentAlignment: Qt.AlignVCenter
  sizeRole: HnControlSize.Large

  leadingContent: Component {
    // Symbolic app icons follow the active palette; full-color app icons are preserved.
    ExternalIcon {
      asynchronous: true
      objectName: "streamIcon"

      iconName: root.iconName
      fallbackIconName: "audio-x-generic"
      iconSize: 28
      tintColor: root.selectionAccent
      width: 28
      height: 28
    }
  }

  trailingContent: Component {
    RowLayout {
      spacing: 12

      AudioVolumeSlider {
        objectName: "streamVolumeSlider"

        Layout.preferredWidth: root.width < 520 ? 100 : 180
        Layout.alignment: Qt.AlignVCenter
        value: root.volumePct
        accentColor: root.selectionAccent
        muted: root.model.muted ?? false
        accessibleName: qsTr("%1 volume").arg(root.appName)
        onValueChanging: (value) => AudioService.playbackApplications.setVolume(root.model.applicationKey, value)
        onValueCommitted: (value) => AudioService.playbackApplications.setVolume(root.model.applicationKey, value)
        onMuteRequested: AudioService.playbackApplications.setMuted(root.model.applicationKey, !root.model.muted)
      }

      HnLabel {
        objectName: "streamVolumeText"

        Layout.preferredWidth: Math.max(40, implicitWidth)
        horizontalAlignment: Text.AlignRight
        rawText: root.volumePct + "%"
        role: HnTypographyRole.Caption
        color: root.mutedForeground
      }

      Item {
        objectName: "streamMoreOptionsButton"

        visible: root.width >= 460
        Layout.preferredWidth: visible ? Math.max(28, moreOptionsGlyph.implicitWidth + 8) : 0
        Layout.preferredHeight: Math.max(28, moreOptionsGlyph.implicitHeight + 8)
        Layout.alignment: Qt.AlignVCenter

        Text {
          id: moreOptionsGlyph
          anchors.centerIn: parent
          text: "⋯"
          color: HoloniightPalette.textDisabled
          font.pointSize: HolonightTheme.subheadingSize
          font.bold: true
        }
      }
    }
  }
}

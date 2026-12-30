pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core

import HolonightShell

// Current-default-device summary row (REQ-F-5001/6001): icon + name + metadata subtitle +
// DEFAULT pill + chevron. Shared by both the Output and Input AudioDeviceSection instances —
// the only difference between them is the optional trailingContent slot (null for Output, an
// InputLevelMeter for Input). Clicking anywhere on the row toggles the section's expanded state
// via toggled(); the parent (AudioPopupContent, through AudioDeviceSection) owns the actual state.
Item {
  id: root

  required property string iconName
  required property string title
  required property string subtitle
  required property bool expanded
  required property color accentColor
  property Component trailingContent: null
  property string fallbackIconName: "audio-card"
  property bool showDefaultBadge: true
  property bool muted: false
  property bool isInputDevice: false
  property int deviceId: 0
  readonly property string keyboardHintType: "summaryRow"

  signal toggled()

  implicitWidth: content.implicitWidth + 32
  implicitHeight: Math.max(64, content.implicitHeight + 16)
  TextMetrics {
    id: titleMetrics
    font.family: AppearanceService.uiFont
    font.pointSize: HolonightTheme.subheadingSize
    text: "MMMMMMMMMMMMMMMMMMMM"
  }
  activeFocusOnTab: true
  Accessible.role: Accessible.Button
  Accessible.name: root.title
  Accessible.description: root.subtitle
  HoverHandler { id: hover }
  Controls.ToolTip.visible: hover.hovered || root.activeFocus
  Controls.ToolTip.text: root.title + "\n" + root.subtitle

  Rectangle {
    objectName: "currentDeviceRowFrame"

    anchors.fill: parent
    radius: 6
    color: "transparent"
    border.color: root.activeFocus ? root.accentColor : HoloniightPalette.borderPassive
    border.width: root.activeFocus ? HnMetrics.focusBorderWidth : 1
  }

  MouseArea {
    anchors.fill: parent
    cursorShape: Qt.PointingHandCursor
    onClicked: root.toggled()
  }

  Keys.onPressed: (event) => {
    if (event.modifiers !== Qt.NoModifier)
      return;
    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space)
      root.toggled();
    else if (event.key === Qt.Key_M) {
      if (root.isInputDevice)
        AudioService.setInputDeviceMuted(root.deviceId, !root.muted);
      else
        AudioService.setDefaultOutputMuted(!root.muted);
    } else
      return;
    event.accepted = true;
  }

  RowLayout {
    id: content
    anchors.fill: parent
    anchors.leftMargin: 16
    anchors.rightMargin: 16
    spacing: 12

    Rectangle {
      objectName: "currentDeviceIconFrame"

      Layout.preferredWidth: 44
      Layout.preferredHeight: 44
      Layout.alignment: Qt.AlignVCenter
      radius: 6
      color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.12)
      border.color: root.accentColor
      border.width: 1

      AudioTintedIcon {
        objectName: "currentDeviceIcon"

        anchors.centerIn: parent
        iconName: root.iconName
        fallbackIconName: root.fallbackIconName
        iconSize: 24
        tintColor: root.accentColor
      }
    }

    ColumnLayout {
      Layout.preferredWidth: titleMetrics.advanceWidth
      Layout.minimumWidth: 0
      Layout.fillWidth: true
      spacing: 2

      HnLabel {
        Layout.fillWidth: true
        rawText: root.title
        role: HnTypographyRole.Subheading
        color: HoloniightPalette.textPrimary
        font.bold: true
        elide: Text.ElideRight
      }

      HnLabel {
        Layout.fillWidth: true
        rawText: root.subtitle
        role: HnTypographyRole.Caption
        color: HoloniightPalette.textMuted
        elide: Text.ElideRight
        visible: text.length > 0
      }
    }

    Loader {
      active: root.trailingContent !== null
      visible: active
      sourceComponent: root.trailingContent
      Layout.alignment: Qt.AlignVCenter
    }

    Rectangle {
      objectName: "currentDeviceDefaultPill"

      visible: root.showDefaultBadge
      Layout.preferredWidth: defaultPillText.implicitWidth + 16
      Layout.preferredHeight: Math.max(20, defaultPillText.implicitHeight + 4)
      Layout.alignment: Qt.AlignVCenter
      radius: 10
      color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.18)
      border.color: root.accentColor
      border.width: 1

      HnLabel {
        id: defaultPillText
        anchors.centerIn: parent
        rawText: qsTr("DEFAULT")
        role: HnTypographyRole.Caption
        color: root.accentColor
        font.family: AppearanceService.uiFont
      }
    }

    NetworkPopupIcon {
      objectName: "currentDeviceChevron"

      name: "chevron"
      iconColor: HoloniightPalette.textSecondary
      rotation: root.expanded ? -90 : 90
      Layout.preferredWidth: 20
      Layout.preferredHeight: 20
      Layout.alignment: Qt.AlignVCenter

      Behavior on rotation {
        NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
      }
    }
  }
}

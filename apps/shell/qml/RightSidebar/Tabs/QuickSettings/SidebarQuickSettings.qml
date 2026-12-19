import QtQuick
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls

import HolonightShell

Item {
    id: root

    implicitHeight: contentColumn.implicitHeight + 32

    ColumnLayout {
        id: contentColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        spacing: 12

        Row {
            spacing: 12
            Layout.fillWidth: true

            KeepAwakeAction {
                id: keepAwake
                anchors.verticalCenter: parent.verticalCenter
            }

            HnLabel {
                anchors.verticalCenter: keepAwake.verticalCenter
                rawText: qsTr("Keep Awake")
                role: HnTypographyRole.Body
                color: HoloniightPalette.textPrimary
                font.weight: Font.Medium
            }
        }

        PowerProfilesSection {
            Layout.fillWidth: true
        }

        ChargeLimitRow {
            Layout.fillWidth: true
        }

        InhibitorSection {
            Layout.fillWidth: true
        }

        BrightnessSlider {
            Layout.fillWidth: true
        }
    }
}

import QtQuick

import QtQuick.Layouts

import HolonightShell

import "../Controls"

BarSection {
    id: root
    sectionGeometry: ({ left: -12, right: 0 })

    required property string barMonitorName
    readonly property int slantCut: 12
    readonly property int contentLeftMargin: 24 + root.slantCut
    readonly property int contentRightMargin: 24 + root.slantCut
    readonly property int inheritedSectionPadding: 8

    implicitWidth: root.contentLeftMargin + statusRow.implicitWidth + root.contentRightMargin

    BarFrame {
        geometry: root.sectionGeometry

        anchors {
            fill: parent
            leftMargin: -root.inheritedSectionPadding
            rightMargin: -root.inheritedSectionPadding
        }
    }

    RowLayout {
        id: statusRow

        anchors {
            left: parent.left
            leftMargin: root.contentLeftMargin - root.inheritedSectionPadding
            right: parent.right
            rightMargin: root.contentRightMargin - root.inheritedSectionPadding
            verticalCenter: parent.verticalCenter
        }
        spacing: 2

        PackageUpdatesWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }

        NetworkWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }

        BluetoothWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }

        StorageWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }

        HeadsetWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }

        AudioWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }

        BatteryWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }

        NotificationsWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }

        KeyboardLayoutWidget {
            barMonitorName: root.barMonitorName
            Layout.alignment: Qt.AlignVCenter
        }
    }

}

import QtQuick
import QtQuick.Layouts
import Holonight.Core
import Holonight.Controls

Item {
    id: root

    property string title: ""
    property real extraPreferredWidth: 0
    property string subtitle: ""
    property bool asynchronousIcon: true
    property string iconSource: ""
    property list<string> iconCandidates
    property Component trailingContent
    readonly property Item trailingItem: trailing.status === Loader.Ready ? trailing.item as Item : null

    property alias subtitleObjectName: summary.objectName
    property alias separatorObjectName: divider.objectName

    implicitWidth: row.implicitWidth + root.extraPreferredWidth
    implicitHeight: row.height + 12 + divider.implicitHeight

    RowLayout {
        id: row
        width: parent.width
        height: Math.max(72, implicitHeight)
        spacing: 16

        Rectangle {
            objectName: "popupIconBackground"
            Layout.preferredWidth: 56
            Layout.preferredHeight: 56
            radius: 28
            color: Qt.alpha(HoloniightPalette.accentBlue, 0.16)

            HnIcon {
                id: headerIcon
                anchors.centerIn: parent
                name: root.iconSource
                names: root.iconCandidates
                size: 32
                normalColor: HoloniightPalette.accentBlue
            }
        }
        Binding {
            target: headerIcon
            property: "asynchronous"
            when: "asynchronous" in headerIcon
            value: root.asynchronousIcon
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 4
            HnLabel {
                objectName: "popupTitle"
                Layout.fillWidth: true
                rawText: root.title
                role: HnTypographyRole.Heading
                font.weight: Font.Medium
                color: HoloniightPalette.textPrimary
                elide: Text.ElideRight
            }
            HnLabel {
                Layout.fillWidth: true
                id: summary
                objectName: "popupSubtitle"
                visible: root.subtitle.length > 0
                rawText: root.subtitle
                role: HnTypographyRole.Caption
                color: HoloniightPalette.textSecondary
                elide: Text.ElideRight
            }
        }
        Loader {
            id: trailing
            visible: !!root.trailingContent
            sourceComponent: root.trailingContent
        }
    }

    HnSeparator {
        id: divider
        objectName: "popupHeaderSeparator"
        width: parent.width
        y: row.height + 12
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import HolonightShell

Loader {
    id: root
    property bool shown: true
    property var sectionGeometry: ({ left: 12, right: 12 })
    required property string barMonitorName
    readonly property bool numericMode: WorkspacePresentation.useNumericWorkspacePresentation
    visible: shown && WorkspacePresentation.sectionVisible
    active: visible
    sourceComponent: root.numericMode ? numericSection : namedSection

    Component {
        id: numericSection
        NumericWorkspaceSection { barMonitorName: root.barMonitorName; sectionGeometry: root.sectionGeometry }
    }
    Component {
        id: namedSection
        NamedWorkspaceSection { barMonitorName: root.barMonitorName; sectionGeometry: root.sectionGeometry }
    }
}

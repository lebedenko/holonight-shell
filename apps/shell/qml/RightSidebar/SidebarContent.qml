import QtQuick
import QtQuick.Controls as Controls
import Holonight.Core

Item {
    id: root

    required property var page
    property bool active: false
    property bool resetResources: false

    onResetResourcesChanged: {
        // Snapshot readiness before deactivating the loader changes its status.
        loader.cancelled = resetResources && loader.status !== Loader.Ready
        if (resetResources && page.id === "resources" && loader.status === Loader.Ready)
            // qmllint disable missing-property
            loader.item.coresExpanded = false
            // qmllint enable missing-property
    }
    signal switchTab(string tabId)

    Connections {
        target: loader.status === Loader.Ready ? loader.item : null
        ignoreUnknownSignals: true
        function onSwitchTab(tabId) { root.switchTab(tabId) }
    }

    Controls.ScrollView {
        id: scrollView
        objectName: "sidebarContentScrollView"
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        contentHeight: loader.height
        Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

        Binding on rightPadding {
            when: root.page.id === "resources"
            value: 12
        }

        Loader {
            id: loader
            width: Math.max(0, scrollView.availableWidth)
            // qmllint disable missing-property
            height: status !== Loader.Ready || !item || root.page.id === "notifications"
                    ? scrollView.availableHeight
                    : root.page.extension
                      ? Math.max(scrollView.availableHeight, item.implicitHeight, item.preferredHeight ?? 0)
                      : item.implicitHeight
            // qmllint enable missing-property
            // Retain ready content for the slide-out, cancel unfinished incubation.
            property bool cancelled: false
            active: root.active && !cancelled
            asynchronous: true
            source: root.page.source
            onSourceChanged: {
                if (root.resetResources)
                    cancelled = true
                const flickable = scrollView.contentItem as Flickable
                if (flickable)
                    flickable.contentY = 0
            }
        }
    }

    HnLabel {
        anchors.centerIn: parent
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        visible: (root.page.extension && loader.status === Loader.Loading) || loader.status === Loader.Error
        rawText: loader.status === Loader.Error ? qsTr("This page could not be loaded") : qsTr("Loading…")
    }
}

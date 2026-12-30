pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Effects
import Holonight.Core
import Holonight.Controls
import HolonightShell
import "../Controls"

import "../Utility" as Utility

Item {
    id: root

    Utility.AppearanceReloadBridge {}

    focus: true

    readonly property int panelWidth: Math.min(1100, root.width - 32)
    readonly property int panelHeight: Math.min(560, root.height - 96)
    property bool ready: false
    // Window input modality can survive closing and reopening the launcher.
    property bool resultsNavigated: false
    readonly property bool showResultCursor: resultsNavigated && root.HnInputInteraction.keyboardInput
    property double clipboardNowMs: Date.now()
    readonly property bool clipboardMode: LauncherSurface.clipboardMode
    readonly property bool isSearchMode: LauncherService.query.length > 0

    // The service sets query before changing rows and notifies QML after
    // restoring selection. Only observe rows when both modes agree.
    property bool publishingSearch: root.isSearchMode

    Connections {
        target: LauncherService.results
        function onResultsChanging() {
            root.publishingSearch = LauncherService.query.length > 0
        }
    }

    HnInputInteraction.onPointerMoved: function(scenePosition) {
        if (!root.visible || panel.opacity <= 0)
            return
        const list = root.clipboardMode ? clipboardList : (root.isSearchMode ? searchList : browseList)
        const point = list.mapFromItem(null, scenePosition.x, scenePosition.y)
        if (!list.contains(point))
            return
        const index = list.indexAt(point.x + list.contentX, point.y + list.contentY)
        const row = list.itemAtIndex(index)
        if (!row || !row.visible || !row.enabled || row.height <= 0)
            return
        const rowPoint = row.mapFromItem(null, scenePosition.x, scenePosition.y)
        if (!row.contains(rowPoint))
            return
        if (root.clipboardMode) {
            clipboardList.currentIndex = index
            return
        }
        // Search delegates also contain action rows; headers and filtered rows
        // have no selectable child at this point.
        const target = root.isSearchMode ? row.childAt(rowPoint.x, rowPoint.y) : row
        if (target && target.visible && target.enabled) {
            if (!root.isSearchMode)
                root.resultsNavigated = true
            LauncherService.setSelectedIndex(index)
        }
    }

    function resetAndFocus() {
        root.resultsNavigated = false
        root.HnInputInteraction.suppressHover()
        searchField.clearInput()
        ClipboardHistory.query = ""
        clipboardList.currentIndex = clipboardList.count > 0 ? 0 : -1
        LauncherService.setQuery("")
        LauncherService.setActiveCategory("")
        searchPanel.details?.resetFilter()
        LauncherService.setSelectedIndex(LauncherService.resultCount > 0 ? 0 : -1)
        root.forceActiveFocus()
        searchField.forceInputFocus()
    }

    onClipboardModeChanged: {
        if (!root.ready)
            return
        if (closeAnimation.running)
            root.forceReopen()
        root.resetAndFocus()
    }

    function clipboardAge(lastUsedAtMs: double): string {
        const minutes = Math.floor((root.clipboardNowMs - lastUsedAtMs) / 60000)
        if (minutes < 1)
            return qsTr("Just now")
        if (minutes < 60)
            return qsTr("%1 min ago").arg(minutes)
        if (minutes < 1440)
            return qsTr("%1 hr ago").arg(Math.floor(minutes / 60))
        const days = Math.floor(minutes / 1440)
        return days === 1 ? qsTr("1 day ago") : qsTr("%1 days ago").arg(days)
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.clipboardMode
        triggeredOnStart: true
        onTriggered: root.clipboardNowMs = Date.now()
    }

    function restoreClipboard(row) {
        if (row && ClipboardHistory.recall(row.entryId))
            LauncherSurface.hide()
    }

    function forceReopen() {
        root.resultsNavigated = false
        root.HnInputInteraction.suppressHover()
        closeAnimation.stop()
        browsePanel.cancelled = false
        searchPanel.cancelled = false
        panel.scale = 0.95
        panel.opacity = 0.0
        openAnimation.start()
    }

    function startClose() {
        // Keep completed panels through the animation and cancel unfinished loads.
        browsePanel.cancelled = browsePanel.status !== Loader.Ready
        searchPanel.cancelled = searchPanel.status !== Loader.Ready
        openAnimation.stop()
        closeAnimation.start()
    }

    Keys.onEscapePressed: LauncherSurface.hide()

    Connections {
        target: LauncherService
        function onQueryChanged() {
            root.HnInputInteraction.suppressHover()
        }
        function onLaunched() {
            LauncherSurface.hide()
        }
    }

    Component.onCompleted: {
        root.ready = true
        root.forceReopen()
        root.resetAndFocus()
    }

    ParallelAnimation {
        id: openAnimation
        NumberAnimation {
            target: panel
            property: "scale"
            to: 1.0
            duration: 150
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: panel
            property: "opacity"
            to: 1.0
            duration: 150
            easing.type: Easing.OutCubic
        }
    }

    SequentialAnimation {
        id: closeAnimation
        ParallelAnimation {
            NumberAnimation {
                target: panel
                property: "scale"
                to: 0.95
                duration: 150
                easing.type: Easing.InCubic
            }
            NumberAnimation {
                target: panel
                property: "opacity"
                to: 0.0
                duration: 150
                easing.type: Easing.InCubic
            }
        }
        ScriptAction {
            script: LauncherSurface.notifyHideReady()
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onClicked: LauncherSurface.hide()
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.color: "red"
        border.width: 1
        visible: AppearanceService.debugOverlays
        z: 99999
    }

    Item {
        id: panel
        width: root.panelWidth
        height: root.panelHeight
        anchors.centerIn: parent
        opacity: 0.0

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
        }

        MultiEffect {
            source: panelFrame
            anchors.fill: panelFrame
            shadowEnabled: true
            shadowColor: HoloniightPalette.accentCyan
            shadowBlur: 0.5
            shadowOpacity: 0.12
            shadowScale: 1.01
            shadowHorizontalOffset: 0
            shadowVerticalOffset: 0
            autoPaddingEnabled: true
        }

        HudFrame {
            id: panelFrame
            anchors.fill: parent
            variant: HudFrame.Popup
            frameStroke: HoloniightPalette.borderActive
        }

        ColumnLayout {
            id: content
            anchors {
                fill: parent
                margins: 24
            }
            spacing: 16

            LauncherSearchField {
                id: searchField
                Layout.fillWidth: true
                Layout.preferredHeight: 62

                clipboardMode: root.clipboardMode
                onModeRequested: function(clipboard) { LauncherSurface.clipboardMode = clipboard }
                onTextChanged: {
                    if (root.ready && root.clipboardMode) {
                        root.HnInputInteraction.suppressHover()
                        clipboardList.currentIndex = clipboardList.count > 0 ? 0 : -1
                    }
                }
                onTextEdited: root.resultsNavigated = true
                onMoveSelection: function(delta) {
                    // The initial browse target already accepts Enter before its ring is shown.
                    const revealFirst = !root.resultsNavigated && !root.clipboardMode
                        && !root.isSearchMode && delta > 0 && LauncherService.selectedIndex === 0
                    root.resultsNavigated = true
                    if (revealFirst)
                        return
                    if (!root.clipboardMode) {
                        LauncherService.moveSelection(delta)
                    } else if (clipboardList.count > 0) {
                        clipboardList.currentIndex = (clipboardList.currentIndex + delta + clipboardList.count) % clipboardList.count
                    }
                }
                onLaunchRequested: {
                    if (root.clipboardMode)
                        root.restoreClipboard(clipboardList.currentItem)
                    else
                        LauncherService.launchSelected()
                }
                onCloseRequested: LauncherSurface.hide()
            }

            HnLabel {
                Layout.fillWidth: true
                text: LauncherService.launchPending ? qsTr("Starting application…") : LauncherService.launchError
                visible: !root.clipboardMode && text.length > 0
                wrapMode: Text.Wrap
                color: LauncherService.launchPending ? HoloniightPalette.textSecondary : HoloniightPalette.error
            }

            ListView {
                id: clipboardList
                objectName: "launcherClipboardList"
                visible: root.clipboardMode
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: root.clipboardMode && ClipboardHistory.available ? ClipboardHistory.results : []
                onCountChanged: {
                    if (count > 0 && (currentIndex < 0 || currentIndex >= count))
                        currentIndex = 0
                }

                delegate: LauncherResultRow {
                    id: clipboardRow
                    required property var modelData
                    required property int index
                    readonly property string entryId: modelData.entryId

                    width: ListView.view.width
                    isBestMatch: false
                    appName: modelData.title
                    appSubtitle: modelData.subtitle
                    metadata: root.clipboardAge(modelData.lastUsedAtMs)
                    appDesktopFile: ""
                    appIconName: modelData.files ? "folder" : "edit-paste"
                    previewSource: modelData.image ? "image://clipboard/" + entryId : ""
                    candidate: index === clipboardList.currentIndex
                    keyboardCursor: candidate && root.showResultCursor
                    onActivated: root.restoreClipboard(clipboardRow)
                }

                Loader {
                    anchors.centerIn: parent
                    active: root.clipboardMode && clipboardList.count === 0
                    sourceComponent: HnEmptyState {
                        objectName: "launcherClipboardEmptyState"
                        titleText: !ClipboardHistory.available ? qsTr("Clipboard history is unavailable")
                            : ClipboardHistory.count === 0 ? qsTr("Clipboard history is empty") : qsTr("No matches")
                    }
                }
            }

            RowLayout {
                visible: !root.clipboardMode
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Left column — app list / results
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.rightMargin: 16

                    // Browse mode: alphabetical all-apps list
                    ListView {
                        id: browseList
                        objectName: "launcherBrowseList"
                        anchors.fill: parent
                        visible: !root.isSearchMode
                        clip: true
                        spacing: 0
                        // Wait for the viewport so ListView does not create and discard row zero.
                        model: visible && height > 0 && !root.publishingSearch ? LauncherService.results : null
                        currentIndex: model ? LauncherService.selectedIndex : -1

                        delegate: LauncherResultRow {
                            required property int index
                            required property var model
                            required property string name
                            required property string iconName
                            required property string desktopFile

                            width: ListView.view.width
                            leftInset: HnMetrics.focusBorderWidth
                            rightInset: HnMetrics.focusBorderWidth
                            topInset: HnMetrics.focusBorderWidth
                            bottomInset: HnMetrics.focusBorderWidth
                            isBestMatch: false
                            candidate: index === LauncherService.selectedIndex
                            keyboardCursor: candidate && root.showResultCursor
                            appName: name
                            appSubtitle: model.subtitle
                            appIconName: iconName
                            appDesktopFile: desktopFile
                            onActivated: LauncherService.launch(index)
                        }

                        Loader {
                            anchors.centerIn: parent
                            active: browseList.visible && !root.publishingSearch && LauncherService.resultCount === 0
                            sourceComponent: HnEmptyState {
                                objectName: "browseResultsEmptyState"
                                titleText: qsTr("No applications in this category")
                            }
                        }
                    }

                    // Search mode: results with section headers
                    ListView {
                        id: searchList
                        objectName: "launcherSearchList"
                        anchors.fill: parent
                        visible: root.isSearchMode
                        clip: true
                        spacing: 0
                        model: visible && root.publishingSearch ? LauncherService.results : null
                        currentIndex: LauncherService.selectedIndex

                        header: Item {
                            width: searchList.width
                            height: LauncherService.resultCount > 0 ? sectionHeaderBestMatch.height + 8 : 0
                            visible: LauncherService.resultCount > 0

                            HnLabel {
                                id: sectionHeaderBestMatch
                                anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: 4 }
                                rawText: qsTr("BEST MATCH")
                                role: HnTypographyRole.MicroHeader
                                color: HoloniightPalette.accentViolet
                                font.family: AppearanceService.uiFont
                                font.weight: Font.Medium
                                font.letterSpacing: 1.2
                            }
                        }

                        section.property: "isActionSection"
                        section.delegate: Item {
                            id: sectionDelegate
                            required property string section

                            width: searchList.width
                            height: sectionLabel.implicitHeight + 12
                            visible: sectionDelegate.section.length > 0

                            HnLabel {
                                id: sectionLabel
                                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                                rawText: sectionDelegate.section
                                role: HnTypographyRole.MicroHeader
                                color: HoloniightPalette.accentViolet
                                font.family: AppearanceService.uiFont
                                font.weight: Font.Medium
                                font.letterSpacing: 1.2
                                visible: sectionDelegate.section.length > 0
                            }
                        }

                        delegate: Loader {
                            id: searchDelegate
                            required property int index
                            required property string name
                            required property string subtitle
                            required property string iconName
                            required property string desktopFile
                            required property bool isAction
                            required property string actionParent
                            required property string actionExec
                            required property int actionIndex

                            width: ListView.view.width

                            readonly property bool filterHidden: {
                                const flt = searchPanel.activeFilter
                                if (flt === "apps") return searchDelegate.isAction
                                if (flt === "actions") return !searchDelegate.isAction
                                return false
                            }

                            visible: !searchDelegate.filterHidden
                            height: searchDelegate.filterHidden ? 0 : implicitHeight
                            sourceComponent: isAction ? actionComponent : appComponent

                            Component {
                                id: appComponent
                                LauncherResultRow {
                                    isBestMatch: searchDelegate.index === 0
                                    candidate: searchDelegate.index === LauncherService.selectedIndex
                                    keyboardCursor: candidate && root.showResultCursor
                                    appName: searchDelegate.name
                                    appSubtitle: searchDelegate.subtitle
                                    appIconName: searchDelegate.iconName
                                    appDesktopFile: searchDelegate.desktopFile
                                    onActivated: LauncherService.launch(searchDelegate.index)
                                }
                            }

                            Component {
                                id: actionComponent
                                LauncherActionRow {
                                    keyboardCursor: searchDelegate.index === LauncherService.selectedIndex
                                                    && root.showResultCursor
                                    actionName: searchDelegate.name
                                    parentAppName: searchDelegate.actionParent
                                    actionExec: searchDelegate.actionExec
                                    onActivated: LauncherService.launchAction(searchDelegate.index, searchDelegate.actionIndex)
                                }
                            }
                        }

                        Loader {
                            anchors.centerIn: parent
                            active: searchList.visible && root.publishingSearch && LauncherService.resultCount === 0
                            sourceComponent: HnEmptyState {
                                objectName: "searchResultsEmptyState"
                                titleText: qsTr("No matches")
                            }
                        }
                    }
                }

                HnSeparator {
                    orientation: Qt.Vertical
                    implicitHeight: parent.height
                    fadeMode: HnSeparator.FadeBoth
                    opacity: 0.5
                }

                // Right column — mode-switched panel (fixed 256px)
                Item {
                    Layout.preferredWidth: 256
                    Layout.fillHeight: true
                    Layout.leftMargin: 16

                    Loader {
                        id: browsePanel
                        property bool cancelled: false
                        anchors.fill: parent
                        active: !root.clipboardMode && !root.isSearchMode && !cancelled
                        asynchronous: true
                        sourceComponent: LauncherRightPanelBrowse {}
                    }

                    Loader {
                        id: searchPanel
                        anchors.fill: parent
                        property bool cancelled: false
                        property bool loadedOnce: false
                        // Prepare hidden details as the panel fades in. Early typing gets
                        // the filters synchronously and clearing preserves the chosen filter.
                        active: !root.clipboardMode && !cancelled
                                && (panel.opacity > 0 || root.isSearchMode || loadedOnce)
                        asynchronous: !root.isSearchMode
                        visible: root.isSearchMode && root.publishingSearch
                        onLoaded: loadedOnce = true
                        readonly property LauncherRightPanelSearch details: item as LauncherRightPanelSearch
                        readonly property string activeFilter: details?.activeFilter ?? ""
                        sourceComponent: LauncherRightPanelSearch {
                            objectName: "launcherSearchPanel"
                            onActiveFilterChanged: root.HnInputInteraction.suppressHover()
                        }
                    }
                }
            }

            // Footer: keyboard shortcut hints
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: footerHints.implicitHeight + 16

                HnSeparator {
                    orientation: Qt.Horizontal
                    width: parent.width
                    fadeMode: HnSeparator.FadeBoth
                    opacity: 0.5
                }

                Flow {
                    id: footerHints
                    // Resolve wrapping before the column allocates the results viewport.
                    width: Math.max(0, content.width - 24)
                    onWidthChanged: forceLayout()
                    anchors.centerIn: parent
                    spacing: 24

                    // ↵ Launch
                    Row {
                        spacing: 6

                        HnKeyHint {
                            id: launchKey
                            objectName: "launcher-launchKey"
                            anchors.verticalCenter: parent.verticalCenter
                            keyGroups: [[Qt.Key_Return]]
                        }

                        HnLabel {
                            rawText: root.clipboardMode ? qsTr("Restore clipboard") : qsTr("Launch")
                            role: HnTypographyRole.Caption
                            color: HoloniightPalette.textSecondary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    // Ctrl+↵ Launch in Terminal
                    Row {
                        visible: !root.clipboardMode
                        spacing: 6

                        HnKeyHint {
                            id: termKey
                            objectName: "launcher-termKey"
                            anchors.verticalCenter: parent.verticalCenter
                            keyGroups: [[Qt.Key_Control, Qt.Key_Return]]
                        }

                        HnLabel {
                            rawText: qsTr("Launch in Terminal")
                            role: HnTypographyRole.Caption
                            color: HoloniightPalette.textSecondary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    // ↑↓ Navigate
                    Row {
                        spacing: 6

                        HnKeyHint {
                            id: navKey
                            objectName: "launcher-navKey"
                            anchors.verticalCenter: parent.verticalCenter
                            keyGroups: [[Qt.Key_Up], [Qt.Key_Down]]
                        }

                        HnLabel {
                            rawText: qsTr("Navigate")
                            role: HnTypographyRole.Caption
                            color: HoloniightPalette.textSecondary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    // Esc Close
                    Row {
                        spacing: 6

                        HnKeyHint {
                            id: escKey
                            objectName: "launcher-escKey"
                            anchors.verticalCenter: parent.verticalCenter
                            keyGroups: [[Qt.Key_Escape]]
                        }

                        HnLabel {
                            rawText: qsTr("Close")
                            role: HnTypographyRole.Caption
                            color: HoloniightPalette.textSecondary
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                }
            }
        }
    }
}

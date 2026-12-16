pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import HolonightShell

Item {
    id: root
    property int currentTab: 0
    property int menuWidth: 310
    signal tabSelected(string tabId)

    readonly property var tabs: ShellRuntime.sidebarTabs
    readonly property var extensions: ShellRuntime.sidebarExtensions
    readonly property var resourcesTab: ShellRuntime.resourcesTab
    readonly property var secondaryPages: [resourcesTab].concat(extensions)
    readonly property var pinned: secondaryPages.filter(tab => tab.pinned).slice(0, capacity)
    readonly property int capacity: Math.max(0, Math.floor((height - 220) / 46))
    readonly property bool activeInMore: currentTab >= 3 && !pinned.some(tab => tab.index === currentTab)

    onEnabledChanged: {
        if (!enabled)
            moreMenu.close()
    }

    function focusNeighbor(button, offset) {
        const buttons = []
        for (let index = 0; index < primaryPages.count; ++index)
            buttons.push(primaryPages.itemAt(index))
        for (let index = 0; index < pinnedPages.count; ++index)
            buttons.push(pinnedPages.itemAt(index))
        buttons.push(more)
        const next = buttons[buttons.indexOf(button) + offset]
        if (next)
            next.forceActiveFocus(Qt.TabFocusReason)
    }

    component PageButton: SidebarTabButton {
        id: pageButton
        required property var page
        width: railColumn.width
        height: 42
        label: page.label
        iconName: page.iconName
        iconSource: page.iconSource
        isActive: page.index === root.currentTab
        badgeCount: page.id === "notifications" ? NotificationService.unreadCount : 0
        Keys.onUpPressed: root.focusNeighbor(pageButton, -1)
        Keys.onDownPressed: root.focusNeighbor(pageButton, 1)
        onClicked: root.tabSelected(page.id)
    }

    Flickable {
        anchors.fill: parent
        anchors.topMargin: 14
        anchors.bottomMargin: 58
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        clip: true
        contentHeight: railColumn.implicitHeight
        contentWidth: width

        Column {
            id: railColumn
            width: parent.width
            spacing: 4
            Repeater {
                id: primaryPages
                model: root.tabs.slice(0, 3)
                PageButton {
                    required property var modelData
                    page: modelData
                }
            }
            Rectangle {
                width: parent.width
                height: 1
                visible: root.pinned.length > 0
                color: HoloniightPalette.borderPassive
            }
            Repeater {
                id: pinnedPages
                objectName: "sidebarPinnedPages"
                model: root.pinned
                PageButton {
                    required property var modelData
                    page: modelData
                }
            }
        }
    }

    SidebarTabButton {
        id: more
        objectName: "sidebarMore"
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.max(0, root.width - 12)
        height: 42
        label: qsTr("More")
        isActive: root.activeInMore || moreMenu.opened
        Keys.onUpPressed: root.focusNeighbor(more, -1)
        onClicked: moreMenu.open()

        Controls.Popup {
            id: moreMenu
            x: more.width
            y: more.height - height
            width: root.menuWidth
            height: Math.min(root.height, list.implicitHeight + 2 * padding)
            focus: true
            onClosed: {
                if (more.enabled)
                    more.forceActiveFocus(Qt.PopupFocusReason)
            }
            closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutside

            Controls.ScrollView {
                anchors.fill: parent
                clip: true
                contentWidth: availableWidth
                Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

                Column {
                    id: list
                    width: parent.width

                    Repeater {
                        model: root.tabs.slice(3, 5)
                        Controls.ItemDelegate {
                            required property var modelData
                            width: list.width
                            text: modelData.label
                            highlighted: root.currentTab === modelData.index
                            onClicked: {
                                moreMenu.close()
                                root.tabSelected(modelData.id)
                            }
                        }
                    }

                    Repeater {
                        model: root.secondaryPages
                        RowLayout {
                            id: extensionRow
                            required property var modelData
                            required property int index
                            readonly property bool isResources: modelData.id === "resources"
                            width: list.width
                            spacing: 0

                            Controls.ItemDelegate {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                objectName: "sidebarMorePage-" + extensionRow.modelData.id
                                text: extensionRow.modelData.label
                                highlighted: root.currentTab === extensionRow.modelData.index
                                visible: !root.pinned.some(tab => tab.id === extensionRow.modelData.id)
                                onClicked: {
                                    moreMenu.close()
                                    root.tabSelected(extensionRow.modelData.id)
                                }
                            }
                            HnLabel {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                rawText: extensionRow.modelData.label
                                elide: Text.ElideRight
                                visible: root.pinned.some(tab => tab.id === extensionRow.modelData.id)
                            }
                            Controls.ToolButton {
                                objectName: "sidebarPin-" + extensionRow.modelData.id
                                text: extensionRow.modelData.pinned ? "★" : "☆"
                                Accessible.name: extensionRow.modelData.pinned ? qsTr("Unpin %1").arg(extensionRow.modelData.label)
                                                                              : qsTr("Pin %1").arg(extensionRow.modelData.label)
                                Controls.ToolTip.text: Accessible.name
                                Controls.ToolTip.visible: hovered
                                onClicked: {
                                    if (extensionRow.isResources)
                                        ShellRuntime.setResourcesPinned(!extensionRow.modelData.pinned)
                                    else
                                        ShellRuntime.setSidebarExtensionPinned(extensionRow.modelData.id,
                                                                              !extensionRow.modelData.pinned)
                                }
                            }
                            Controls.ToolButton {
                                text: "↑"
                                visible: !extensionRow.isResources
                                enabled: extensionRow.index > 1
                                Accessible.name: qsTr("Move %1 up").arg(extensionRow.modelData.label)
                                Controls.ToolTip.text: Accessible.name
                                Controls.ToolTip.visible: hovered
                                onClicked: ShellRuntime.moveSidebarExtension(extensionRow.modelData.id, -1)
                            }
                            Controls.ToolButton {
                                text: "↓"
                                visible: !extensionRow.isResources
                                enabled: extensionRow.index + 1 < root.secondaryPages.length
                                Accessible.name: qsTr("Move %1 down").arg(extensionRow.modelData.label)
                                Controls.ToolTip.text: Accessible.name
                                Controls.ToolTip.visible: hovered
                                onClicked: ShellRuntime.moveSidebarExtension(extensionRow.modelData.id, 1)
                            }
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.topMargin: 1
        width: 1
        color: HoloniightPalette.borderPassive
    }
}

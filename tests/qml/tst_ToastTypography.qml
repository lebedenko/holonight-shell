import QtQuick
import QtTest
import HolonightShell
import Holonight.Core

TestCase {
    name: "ToastTypography"
    visible: true
    width: 500
    height: 240
    when: windowShown

    MouseArea {
        id: outsideStack
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: 20
        height: 20
        hoverEnabled: true
    }

    Component {
        id: stackComponent

        ToastStack {
            monitorName: "DP-1"
            width: implicitWidth
            height: implicitHeight
            maximumHeight: 200
        }
    }

    function notification(id, summary, actions = []) {
        return { notifId: id, summary: summary, body: "", actions: actions, createdAtMs: Date.now() }
    }

    function cleanup() {
        NotificationService.setToastGroup([notification(42, "Test Notification")])
    }

    function verifyTitleRow(card, grouped) {
        const summary = findChild(card, "toastSummary")
        const age = findChild(card, "toastRelativeTime")
        const count = findChild(card, "expandToastGroup")
        const close = findChild(card, "closeToastEntry")
        const titleCenter = summary.mapToItem(card, 0, summary.height / 2).y
        for (const control of grouped ? [age, count, close] : [age, close]) {
            const center = control.mapToItem(card, 0, control.height / 2).y
            verify(Math.abs(center - titleCenter) <= 1)
        }
        if (grouped)
            compare(count.height, Math.max(HnMetrics.controlHeight(HnControlSize.Xs), count.implicitContentHeight))
    }

    function test_stack_hides_when_empty_and_reappears_for_the_next_toast() {
        failOnWarning(/.*Binding loop detected.*/)
        NotificationService.setToastGroup([])
        const stack = createTemporaryObject(stackComponent, this)
        verify(stack)
        compare(stack.hasToasts, false)
        compare(stack.visible, false)

        NotificationService.setToastGroup([notification(57, "Focus regression")])
        compare(stack.hasToasts, true)
        compare(stack.visible, true)
        NotificationService.setToastGroup([])
        compare(stack.hasToasts, false)
        compare(stack.visible, false)
        const next = notification(58, "Next toast")
        next.appIcon = "nonexistent-holonight-toast-icon"
        NotificationService.setToastGroup([next])
        compare(stack.hasToasts, true)
        compare(stack.visible, true)
    }

    function test_group_controls_and_member_actions() {
        const newest = notification(58, "Newest", [{ key: "open", label: "Open" }])
        newest.hasDefaultAction = true
        const oldest = notification(57, "Oldest")
        NotificationService.setToastGroup([newest, oldest])
        const stack = createTemporaryObject(stackComponent, this)
        verify(stack)
        const expand = findChild(stack, "expandToastGroup")
        verify(expand)
        compare(expand.text, "2 ▾")
        verify(expand.visible)
        const preview = findChild(stack, "toastRepeater").itemAt(0)
        verifyTitleRow(preview, true)
        mouseClick(expand)

        const collapse = findChild(stack, "collapseToastGroup")
        verify(collapse)
        collapse.hoverEnabled = true
        tryCompare(collapse, "visible", true)
        tryCompare(stack, "contentHeight", 200)
        tryVerify(() => collapse.y > 0)
        mouseMove(outsideStack, outsideStack.width / 2, outsideStack.height / 2)
        tryCompare(outsideStack, "containsMouse", true)
        mouseMove(collapse, collapse.width / 2, collapse.height / 2)
        tryCompare(collapse, "hovered", true)
        verify(collapse.background.mapToItem(collapse.parent, 0, 0).y > 1)
        const members = findChild(stack, "toastMembers")
        compare(members.count, 2)
        compare(members.itemAt(0).notifId, 58)
        compare(members.itemAt(1).notifId, 57)

        const action = findChild(members.itemAt(0), "toastActionButton")
        verify(action)
        mouseClick(action)
        compare(NotificationService.lastActionId(), 58)
        compare(NotificationService.lastActionKey(), "open")

        mouseClick(collapse)
        verify(expand.visible)
        verify(!collapse.visible)
        mouseClick(expand)
        tryVerify(() => members.itemAt(0).y > 0)
        const close = findChild(members.itemAt(0), "closeToastEntry")
        verify(close)
        mouseClick(close)
        compare(NotificationService.lastDismissId(), 58)
        compare(NotificationService.lastActionKey(), "open")

        mouseClick(collapse)
        mouseClick(preview, 50, 40)
        compare(NotificationService.lastActionId(), 58)
        compare(NotificationService.lastActionKey(), "default")
        mouseClick(findChild(preview, "closeToastEntry"))
        compare(NotificationService.lastDismissId(), 42)

        mouseClick(expand)

        NotificationService.setToastGroup([oldest])
        verify(!expand.visible)
        verify(!collapse.visible)
        compare(members.count, 0)
        verifyTitleRow(preview, false)
        tryVerify(() => stack.contentHeight < 200)
    }

    function test_large_group_scrolls_within_the_height_limit() {
        const entries = Array.from({ length: 12 }, (_, index) => notification(20 - index, "Entry " + index))
        NotificationService.setToastGroup(entries)
        const stack = createTemporaryObject(stackComponent, this)
        verify(stack)
        mouseClick(findChild(stack, "expandToastGroup"))
        const viewport = findChild(stack, "toastViewport")
        tryCompare(viewport, "interactive", true)
        compare(stack.contentHeight, 200)
        mouseWheel(viewport, 100, 130, 0, -120, Qt.NoButton)
        tryVerify(() => viewport.contentY > 0)
        NotificationService.setToastGroup([entries[0]])
        tryCompare(viewport, "interactive", false)
        tryCompare(viewport, "contentY", 0)
    }

    Component {
        id: toastComponent

        ToastItem {
            width: 430
            model: ({
                notifId: 55,
                summary: "Update available",
                body: "<b>Important</b><img src='untrusted.png'> details",
                actions: [],
                createdAtMs: Date.now()
            })
        }
    }

    function test_styled_body_keeps_supported_markup_and_drops_images() {
        const toast = createTemporaryObject(toastComponent, this)
        verify(toast)

        const body = findChild(toast, "toastBody")
        verify(body)
        compare(body.textFormat, Text.StyledText)
        verify(body.text.includes("<b>Important</b>"))
        verify(!body.text.includes("<img"))
        verify(body.implicitHeight > 0)
    }

    function test_relative_time_tracks_replaced_notification() {
        const toast = createTemporaryObject(toastComponent, this)
        verify(toast)
        const time = findChild(toast, "toastRelativeTime")
        verify(time)

        toast.model = {
            notifId: 56,
            summary: "Updated notification",
            body: "Updated body",
            actions: [],
            createdAtMs: Date.now() - 121000
        }
        compare(time.text, "2m ago")
    }
}

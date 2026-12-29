import QtQuick
import QtTest
import HolonightShell
import Holonight.Core

TestCase {
    id: testCase
    name: "StatusSlot"
    when: windowShown
    visible: true
    width: 240
    height: 100

    Component {
        id: slotComponent
        StatusSlot {
            barMonitorName: "test"
            popupId: "network"
            tooltipTitle: "Network"
            iconName: "network-wired-connected"
        }
    }
    Component { id: storageComponent; StorageWidget { barMonitorName: "test" } }
    Component { id: bluetoothComponent; BluetoothWidget { barMonitorName: "test" } }
    Component { id: audioComponent; AudioWidget { barMonitorName: "test" } }

    function init() {
        TopbarTestSeed.reset()
        mouseMove(testCase, 100, 60)
    }

    function cleanup() {
        StatusPopupSurface.setActivePopupId("")
        BluetoothTestSeed.clear()
        PopupTestSeed.disconnectStorage()
    }

    function test_interaction() {
        const slot = createTemporaryObject(slotComponent, testCase)
        const visual = findChild(slot, "statusContent")
        mouseMove(slot, 1, 1)
        tryCompare(visual, "scale", 1.04)
        tryCompare(TooltipSurface, "tooltipVisible", true)
        compare(TooltipSurface.iconName, "status:network-wired-connected")
        mousePress(slot, 1, 1)
        tryCompare(visual, "scale", 0.92)
        compare(slot.scale, 1)
        compare(slot.width, 44)
        mouseRelease(slot, 1, 1)
        compare(TooltipSurface.tooltipVisible, false)
        tryCompare(visual, "scale", 1.04)
        mouseMove(testCase, 110, 70)
        tryCompare(visual, "scale", 1)
        verify(slot.selected)
        const frame = slot.children[0]
        tryCompare(frame.border, "color", HoloniightPalette.borderActive)
        slot.pulseAttention()
        tryVerify(() => slot.attention > 0.6)
        const intensity = slot.attention
        slot.pulseAttention()
        compare(slot.attention, intensity)
        compare(visual.scale, 1)
        tryVerify(() => slot.attention > 0.98)
        tryCompare(slot, "attention", 0)
        compare(frame.border.color, HoloniightPalette.borderActive)
        verify(slot.selected)
    }

    function test_count_baseline_and_hide() {
        const slot = createTemporaryObject(slotComponent, testCase)
        slot.countTransition.connect(() => slot.pulseAttention())
        slot.trackedCount = 3
        slot.trackedCount = 3
        wait(100)
        compare(slot.attention, 0)
        slot.trackedCount = 4
        tryVerify(() => slot.attention > 0)
        slot.visible = false
        compare(slot.attention, 0)
        slot.visible = true
        wait(100)
        compare(slot.attention, 0)
    }

    function test_bluetooth() {
        BluetoothTestSeed.seed()
        const widget = createTemporaryObject(bluetoothComponent, testCase)
        compare(widget.iconName, "bluetooth-connected")
        const visual = findChild(widget, "statusContent")
        compare(visual.children.length, 1)
        compare(visual.children[0].normalColor, HoloniightPalette.textPrimary)
        BluetoothTestSeed.discovery(5)
        wait(100)
        compare(widget.attention, 0)
        BluetoothTestSeed.preview()
        tryVerify(() => widget.attention > 0)
        tryCompare(widget, "attention", 0)
        BluetoothTestSeed.seed()
        tryVerify(() => widget.attention > 0)
        BluetoothTestSeed.clear()
        BluetoothTestSeed.preview()
        wait(100)
        compare(widget.attention, 0)
    }

    function test_physical_storage() {
        PopupTestSeed.setStorageVolumeCount(1)
        const widget = createTemporaryObject(storageComponent, testCase)
        const visual = findChild(widget, "statusContent")
        function checkStorageIcon() {
            verify(widget.visible)
            compare(visual.children.length, 1)
            tryCompare(visual.children[0], "resolvedName", StorageService.statusIconName())
            compare(visual.children[0].normalColor, HoloniightPalette.textPrimary)
        }
        checkStorageIcon()
        mouseMove(widget, 1, 1)
        tryCompare(TooltipSurface, "tooltipVisible", true)
        compare(TooltipSurface.iconName, "status:" + StorageService.statusIconName())
        mouseMove(testCase, 110, 70)
        PopupTestSeed.setStorageVolumeCount(2, true)
        checkStorageIcon()
        wait(100)
        compare(widget.attention, 0)
        PopupTestSeed.setStorageVolumeCount(2, true, true)
        checkStorageIcon()
        tryVerify(() => widget.attention > 0)
        tryCompare(widget, "attention", 0)
        PopupTestSeed.setStorageVolumeCount(1, false, true)
        tryVerify(() => widget.attention > 0)
        PopupTestSeed.disconnectStorage()
        PopupTestSeed.setStorageVolumeCount(1)
        wait(100)
        compare(widget.attention, 0)
        PopupTestSeed.setStorageVolumeCount(0)
        verify(!widget.visible)
        PopupTestSeed.setStorageVolumeCount(1)
        tryVerify(() => widget.attention > 0)
    }

    function test_audio() {
        const widget = createTemporaryObject(audioComponent, testCase)
        const visual = findChild(widget, "statusContent")
        for (const state of [[10, "low"], [52, "medium"], [84, "high"], [37, "muted"]]) {
            TopbarTestSeed.setAudioState(state[0], state[1] === "muted")
            compare(widget.iconName, "audio-volume-" + state[1])
            compare(visual.children[0].normalColor, HoloniightPalette.textPrimary)
            compare(visual.children[0].negativeColor, HoloniightPalette.error)
            verify(widget.tooltipDescription.includes(state[0] + "%"))
            for (const child of visual.children)
                verify(!(child instanceof Text))
        }
        TopbarTestSeed.setAudioState(50, false)
    }
}

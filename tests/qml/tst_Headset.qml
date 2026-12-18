import QtQuick
import QtTest
import HolonightShell

TestCase {
    id: root
    name: "Headset"
    visible: true
    when: windowShown
    width: 600
    height: 1000

    Component { id: widget; HeadsetWidget { barMonitorName: "test" } }
    Component { id: popup; HeadsetPopupContent { width: implicitWidth; height: implicitHeight } }

    Component {
        id: wrapper
        StatusPopup {
            popupId: "headset"
            width: 600
            height: 800
            maximumSurfaceHeight: height
            anchorCenter: 520
            geometryReady: true
        }
    }

    function test_anchorAndReadback() {
        failOnWarning(/.*Binding loop detected.*/);
        HeadsetService.devices = [{id: "f00b:a00c", name: "Test device", level: 42,
            charging: true, sidetone: true, reported: {CAP_SIDETONE: 85}, sent: {CAP_SIDETONE: 64}}];
        const frame = createTemporaryObject(wrapper, root);
        verify(frame);
        tryVerify(() => frame.loadedContent !== null);
        waitForRendering(frame);
        compare(frame.frameX + frame.pointerX, frame.anchorCenter);
        verify(frame.frameX + frame.frameWidth <= frame.width);
        compare(frame.loadedContent.micLevel, 85);
        verify(!findChild(frame, "headsetExpand").visible);
        verify(!findChild(frame, "headsetAutoOff").visible);
        verify(!findChild(frame, "headsetPreset").visible);
    }

    function test_menuSurvivesBatteryPollAndIncludesOverflow() {
        const device = {id: "046d:0af7", name: "Logitech", level: 94, time: "47 h",
                        presets: ["Flat", "Bass Boost", "Team Chat", "Shooter", "MOBA"]};
        HeadsetService.devices = [device];
        const frame = createTemporaryObject(wrapper, root);
        tryVerify(() => frame.loadedContent !== null);
        tryCompare(frame, "entryProgress", 1);
        const preset = findChild(frame, "headsetPreset");
        // Offscreen platform hints can disable hover in the Fusion style.
        preset.hoverEnabled = true;
        mouseClick(preset);
        tryVerify(() => preset.popup.opened);
        tryVerify(() => frame.dropdownBounds.height > 100);
        const menu = frame.dropdownBounds;
        verify(menu.y + menu.height > frame.panelBottom);
        const list = preset.popup.contentItem;
        tryVerify(() => list.itemAtIndex(4) !== null);
        const delegate = list.itemAtIndex(4);
        const point = delegate.mapToItem(frame, delegate.width / 2, delegate.height / 2);
        verify(point.x >= menu.x && point.x <= menu.x + menu.width);
        verify(point.y >= menu.y && point.y <= menu.y + menu.height);
        const x = point.x;
        const y = point.y;
        mouseMove(frame, x, y);
        tryCompare(preset, "highlightedIndex", 4);
        const item = preset.popup.contentItem.currentItem;
        HeadsetService.busy = true;
        waitForRendering(frame);
        verify(preset.enabled && preset.popup.opened);
        HeadsetService.devices = [Object.assign({}, device, {level: 93, time: "46 h 30 min"})];
        HeadsetService.busy = false;
        waitForRendering(frame);
        compare(frame.loadedContent.device.level, 93);
        compare(frame.dropdownBounds, menu);
        compare(preset.highlightedIndex, 4);
        compare(preset.popup.contentItem.currentItem, item);
        const before = HeadsetService.writes;
        mouseClick(frame, x, y);
        tryCompare(HeadsetService, "writes", before + 1);
        tryCompare(frame, "dropdownBounds", Qt.rect(0, 0, 0, 0));
    }

    function test_hover() {
        HeadsetService.devices = [{id: "test", name: "Headset", level: 94}];
        const bar = createTemporaryObject(widget, root);
        mouseMove(bar, bar.width / 2, bar.height / 2);
        const visual = findChild(bar, "statusContent");
        tryCompare(visual, "scale", 1.04);
        compare(bar.scale, 1);
        mouseMove(root, 200, 200);
        tryCompare(visual, "scale", 1);
    }

    function cleanup() {
        HeadsetService.busy = false;
        HeadsetService.devices = [];
        StatusPopupSurface.setActivePopupId("");
    }

    function test_visibilityAndControls() {
        failOnWarning(/.*Binding loop detected.*/);
        const bar = createTemporaryObject(widget, root);
        verify(bar);
        compare(bar.implicitWidth, 0);
        verify(!bar.visible);
        HeadsetService.devices = [{id: "046d:0af7", name: "Logitech", level: 94, time: "47 h",
            charging: false, sidetone: true, autoOff: true, presets: ["Flat", "Bass Boost"],
            eq: {bands: 5, min: -12, max: 12, step: 1, baseline: 0}}];
        verify(bar.visible);
        compare(bar.implicitWidth, 44);
        StatusPopupSurface.setActivePopupId("headset");
        const writes = HeadsetService.writes;
        const queries = HeadsetService.queries;
        const panel = createTemporaryObject(popup, root);
        verify(panel);
        waitForRendering(panel);
        compare(HeadsetService.queries, queries + 1);
        compare(HeadsetService.writes, writes);
        compare(panel.micLevel, -1);
        verify(panel.implicitWidth >= 340);
        const initial = panel.implicitHeight;
        verify(initial > 100);
        mouseClick(findChild(panel, "headsetExpand"));
        tryVerify(() => panel.implicitHeight > initial);
        const band = findChild(panel, "headsetBand0");
        verify(band);
        band.value = 3;
        band.moved();
        compare(panel.draft[0], 3);
        findChild(panel, "headsetReset").clicked();
        compare(panel.draft[0], 0);
        compare(HeadsetService.writes, writes);
        const mic = findChild(panel, "headsetSidetone");
        mousePress(mic, 10, mic.height / 2);
        mouseMove(mic, mic.width / 2, mic.height / 2);
        compare(HeadsetService.writes, writes);
        mouseRelease(mic, mic.width / 2, mic.height / 2);
        compare(HeadsetService.writes, writes + 1);
        findChild(panel, "headsetApply").clicked();
        findChild(panel, "headsetOff").clicked();
        findChild(panel, "headsetPreset").activated(1);
        findChild(panel, "headsetAutoOff").activated(0);
        compare(HeadsetService.writes, writes + 5);
        panel.height = 150;
        tryVerify(() => panel.viewportItem.interactive);
        HeadsetService.devices = [];
        compare(bar.implicitWidth, 0);
        verify(!StatusPopupSurface.popupVisible);
        verify(!findChild(panel, "headsetExpand").visible);
    }
}

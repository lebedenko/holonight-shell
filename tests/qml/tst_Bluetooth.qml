import HolonightShell
import Holonight.Core
import QtQuick
import QtQuick.Controls as Controls
import QtTest

TestCase {
    id: testCase

    Rectangle {
        anchors.fill: parent
        z: -1
        color: HoloniightPalette.background
    }

    function init() {
        BluetoothTestSeed.seed();
    }

    function cleanup() {
        BluetoothService.setActive(false);
        BluetoothTestSeed.clear();
    }

    function test_initialFocusAndReopen() {
        const popup = createTemporaryObject(popupComponent, testCase);
        verify(popup !== null);
        const power = findChild(popup, "bluetoothPower");
        tryCompare(power, "activeFocus", true);
        keyClick(Qt.Key_Tab);
        verify(!power.activeFocus);
        keyClick(Qt.Key_Backtab);
        tryCompare(power, "activeFocus", true);
        popup.visible = false;
        popup.visible = true;
        tryCompare(power, "activeFocus", true);
    }

    function test_rowBatteryAndKeyboard() {
        const row = createTemporaryObject(rowComponent, testCase, {
            "record": {
                "id": "test",
                "name": "A very long device name that should elide within the row width",
                "connected": true,
                "paired": true,
                "busy": false
            }
        });
        verify(row !== null);
        compare(findChild(row, "battery-test").visible, false);
        row.record = {
            "id": "test",
            "name": "Headphones",
            "connected": true,
            "paired": true,
            "busy": false,
            "battery": 0
        };
        compare(findChild(row, "battery-test").visible, true);
        const button = findChild(row, "device-test");
        const spy = createTemporaryObject(spyComponent, testCase, {
            "target": row,
            "signalName": "expansionRequested"
        });
        button.forceActiveFocus();
        keyClick(Qt.Key_Space);
        compare(spy.count, 1);
        row.record = {
            "id": "test",
            "name": "Headphones",
            "connected": true,
            "paired": true,
            "busy": true
        };
        compare(button.enabled, false);
    }

    Component {
        id: pairingComponent
        BluetoothPairing {
            width: 280
            controller: QtObject {
                property var interaction: ({})
                signal pairingRequested()
            }
        }
    }

    function test_pairingIdentityAndFocus() {
        const prompt = createTemporaryObject(pairingComponent, testCase);
        const identity = findChild(prompt, "bluetoothPairingIdentity");
        const name = "WirelessKeyboard".repeat(4);
        for (const kind of ["confirmation", "pin-entry", "passkey-entry", "pin-display", "passkey-display",
                            "service-authorization", "pairing-authorization"]) {
            prompt.controller.interaction = {id: "request", kind: kind, deviceId: "/device/1",
                                             deviceName: name, deviceAddress: "AA:BB"};
            prompt.controller.pairingRequested();
            compare(identity.rawText, name + " (AA:BB)");
            const control = kind.endsWith("entry") ? "Input" : kind.endsWith("display") ? "Cancel" : "Accept";
            tryCompare(findChild(prompt, "bluetoothPairing" + control), "activeFocus", true);
        }
        prompt.controller.interaction = {id: "request", deviceId: "/device/1", deviceAddress: "AA:BB"};
        compare(identity.rawText, "AA:BB");
        prompt.controller.interaction = {id: "request", deviceId: "/device/1"};
        compare(identity.rawText, "/device/1");
    }

    function test_incomingPairingFocus() {
        BluetoothTestSeed.pairing();
        const frame = createTemporaryObject(wrapperComponent, testCase, {geometryReady: true});
        tryVerify(() => frame.loadedContent !== null);
        const popup = frame.loadedContent;
        tryCompare(findChild(popup, "bluetoothPairingAccept"), "activeFocus", true);
        compare(findChild(popup, "bluetoothPairingIdentity").rawText, "Phone");
        BluetoothService.cancelPairing();
    }

    function test_adapterEscapePreservesSelection() {
        const frame = createTemporaryObject(wrapperComponent, testCase, {geometryReady: true});
        tryCompare(frame, "entryProgress", 1);
        const popup = frame.loadedContent;
        verify(popup);
        const selector = findChild(popup, "bluetoothAdapterSelector");
        selector.forceActiveFocus(Qt.TabFocusReason);
        const original = selector.currentIndex;
        keyClick(Qt.Key_Space);
        tryCompare(selector.popup, "opened", true);
        tryVerify(() => frame.dropdownBounds.width > 0 && frame.dropdownBounds.height > 0);
        const menu = selector.popup;
        compare(frame.dropdownBounds, menu.parent.mapToItem(null, Qt.rect(menu.x, menu.y, menu.width, menu.height)));
        keyClick(original === 0 ? Qt.Key_Down : Qt.Key_Up);
        verify(original >= 0);
        verify(selector.highlightedIndex !== original);
        keyClick(Qt.Key_Escape);
        tryCompare(selector.popup, "visible", false);
        compare(selector.currentIndex, original);
        compare(BluetoothService.selectedId, "adapter");
        compare(frame.dropdownBounds, Qt.rect(0, 0, 0, 0));
        keyClick(Qt.Key_Space);
        tryCompare(selector.popup, "opened", true);
        keyClick(original === 0 ? Qt.Key_Down : Qt.Key_Up);
        keyClick(Qt.Key_Return);
        tryCompare(BluetoothService, "selectedId", "other");
        tryCompare(frame, "dropdownBounds", Qt.rect(0, 0, 0, 0));
    }

    function test_expansionActionsAndAdapterChange() {
        const popup = createTemporaryObject(popupComponent, testCase);
        verify(popup !== null);
        waitForRendering(popup);
        const headphones = findChild(popup, "device-headphones");
        const expand = findChild(popup, "expand-headphones");
        compare(expand.icon.name, "chevron-right");
        expand.forceActiveFocus();
        keyClick(Qt.Key_Space);
        compare(popup.expandedId, "headphones");
        compare(expand.icon.name, "chevron-down");
        keyClick(Qt.Key_Space);
        compare(popup.expandedId, "");
        compare(expand.icon.name, "chevron-right");
        mouseClick(headphones);
        compare(popup.expandedId, "headphones");
        verify(findChild(popup, "expandedAction-headphones").visible);
        mouseClick(findChild(popup, "device-keyboard"));
        compare(popup.expandedId, "keyboard");
        verify(!findChild(popup, "expandedAction-headphones").visible);
        mouseClick(findChild(popup, "expandedAction-keyboard"));
        tryCompare(findChild(popup, "expandedAction-keyboard"), "enabled", false);
        compare(popup.expandedId, "keyboard");
        BluetoothTestSeed.fail();
        BluetoothService.selectAdapter("other");
        compare(popup.expandedId, "");
        compare(findChild(popup, "bluetoothDevices").count, 0);
        compare(findChild(popup, "bluetoothSummary").rawText, "Bluetooth is off");
        BluetoothService.selectAdapter("adapter");
        popup.expandedId = "headphones";
        BluetoothTestSeed.clear();
        compare(popup.expandedId, "");
    }

    function checkScanButton(button, scanning, enabled) {
        tryCompare(button, "enabled", enabled);
        compare(button.text, scanning ? "Stop scanning" : "Start scanning");
        compare(findChild(button, "bluetoothSearchIcon").visible, !scanning);
        compare(findChild(button, "bluetoothStopIcon").visible, scanning);
        compare(findChild(button, "bluetoothScanArc").visible, scanning);
        compare(findChild(button, "bluetoothScanRotation").running, scanning);
    }

    function test_scanAndPairingVisibility() {
        const popup = createTemporaryObject(popupComponent, testCase);
        waitForRendering(popup);
        const button = findChild(popup, "bluetoothScan");
        checkScanButton(button, false, true);
        const width = button.implicitWidth;
        BluetoothService.setActive(true);
        checkScanButton(button, true, false);
        BluetoothTestSeed.complete();
        checkScanButton(button, true, true);
        compare(button.implicitWidth, width);
        const arc = findChild(button, "bluetoothScanArc");
        tryVerify(() => arc.rotation > 0);
        compare(findChild(button, "bluetoothStopIcon").rotation, 0);
        popup.visible = false;
        compare(findChild(button, "bluetoothScanRotation").running, false);
        popup.visible = true;
        checkScanButton(button, true, true);

        BluetoothTestSeed.pairing();
        const pairing = findChild(popup, "bluetoothPairing");
        verify(pairing.visible);
        mouseClick(button);
        BluetoothTestSeed.complete();
        checkScanButton(button, false, true);
        verify(pairing.visible);
        button.forceActiveFocus(Qt.TabFocusReason);
        keyClick(Qt.Key_Space);
        BluetoothTestSeed.complete();
        checkScanButton(button, true, true);
        verify(pairing.visible);
    }

    function test_scanUnavailable() {
        const popup = createTemporaryObject(popupComponent, testCase);
        const button = findChild(popup, "bluetoothScan");
        BluetoothService.selectAdapter("other");
        BluetoothService.setActive(true);
        checkScanButton(button, false, false);
        BluetoothTestSeed.clear();
        checkScanButton(button, false, false);
    }

    function test_scanFailureAndRetry() {
        const popup = createTemporaryObject(popupComponent, testCase);
        const button = findChild(popup, "bluetoothScan");
        BluetoothService.setActive(true);
        checkScanButton(button, true, false);
        waitForRendering(popup);
        BluetoothTestSeed.fail();
        checkScanButton(button, false, true);
        verify(BluetoothService.errorMessage.length > 0);
        mouseClick(button);
        BluetoothTestSeed.complete();
        checkScanButton(button, true, true);
        compare(BluetoothService.errorMessage, "");
    }

    function test_pairAndDisconnectDispatch() {
        const popup = createTemporaryObject(popupComponent, testCase);
        BluetoothService.setActive(true);
        BluetoothTestSeed.complete();
        tryCompare(findChild(popup, "bluetoothScan"), "enabled", true);
        mouseClick(findChild(popup, "action-phone"));
        tryCompare(findChild(popup, "action-phone"), "enabled", false);
        compare(popup.expandedId, "");
        waitForRendering(popup);
        BluetoothTestSeed.fail();
        tryCompare(findChild(popup, "action-phone"), "enabled", true);
        mouseClick(findChild(popup, "device-headphones"));
        mouseClick(findChild(popup, "expandedAction-headphones"));
        tryCompare(findChild(popup, "expandedAction-headphones"), "enabled", false);
        waitForRendering(popup);
        BluetoothTestSeed.fail();
    }
    function test_settingsNavigationAndDismissal() {
        const popup = createTemporaryObject(popupComponent, testCase);
        const hides = StatusPopupSurface.hideCount;
        mouseClick(findChild(popup, "bluetoothSettings"));
        compare(SettingsNavigationService.lastOpenedPage, "bluetooth");
        compare(StatusPopupSurface.hideCount, hides + 1);
    }
    function test_sixDevicePreviewAndConstrainedHeight() {
        BluetoothTestSeed.preview();
        BluetoothService.setActive(true);
        BluetoothService.scan(true);
        tryVerify(() => BluetoothService.selectedAdapter.busy);
        BluetoothTestSeed.complete();
        tryVerify(() => !BluetoothService.selectedAdapter.busy);
        const popup = createTemporaryObject(popupComponent, testCase, {
            "height": 680
        });
        verify(popup !== null);
        waitForRendering(popup);
        compare(BluetoothService.devices.length, 6);
        compare(findChild(popup, "bluetoothSummary").rawText, "2 devices connected");
        popup.height = popup.implicitHeight;
        waitForRendering(popup);
        grabImage(popup).save(controlsEvidence.capturePath("bluetooth-popup-preview.png"));
        const viewport = findChild(popup, "bluetoothDevices");
        viewport.contentY = viewport.originY + viewport.contentHeight - viewport.height;
        tryCompare(viewport, "atYEnd", true);
        waitForRendering(popup);
        grabImage(popup).save(controlsEvidence.capturePath("bluetooth-popup-bottom-preview.png"));
        viewport.positionViewAtBeginning();
        popup.expandedId = "headphones";
        waitForRendering(popup);
        grabImage(popup).save(controlsEvidence.capturePath("bluetooth-popup-expanded-preview.png"));
        // Leave less room than a section label and one row under either control style.
        popup.height = popup.headerExtent + popup.footerExtent + 64;
        tryVerify(() => popup.viewportItem.interactive);
        verify(!viewport.interactive);
        tryCompare(viewport, "height", viewport.contentHeight);
        compare(popup.expandedId, "headphones");
        popup.height = 680;
        tryVerify(() => viewport.interactive && !popup.viewportItem.interactive);
        compare(popup.expandedId, "headphones");
        verify(findChild(popup, "bluetoothDevices").clip);
        verify(popup.viewportItem.clip);
    }

    function test_constrainedPairingAndDevices() {
        const popup = createTemporaryObject(popupComponent, testCase, {height: 160});
        const view = popup.viewportItem;
        const list = findChild(popup, "bluetoothDevices");
        function revealed(item) {
            const top = item.mapToItem(view, 0, 0).y;
            return top >= -0.001 && top + item.height <= view.height + 0.001;
        }
        BluetoothTestSeed.pairing();
        const accept = findChild(popup, "bluetoothPairingAccept");
        tryVerify(() => accept.activeFocus && revealed(accept));
        verify(view.interactive && !list.interactive);
        BluetoothService.cancelPairing();
        list.forceActiveFocus(Qt.TabFocusReason);
        keyClick(Qt.Key_End);
        tryVerify(() => list.currentIndex === list.count - 1 && revealed(list.currentItem));
        keyClick(Qt.Key_Return);
        tryVerify(() => list.currentItem.controlsFocused && revealed(popup.Window.window.activeFocusItem));
        const selected = list.currentIndex;
        popup.height = 700;
        tryVerify(() => popup.pinned && !view.interactive);
        compare(list.currentIndex, selected);
        verify(list.currentItem.controlsFocused);
    }

    function test_deviceCollectionHasOneBoundedViewport() {
        BluetoothTestSeed.manyDevices();
        BluetoothService.setActive(true);
        BluetoothTestSeed.complete();
        tryVerify(() => !BluetoothService.selectedAdapter.busy);
        const popup = createTemporaryObject(popupComponent, testCase, {
            height: 900
        });
        waitForRendering(popup);
        const viewport = findChild(popup, "bluetoothDevices");
        const cue = findChild(popup, "bluetoothScrollCue");
        verify(cue);
        verify(viewport.contentHeight > viewport.height);
        verify(viewport.height <= 5 * 68);
        verify(!popup.viewportItem.interactive);
        tryCompare(viewport, "atYBeginning", true);
        tryCompare(cue, "visible", true);
        viewport.positionViewAtEnd();
        tryCompare(viewport, "atYEnd", true);
        tryCompare(cue, "visible", false);
        // Keep the cue hidden within the final few pixels of scrolling.
        viewport.contentY -= 2;
        compare(viewport.atYEnd, false);
        compare(cue.visible, false);
        viewport.positionViewAtBeginning();
        tryCompare(viewport, "atYBeginning", true);
        tryCompare(cue, "visible", true);

        BluetoothTestSeed.seed();
        tryVerify(() => viewport.contentHeight > 0 && viewport.contentHeight <= viewport.height);
        tryCompare(cue, "visible", false);
    }
    function test_wholeRowHover() {
        const row = createTemporaryObject(rowComponent, testCase, {
            record: {
                id: "hover",
                name: "Keyboard",
                icon: "input-keyboard",
                connected: true,
                battery: 50
            }
        });
        waitForRendering(row);
        const background = findChild(row, "rowBackground-hover");
        mouseMove(row, 390, 32);
        tryCompare(background, "color", HoloniightPalette.surfaceHover);
        mouseMove(row, 80, 32);
        compare(background.color, HoloniightPalette.surfaceHover);
        mousePress(row, 80, 32);
        compare(background.color, HoloniightPalette.surfaceElevated);
        mouseRelease(row, 80, 32);
        compare(background.color, HoloniightPalette.surfaceHover);
        mouseMove(testCase, 499, 699);
        tryCompare(background, "color", "#00000000");
    }
    function test_tooltipRequiresTruncationAndMainHover() {
        const row = createTemporaryObject(rowComponent, testCase, {
            record: {
                id: "tooltip",
                name: "Short",
                connected: false,
                paired: false
            }
        });
        waitForRendering(row);
        const button = findChild(row, "device-tooltip");
        const label = findChild(row, "name-tooltip");
        button.hoverEnabled = true;
        mouseMove(button, 30, 30);
        tryCompare(button, "hovered", true);
        verify(!label.truncated);
        verify(!button.Controls.ToolTip.visible);
        row.record = {
            id: "tooltip",
            name: "A very long Bluetooth device name repeated to exceed the available label width",
            connected: false,
            paired: false
        };
        tryCompare(label, "truncated", true);
        tryCompare(button.Controls.ToolTip, "visible", true);
        mouseMove(findChild(row, "action-tooltip"), 50, 15);
        tryCompare(button.Controls.ToolTip, "visible", false);
    }

    function test_expandedCardPaddingAndSingleAction() {
        const row = createTemporaryObject(rowComponent, testCase, {
            record: {
                id: "card",
                name: "Keyboard",
                connected: false,
                paired: true
            }
        });
        waitForRendering(row);
        compare(row.implicitHeight, 64);
        verify(!findChild(row, "action-card").visible);
        verify(!findChild(row, "expandedAction-card").visible);
        row.expanded = true;
        row.height = Qt.binding(() => row.implicitHeight);
        const action = findChild(row, "expandedAction-card");
        const expand = findChild(row, "expand-card");
        const main = findChild(row, "device-card");
        const background = findChild(row, "rowBackground-card");
        tryVerify(() => action.visible && row.height > 64);
        waitForRendering(row);
        compare(main.mapToItem(row, 0, 0).x, 12);
        compare(expand.mapToItem(row, expand.width, 0).x, row.width - 12);
        compare(action.mapToItem(row, action.width, action.height).x, row.width - 12);
        compare(action.mapToItem(row, 0, action.height).y, row.height - 12);
        compare(background.height, row.height);
        compare(background.radius, 8);
        compare(background.border.width, 1);
        compare(background.border.color, HoloniightPalette.borderPassive);
        compare(background.color, HoloniightPalette.surfaceRaised);
    }

    function test_batteryColumnDoesNotShiftAtOneHundredPercent() {
        const row = createTemporaryObject(rowComponent, testCase, {
            record: {
                id: "battery",
                name: "Headphones",
                connected: true,
                paired: true,
                battery: 9
            }
        });
        waitForRendering(row);
        const battery = findChild(row, "battery-battery");
        const position = battery.mapToItem(row, 0, 0).x;
        const width = battery.width;
        row.record = {
            id: "battery",
            name: "Headphones",
            connected: true,
            paired: true,
            battery: 100
        };
        waitForRendering(row);
        compare(battery.mapToItem(row, 0, 0).x, position);
        compare(battery.width, width);
        compare(width, 84);
    }

    function test_collectionNavigationAcrossSectionsAndDiscovery() {
        BluetoothTestSeed.discovery(3);
        BluetoothService.setActive(true);
        BluetoothTestSeed.complete();
        const popup = createTemporaryObject(popupComponent, testCase);
        waitForRendering(popup);
        const list = findChild(popup, "bluetoothDevices");
        verify(list.count >= 3);
        list.forceActiveFocus();
        keyClick(Qt.Key_End);
        compare(list.currentIndex, list.count - 1);
        keyClick(Qt.Key_Home);
        compare(list.currentIndex, 0);
        keyClick(Qt.Key_Down);
        compare(list.currentIndex, 1);
        verify(list.currentItem.keyboardCursor);
        const identity = list.currentItem.record.id;
        BluetoothTestSeed.discovery(8);
        waitForRendering(popup);
        compare(list.currentItem.record.id, identity);
        keyClick(Qt.Key_PageDown);
        verify(list.currentIndex > 1);
        keyClick(Qt.Key_End);
        compare(list.currentIndex, list.count - 1);
        keyClick(Qt.Key_Down);
        compare(list.currentIndex, list.count - 1);
        // Navigation never dispatches a device action.
        verify(!BluetoothService.devices.some(device => device.busy));
    }

    function test_profileCountsAndModifierIsolation() {
        BluetoothTestSeed.discovery(8);
        BluetoothService.setActive(true);
        BluetoothTestSeed.complete();
        const popup = createTemporaryObject(popupComponent, testCase);
        waitForRendering(popup);
        const list = findChild(popup, "bluetoothDevices");
        list.forceActiveFocus();
        keyClick(Qt.Key_Home);
        keyClick(Qt.Key_J, Qt.AltModifier);
        compare(list.currentIndex, 0);
        keyClick(Qt.Key_J);
        compare(list.currentIndex, HnInputPreferences.vimNavigation ? 1 : 0);
        if (HnInputPreferences.vimNavigation) {
            keyClick(Qt.Key_2);
            keyClick(Qt.Key_J);
            compare(list.currentIndex, 3);
            keyClick(Qt.Key_G);
            keyClick(Qt.Key_G);
            compare(list.currentIndex, 0);
            keyClick(Qt.Key_D, Qt.ControlModifier);
            verify(list.currentIndex > 0);
            keyClick(Qt.Key_G, Qt.ShiftModifier);
            compare(list.currentIndex, list.count - 1);
            keyClick(Qt.Key_K, Qt.ControlModifier);
            verify(findChild(popup, "bluetoothPower").activeFocus);
            keyClick(Qt.Key_J, Qt.ControlModifier);
            verify(list.activeFocus);
            keyClick(Qt.Key_J, Qt.ControlModifier);
            verify(findChild(popup, "bluetoothScan").activeFocus);
            keyClick(Qt.Key_K, Qt.ControlModifier);
            verify(list.activeFocus);
            keyClick(Qt.Key_Home);
            keyClick(Qt.Key_L);
            const action = findChild(popup, "expandedAction-headphones");
            tryCompare(action, "activeFocus", true);
            const current = list.currentIndex;
            keyClick(Qt.Key_J);
            compare(list.currentIndex, current);
            keyClick(Qt.Key_H);
            verify(list.activeFocus);
        }
        verify(!BluetoothService.devices.some(device => device.busy));
    }

    function test_discoveryPreservesFocusedAction() {
        BluetoothTestSeed.discovery(1);
        BluetoothService.setActive(true);
        BluetoothTestSeed.complete();
        const popup = createTemporaryObject(popupComponent, testCase);
        waitForRendering(popup);
        popup.expandedId = "headphones";
        const action = findChild(popup, "expandedAction-headphones");
        action.forceActiveFocus(Qt.TabFocusReason);
        verify(!findChild(popup, "bluetoothDevices").currentItem.keyboardCursor);
        BluetoothTestSeed.discovery(4);
        waitForRendering(popup);
        compare(findChild(popup, "expandedAction-headphones"), action);
        verify(action.activeFocus);
        compare(popup.expandedId, "headphones");
    }

    function test_sectionsAndPendingError() {
        const popup = createTemporaryObject(popupComponent, testCase);
        verify(popup !== null);
        waitForRendering(popup);
        compare(BluetoothService.devices.length, 3);
        compare(BluetoothService.devices[0].section, "Connected");
        compare(BluetoothService.devices[1].section, "Paired");
        compare(BluetoothService.devices[2].section, "Available");
        BluetoothService.action("keyboard", "connect");
        tryVerify(() => {
            return BluetoothService.devices[1].busy;
        });
        wait(1);
        BluetoothTestSeed.fail();
        tryVerify(() => {
            return BluetoothService.errorMessage.length > 0;
        });
    }

    function test_widgetAndPairing() {
        const widget = createTemporaryObject(widgetComponent, testCase);
        verify(widget !== null);
        compare(widget.visible, true);
        compare(BluetoothService.connectedCount, 1);
        verify(BluetoothService.tooltip.indexOf("72%") >= 0);
        const popup = createTemporaryObject(popupComponent, testCase);
        verify(popup !== null);
        waitForRendering(popup);
        BluetoothTestSeed.pairing();
        compare(BluetoothService.interaction.code, "000042");
        BluetoothService.cancelPairing();
        verify(!BluetoothService.interaction.id);
        BluetoothTestSeed.clear();
        tryCompare(widget, "visible", false);
    }

    name: "Bluetooth"
    when: windowShown
    visible: true
    width: 500
    height: 700

    Component {
        id: wrapperComponent
        StatusPopup {
            popupId: "bluetooth"
            maximumSurfaceHeight: 1200
            width: 560
            height: 600
        }
    }

    Component {
        id: popupComponent

        BluetoothPopupContent {
            width: 480
            height: 600
        }
    }

    Component {
        id: widgetComponent

        BluetoothWidget {
            barMonitorName: "test"
            height: 32
        }
    }

    Component {
        id: rowComponent

        BluetoothDeviceRow {
            width: 480
        }
    }

    Component {
        id: spyComponent

        SignalSpy {}
    }
}

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import QtTest
import HolonightShell
import Holonight.Core

TestCase {
    id: root
    name: "PopupContentSizing"
    width: 1200
    height: 1200
    visible: true
    when: windowShown

    Component { id: audio; AudioPopupContent {} }
    Component { id: network; NetworkPopupContent {} }
    Component { id: battery; BatteryPopupContent {} }
    Component { id: storage; StoragePopupContent {} }
    Component { id: storageRow; StorageVolumeCard {} }
    Component { id: weather; WeatherPopupContent {} }
    Component { id: currentWeather; WeatherCurrentSection {} }

    Component { id: keyboard; KeyboardLayoutPopupContent {} }

    Component { id: backdrop; Rectangle { color: HoloniightPalette.surfaceRaised } }
    Component { id: bluetooth; BluetoothPopupContent {} }

    function test_aligned_popup_data() {
        return [{tag: "network", component: network, divider: "currentConnectionSeparator"},
                {tag: "bluetooth", component: bluetooth, divider: "bluetoothFooterSeparator"},
                {tag: "storage", component: storage}]
    }

    function checkStroke(image, popup, divider, vertical) {
        const point = divider.mapToItem(popup, divider.width / 2, divider.height / 2)
        const x = Math.floor(point.x * popup.dpr)
        const y = Math.floor(point.y * popup.dpr)
        const sample = delta => vertical ? image.pixel(x + delta, y) : image.pixel(x, y + delta)
        const background = sample(-4)
        let painted = 0
        for (let i = -3; i <= 3; ++i)
            if (!Qt.colorEqual(sample(i), background)) ++painted
        compare(painted, 1, divider.objectName)
    }

    function test_aligned_popup(data) {
        failOnWarning(/.*Binding loop detected.*/)
        if (data.tag === "bluetooth") BluetoothTestSeed.seed()
        if (data.tag === "storage") PopupTestSeed.setStorageVolumeCount(4, false, true, 2)
        const panel = createTemporaryObject(backdrop, root, {y: 31, width: 600, height: 741})
        const popup = createTemporaryObject(data.component, panel, {width: panel.width, height: panel.height})
        waitForRendering(popup)
        panel.width = popup.width = Math.ceil(popup.implicitWidth)
        panel.height = popup.height = Math.ceil(popup.implicitHeight)
        waitForRendering(popup, 200)
        const view = popup.viewportItem
        compare(popup.headerSpacing, 16)
        compare(popup.contentSpacing, data.tag === "storage" ? 4 : 16)
        const image = controlsEvidence.captureItem(popup)
        verify(image.save(controlsEvidence.capturePath(data.tag + "-popup-" + popup.dpr + ".png")))
        checkStroke(image, popup, findChild(popup, "popupHeaderSeparator"), false)
        if (data.divider)
            checkStroke(image, popup, findChild(popup, data.divider), data.tag === "bluetooth")
        for (const h of [741, 97, 615]) {
            popup.height = h
            waitForPolish(popup)
            compare(popup.pinned, h !== 97)
            const body = findChild(popup, "popupTraceBody")
            for (const y of [view.mapToItem(null, 0, 0).y, view.mapToItem(null, 0, view.height).y,
                             body.mapToItem(null, 0, 0).y, popup.headerItem.mapToItem(null, 0, 0).y,
                             popup.footerItem ? popup.footerItem.mapToItem(null, 0, 0).y : 0]) {
                fuzzyCompare(y * popup.dpr, Math.round(y * popup.dpr), 0.001)
            }
            if (popup.dpr === 1 && popup.headerItem.height === 85)
                compare(body.mapToItem(null, 0, 0).y, 132)
        }
    }

    function test_header_spacing_data() {
        return [
            { tag: "battery", component: battery },
            { tag: "storage", component: storage },
            { tag: "keyboard", component: keyboard }
        ]
    }

    function test_header_spacing(data) {
        const popup = createTemporaryObject(data.component, root, { width: 600, height: 800 })
        const header = popup.headerItem
        const title = findChild(header, "popupTitle")
        const divider = findChild(header, "popupHeaderSeparator")
        waitForRendering(popup)
        compare(header.extraPreferredWidth, 32)
        for (let i = 0; i < 2; ++i) {
            const preferred = header.implicitWidth
            header.extraPreferredWidth = 0
            compare(header.implicitWidth, preferred - 32)
            header.extraPreferredWidth = 32
            popup.width = preferred
            waitForRendering(popup)
            verify(!title.truncated)
            popup.width = 180
            tryVerify(() => title.truncated)
            compare(divider.width, popup.width)
            if (header.trailingItem) {
                const value = header.trailingItem
                fuzzyCompare(value.mapToItem(header, value.width, 0).x, popup.width, 1)
            }
            if (i === 0) {
                title.font.pointSize *= 2
                tryVerify(() => header.implicitWidth > preferred)
            }
        }
    }

    function test_natural_size_data() {
        return [
            { tag: "audio", component: audio },
            { tag: "network", component: network },
            { tag: "battery", component: battery },
            { tag: "storage", component: storage },
            { tag: "weather", component: weather }
        ]
    }

    function test_natural_size(data) {
        failOnWarning(/.*Binding loop detected.*/)
        const popup = createTemporaryObject(data.component, root, { width: 800, height: 1000 })
        verify(popup)
        tryVerify(() => popup.implicitWidth > 0 && popup.implicitHeight > 0)
        popup.width = Math.ceil(popup.implicitWidth)
        waitForRendering(popup)
        const desiredHeight = popup.implicitHeight
        popup.height = Math.ceil(desiredHeight)
        waitForRendering(popup)
        fuzzyCompare(popup.implicitHeight, desiredHeight, 1)
        const viewport = data.tag === "weather" ? findChild(popup, "weatherViewport") : popup.viewportItem
        verify(viewport)
        verify(!viewport.interactive)
        popup.height = 100
        tryVerify(() => viewport.interactive)
        fuzzyCompare(popup.implicitHeight, desiredHeight, 1)
    }

    function test_header_font_metrics_contribute_to_natural_height() {
        const popup = createTemporaryObject(network, root, { width: 600, height: 800 })
        verify(popup)
        const title = findChild(popup, "popupTitle")
        verify(title)
        waitForRendering(popup)
        const normal = popup.implicitHeight
        title.font.pointSize = title.font.pointSize * 4
        tryVerify(() => popup.implicitHeight > normal)
    }

    function test_audio_expansion_changes_height_without_changing_width() {
        const popup = createTemporaryObject(audio, root, { width: 800, height: 1000 })
        verify(popup)
        popup.outputExpanded = false
        popup.inputExpanded = false
        waitForRendering(popup)
        const collapsed = popup.implicitHeight
        const width = popup.implicitWidth
        popup.outputExpanded = true
        tryVerify(() => popup.implicitHeight > collapsed)
        fuzzyCompare(popup.implicitWidth, width, 1)
        popup.outputExpanded = false
        tryVerify(() => Math.abs(popup.implicitHeight - collapsed) < 1)
    }

    function test_network_information_expands_content() {
        const popup = createTemporaryObject(network, root, { width: 800, height: 1000 })
        verify(popup)
        waitForRendering(popup)
        const collapsed = popup.implicitHeight
        popup.infoOpen = true
        tryVerify(() => popup.implicitHeight > collapsed)
        popup.infoOpen = false
        tryVerify(() => Math.abs(popup.implicitHeight - collapsed) < 1)
    }

    function test_password_entry_survives_popup_resize() {
        const popup = createTemporaryObject(network, root, { width: 600, height: 700 })
        verify(popup)
        popup.passwordPrompt.network = { ssid: "A long network name for the password prompt" }
        popup.passwordPrompt.open()
        popup.passwordPrompt.passwordText = "test passphrase"
        popup.width = 320
        popup.height = 240
        waitForRendering(popup)
        compare(popup.passwordPrompt.passwordText, "test passphrase")
        verify(popup.passwordPrompt.height <= popup.height)
        verify(popup.passwordPrompt.width <= popup.width)
        popup.passwordPrompt.close()
    }

    function test_weather_natural_width_fits_six_hourly_cards() {
        const popup = createTemporaryObject(weather, root, { width: 800, height: 1200 })
        verify(popup)
        popup.width = Math.ceil(popup.implicitWidth)
        const hourly = findChild(popup, "weatherHourlyList")
        verify(hourly)
        tryVerify(() => hourly.itemAtIndex(5) !== null)
        const sixth = hourly.itemAtIndex(5)
        verify(sixth.x + sixth.width <= hourly.width + 1)
    }

    function test_weather_natural_width_places_sun_events_side_by_side() {
        failOnWarning(/.*Binding loop detected.*/)
        const popup = createTemporaryObject(weather, root, { width: 800, height: 1200 })
        verify(popup)
        popup.width = Qt.binding(() => Math.ceil(popup.implicitWidth))
        const sunrise = findChild(popup, "weatherSunrise")
        const sunset = findChild(popup, "weatherSunset")
        verify(sunrise && sunset)
        tryVerify(() => Math.abs(sunrise.y - sunset.y) <= 1)
        waitForRendering(popup)
        fuzzyCompare(sunrise.y, sunset.y, 1)
        verify(sunset.x >= sunrise.x + sunrise.width)
        verify(sunset.x + sunset.width <= sunset.parent.width + 1)
        const naturalWidth = popup.implicitWidth
        popup.width = 240
        waitForRendering(popup)
        fuzzyCompare(popup.implicitWidth, naturalWidth, 1)
    }

    function test_temperature_unit_adjacency_data() {
        return [
            { tag: "single digit", temperature: 7, hasData: true },
            { tag: "double digit", temperature: 23, hasData: true },
            { tag: "negative", temperature: -12, hasData: true },
            { tag: "three digits", temperature: 123, hasData: true },
            { tag: "no data", temperature: 0, hasData: false }
        ]
    }

    function test_temperature_unit_adjacency(data) {
        TopbarTestSeed.setWeatherHasData(data.hasData)
        TopbarTestSeed.setWeatherTemperature(data.temperature)
        const hero = createTemporaryObject(currentWeather, root, { width: 600, height: 280 })
        verify(hero)
        const number = findChild(hero, "weatherTemperature")
        const unit = findChild(hero, "weatherTemperatureUnit")
        verify(number && unit)
        waitForRendering(hero)
        compare(number.text, data.hasData ? String(data.temperature) : "")
        compare(unit.text, data.hasData ? "°C" : "")
        fuzzyCompare(number.width, number.implicitWidth, 1)
        if (data.hasData) {
            fuzzyCompare(unit.x, number.x + number.width + 6, 1)
            fuzzyCompare(unit.y, number.y + 8, 1)
        }
        hero.width = 240
        waitForRendering(hero)
        verify(number.width <= number.parent.width)
        verify(unit.x + unit.width <= unit.parent.width + 1)
    }

    function test_weather_keeps_both_sun_events_inside_narrow_details() {
        const popup = createTemporaryObject(weather, root, { width: 240, height: 1000 })
        verify(popup)
        const sunrise = findChild(popup, "weatherSunrise")
        const sunset = findChild(popup, "weatherSunset")
        verify(sunrise && sunset)
        waitForRendering(popup)
        verify(sunrise.width > 0 && sunset.width > 0)
        verify(sunrise.x + sunrise.width <= sunrise.parent.width + 1)
        verify(sunset.x + sunset.width <= sunset.parent.width + 1)
        verify(sunset.y >= sunrise.y + sunrise.height)
    }

    function cleanup() {
        TopbarTestSeed.setWeatherHasData(true)
        TopbarTestSeed.setWeatherTemperature(20)
        PopupTestSeed.setStorageVolumeCount(0)
        PopupTestSeed.setAudioDeviceCount(0)
        PopupTestSeed.setAudioDeviceCount(0, true)
        controlsEvidence.endPopupFrames()
        PopupTestSeed.setBatteryMetrics(false)
        PowerProfilesService.available = false
        NetworkService.setNetworkCount(1)
    }

    function test_network_list_tracks_actual_count() {
        const popup = createTemporaryObject(network, root, { width: 800, height: 700 })
        verify(popup)
        waitForRendering(popup)
        const single = popup.implicitHeight
        NetworkService.setNetworkCount(8)
        tryVerify(() => popup.implicitHeight > single + 300)
        verify(popup.viewportItem.interactive)
        NetworkService.setNetworkCount(1)
        tryVerify(() => Math.abs(popup.implicitHeight - single) < 1)
        NetworkService.setNetworkCount(0)
        tryVerify(() => popup.implicitHeight < single)
    }

    function test_storage_mounted_capacity() {
        const volume = {
            driveId: "jetflash", targetId: "esd-usb", mounted: true, mountPath: "/run/media/ESD-USB",
            supportsRemoval: true, totalBytes: 34000000000, usedBytes: 7000000000, freeBytes: 27000000000
        }
        const row = createTemporaryObject(storageRow, root, {
            width: 480, device: true, title: "JetFlash Transcend 64GB", subtitle: "ESD-USB · USB · Flash drive",
            volume: volume
        })
        waitForRendering(row)
        const bar = findChild(row, "storageCapacity-jetflash")
        verify(bar.visible)
        compare(bar.children[1].rawText, "7 GB used of 34 GB")
        compare(bar.fillColor, HoloniightPalette.primary)
        row.volume = Object.assign({}, volume, { freeBytes: 2000000000, usedBytes: 32000000000 })
        compare(bar.fillColor, HoloniightPalette.warning)
        row.volume = Object.assign({}, volume, { freeBytes: 1000000000, usedBytes: 33000000000 })
        compare(bar.fillColor, HoloniightPalette.error)
        row.volume = Object.assign({}, volume, { totalBytes: -1, freeBytes: -1 })
        verify(!bar.visible)
        verify(row.caption.includes("Mounted"))
        verify(!row.caption.includes(volume.mountPath))
        const body = findChild(row, "storageBody-jetflash")
        verify(body.enabled)
        compare(body.parent.Controls.ToolTip.text, volume.mountPath)
    }

    function test_storage_combined_volume_and_hotplug() {
        PopupTestSeed.setStorageVolumeCount(1)
        const popup = createTemporaryObject(storage, root, { width: 480, height: 300 })
        waitForRendering(popup)
        compare(popup.implicitWidth, 480)
        compare(popup.footerItem, null)
        compare(Array.from(findChild(popup, "storageHeader").iconCandidates), Array.from(StorageService.statusIconCandidates()))
        const body = findChild(popup, "storageBody-popup-drive")
        verify(body.enabled)
        verify(body.height >= 64)
        verify(body.Accessible.name.includes("Volume 0"))
        verify(!findChild(popup, "storageChevron-popup-drive").visible)
        verify(!findChild(popup, "storageBody-popup-volume-0"))
        const icon = findChild(popup, "storageDriveIcon")
        compare(icon.size, 32)
        compare(icon.parent.width, 36)
        const remove = findChild(popup, "storageRemove-popup-drive")
        verify(remove.visible && remove.enabled)
        body.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Tab)
        tryVerify(() => remove.visualFocus)
        mouseClick(body)
        tryVerify(() => !body.enabled && !remove.enabled)
        compare(StorageService.driveVolumes("popup-drive")[0].operationText, "Mounting…")
        PopupTestSeed.failStorage()
        tryVerify(() => body.enabled && remove.enabled)
        const retry = findChild(popup, "storageRetry-popup-drive")
        tryVerify(() => retry.visible && retry.width > 0)
        waitForRendering(popup)
        mouseClick(retry)
        tryVerify(() => !body.enabled && !remove.enabled)
        PopupTestSeed.failStorage()
        tryVerify(() => body.enabled)
        PopupTestSeed.setStorageVolumeCount(1, false, false, 1, "Long name ".repeat(25), true)
        tryVerify(() => findChild(popup, "storageTitle-popup-drive").truncated)
        verify(!body.enabled)
        verify(body.Accessible.name.includes("Locked"))
        verify(remove.enabled)
        PopupTestSeed.setStorageVolumeCount(0)
        tryVerify(() => findChild(popup, "storageEmptyState").visible)
        const empty = findChild(popup, "storageEmptyIcon")
        tryCompare(empty, "resolvedName", StorageService.statusIconName())
        compare(empty.size, 48)
        compare(empty.resolvedColor, HoloniightPalette.textMuted)
    }

    function test_storage_mount_updates_open_group() {
        PopupTestSeed.setStorageVolumeCount(3)
        const popup = createTemporaryObject(storage, root, { width: 480, height: 480 })
        waitForRendering(popup)
        const drive = findChild(popup, "storageBody-popup-drive")
        const icon = findChild(drive, "storageDriveIcon")
        compare(icon.resolvedColor, HoloniightPalette.textSecondary)
        mouseClick(drive)
        waitForRendering(popup)

        const row = findChild(popup, "storageBody-popup-volume-1")
        const unmount = findChild(popup, "storageRemove-popup-volume-1")
        verify(!unmount.visible)
        mouseClick(row)
        tryVerify(() => !row.enabled)
        waitForRendering(popup)
        PopupTestSeed.finishStorageMount()
        PopupTestSeed.setStorageVolumeCount(3, false, false, 1, "USB SSD", false, 1)
        tryVerify(() => row.enabled && unmount.visible && unmount.enabled)
        compare(row.parent.Controls.ToolTip.text, "/run/media/volume")
        verify(!findChild(popup, "storageRemove-popup-volume-0").visible)
        compare(icon.resolvedColor, HoloniightPalette.primary)

        mouseClick(drive)
        tryVerify(() => !findChild(popup, "storageBody-popup-volume-1"))
        compare(icon.resolvedColor, HoloniightPalette.primary)
        PopupTestSeed.setStorageVolumeCount(3)
        tryCompare(icon, "resolvedColor", HoloniightPalette.textSecondary)
        PopupTestSeed.setStorageVolumeCount(1, true)
        tryCompare(icon, "resolvedColor", HoloniightPalette.primary)
        PopupTestSeed.setStorageVolumeCount(1)
        tryCompare(icon, "resolvedColor", HoloniightPalette.textSecondary)
    }

    function test_storage_keyboard_reveal() {
        PopupTestSeed.setStorageVolumeCount(8, true, true, 2)
        const popup = createTemporaryObject(storage, root, {y: 31, width: 480, height: 220})
        const view = popup.viewportItem
        function checkFocus(name) {
            tryVerify(() => {
                const item = findChild(popup, name)
                if (!item || !item.activeFocus) return false
                const top = item.mapToItem(view, 0, 0).y
                return top >= -0.001 && top + item.height <= view.height + 0.001
            }, 1000, name)
            tryVerify(() => Math.abs(view.contentY * popup.dpr - Math.round(view.contentY * popup.dpr)) < 0.001)
            verify(view.contentY >= 0 && view.contentY <= view.contentHeight - view.height + 0.001)
        }
        waitForRendering(popup)
        const drive = "storageBody-popup-drive-3"
        findChild(popup, drive).forceActiveFocus(Qt.TabFocusReason)
        checkFocus(drive)
        popup.toggleDrive("popup-drive-0")
        waitForRendering(popup)
        checkFocus(drive)
        popup.toggleDrive("popup-drive-0")
        waitForRendering(popup)
        checkFocus(drive)
        PopupTestSeed.setStorageVolumeCount(10, true, true, 2)
        waitForRendering(popup)
        checkFocus(drive)
        keyClick(Qt.Key_Return)
        waitForRendering(popup)
        const partition = "storageBody-popup-volume-7"
        findChild(popup, partition).forceActiveFocus(Qt.TabFocusReason)
        checkFocus(partition)
        const remove = "storageRemove-popup-volume-7"
        findChild(popup, remove).forceActiveFocus(Qt.TabFocusReason)
        checkFocus(remove)
        keyClick(Qt.Key_Space)
        PopupTestSeed.failStorage()
        const retry = "storageRetry-popup-volume-7"
        tryVerify(() => findChild(popup, retry).visible)
        findChild(popup, retry).forceActiveFocus(Qt.TabFocusReason)
        checkFocus(retry)
    }

    function test_storage_groups_scroll_and_isolate_actions() {
        PopupTestSeed.setStorageVolumeCount(12, false, true, 6)
        const popup = createTemporaryObject(storage, root, { width: 480, height: 260 })
        waitForRendering(popup)
        const collapsed = popup.implicitHeight
        PopupTestSeed.setStorageVolumeCount(24, false, true, 12)
        waitForRendering(popup)
        fuzzyCompare(popup.implicitHeight, collapsed, 1)
        PopupTestSeed.setStorageVolumeCount(12, false, true, 6)
        waitForRendering(popup)
        const first = findChild(popup, "storageBody-popup-drive-0")
        const second = findChild(popup, "storageBody-popup-drive-1")
        const arrow = findChild(popup, "storageChevron-popup-drive-0")
        compare(arrow.name, "chevron-right")
        verify(!findChild(popup, "storageBody-popup-volume-0"))
        mouseClick(findChild(popup, "storageRemove-popup-drive-0"))
        tryCompare(arrow, "name", "chevron-right")
        compare(StorageService.driveOperationText("popup-drive-0"), "Powering off…")
        PopupTestSeed.failStorage()
        tryVerify(() => !StorageService.driveOperationText("popup-drive-0"))
        mouseClick(arrow)
        tryCompare(arrow, "name", "chevron-down")
        tryVerify(() => popup.implicitHeight > collapsed + 200 && popup.viewportItem.interactive)
        verify(!findChild(popup, "storageRemove-popup-volume-0").visible)
        second.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Return)
        tryVerify(() => popup.viewportItem.contentY > 0)
        verify(findChild(popup, "storageBody-popup-volume-6"))
        PopupTestSeed.setStorageVolumeCount(12, true, true, 6)
        tryVerify(() => findChild(popup, "storageRemove-popup-volume-6").visible)
        compare(arrow.name, "chevron-down")
        const partition = findChild(popup, "storageBody-popup-volume-0")
        partition.forceActiveFocus(Qt.TabFocusReason)
        waitForRendering(popup)
        const unmount = findChild(popup, "storageRemove-popup-volume-0")
        compare(unmount.Accessible.name, "Unmount Volume 0")
        mouseClick(unmount)
        tryCompare(unmount, "enabled", false)
        compare(StorageService.driveVolumes("popup-drive-0")[0].operationText, "Unmounting…")
        PopupTestSeed.failStorage()
        tryVerify(() => unmount.enabled)
        first.forceActiveFocus(Qt.TabFocusReason)
        keyClick(Qt.Key_Space)
        tryCompare(arrow, "name", "chevron-right")
        verify(findChild(popup, "storageBody-popup-volume-6"))
        popup.visible = false
        popup.visible = true
        tryVerify(() => !findChild(popup, "storageBody-popup-volume-6"))
    }

    function test_audio_device_insertion_resizes_without_resetting_expansion() {
        const popup = createTemporaryObject(audio, root, { width: 800, height: 800 })
        verify(popup)
        waitForRendering(popup)
        const empty = popup.implicitHeight
        PopupTestSeed.setAudioDeviceCount(6)
        tryVerify(() => popup.implicitHeight > empty + 200)
        verify(popup.outputExpanded)
        verify(!popup.inputExpanded)
        PopupTestSeed.setAudioDeviceCount(0)
        tryVerify(() => Math.abs(popup.implicitHeight - empty) < 1)
    }

    function test_battery_sizes_to_available_metrics() {
        const popup = createTemporaryObject(battery, root, { width: 320, height: 800 })
        verify(popup)
        waitForRendering(popup)
        const empty = popup.implicitHeight
        const divider = findChild(popup, "batteryMetricsDivider")
        verify(!divider.visible)
        PowerProfilesService.available = true
        popup.Window.window.update()
        waitForRendering(popup)
        verify(!findChild(popup, "balancedProfileButton"))
        fuzzyCompare(popup.implicitHeight, empty, 1)
        PopupTestSeed.setBatteryMetrics(true)
        tryVerify(() => popup.implicitHeight > empty)
        verify(divider.visible)
        PopupTestSeed.setBatteryMetrics(false)
        tryVerify(() => Math.abs(popup.implicitHeight - empty) < 1)
        verify(!divider.visible)
    }

    Component {
        id: synthetic
        PopupContentLayout {
            id: syntheticPopup
            property int footerHeight: 40
            property int rows: 1
            width: 300
            height: Math.min(implicitHeight, 250)
            header: Component { PopupHeader { title: "Test" } }
            footer: Component { Item { implicitHeight: syntheticPopup.footerHeight } }
            Repeater {
                model: rows
                Rectangle { Layout.fillWidth: true; implicitHeight: 64 }
            }
        }
    }

    Component {
        id: wrapper
        StatusPopup {
            maximumSurfaceHeight: 1100
            width: 700
            height: 350

        }
    }

    function test_audio_rendered_frames_data() {
        const cases = []
        for (const wrapped of [false, true])
            for (const input of [false, true])
                for (const delay of [0, 1, 4])
                    cases.push({tag: [wrapped, input, delay].join("-"), wrapped: wrapped, input: input, delay: delay})
        return cases
    }

    function test_audio_rendered_frames(data) {
        PopupTestSeed.setAudioDeviceCount(2)
        PopupTestSeed.setAudioDeviceCount(2, true)
        const frame = createTemporaryObject(data.wrapped ? wrapper : audio, root,
                                            data.wrapped ? {popupId: "audio"} : {width: 600, height: 1000})
        verify(frame)
        if (data.wrapped) tryVerify(() => frame.loadedContent !== null)
        const popup = data.wrapped ? frame.loadedContent : frame
        popup.outputExpanded = false
        popup.inputExpanded = false
        if (data.wrapped) frame.geometryReady = true
        wait(300) // Let the entrance animation finish.
        if (!data.wrapped) frame.height = Math.ceil(frame.implicitHeight)
        waitForRendering(frame)
        const master = findChild(popup, "audioMasterPanel")
        const section = findChild(popup, data.input ? "inputDeviceSection" : "outputDeviceSection")
        const row = findChild(section, "audioCurrentDeviceRow")
        const masterY = master.mapToItem(frame, 0, 0).y
        const rowY = row.mapToItem(frame, 0, 0).y
        const precise = controlsEvidence.beginPopupFrames(frame)
        const masterWidth = master.width
        const popupWidth = frame.width
        frame.Window.window.update()
        waitForRendering(frame)
        for (const expanded of [true, false, true, false]) {
            if (data.input) popup.inputExpanded = expanded
            else popup.outputExpanded = expanded
            for (let index = 0; index < data.delay; ++index) {
                frame.Window.window.update()
                waitForRendering(frame)
            }
            if (!data.wrapped) frame.height = Math.ceil(frame.implicitHeight)
            for (let index = 0; index < 4; ++index) {
                frame.Window.window.update()
                waitForRendering(frame)
            }
        }
        // Rapid toggles within a single event turn must not disturb the final state.
        popup.inputExpanded = true
        popup.inputExpanded = false
        popup.outputExpanded = true
        popup.outputExpanded = false
        waitForRendering(frame)
        fuzzyCompare(master.mapToItem(frame, 0, 0).y, masterY, 1)
        fuzzyCompare(row.mapToItem(frame, 0, 0).y, rowY, 1)
        const frames = controlsEvidence.endPopupFrames()
        if (!precise) return // Normal-loop recording still exercises every toggle.
        verify(frames.length >= 4)
        const rowKey = "audioCurrentDeviceRow" + section.objectName
        let previousExpanded = false
        let previousFooterY = frames[0].popupTraceFooter.y
        const sectionKey = data.input ? "inputDeviceSection" : "outputDeviceSection"
        const collapsedSectionHeight = frames[0][sectionKey].height
        for (let index = 0; index < frames.length; ++index) {
            fuzzyCompare(frames[index].audioMasterPanel.y, masterY, 1, "master frame " + index)
            fuzzyCompare(frames[index].audioMasterPanel.width, masterWidth, 1, "master width frame " + index)
            compare(frames[index].allocation.width, popupWidth)
            for (const role of ["audioPopupPinnedHeader", "masterVolumeBadge", "masterVolumeSlider", "masterVolumePercentageText"]) {
                for (const dimension of ["x", "y", "width", "height"])
                    fuzzyCompare(frames[index][role][dimension], frames[0][role][dimension], 1,
                                 role + " " + dimension + " frame " + index)
            }
            compare(frames[index].audioMasterPanel.instance, frames[0].audioMasterPanel.instance)
            compare(frames[index].audioMasterPanel.parent, frames[0].audioMasterPanel.parent)
            fuzzyCompare(frames[index][rowKey].y, rowY, 1, "toggle row frame " + index)
            const sample = frames[index]
            const delta = sample[sectionKey].height - collapsedSectionHeight
            const footerY = sample.popupTraceFooter.y
            verify(footerY >= frames[0].popupTraceFooter.y - 1, "footer undershoot frame " + index)
            if (data.wrapped) {
                // Panel and content must land in one frame; the surface itself never changes.
                compare(sample.allocation.height, frames[0].allocation.height, "surface height frame " + index)
                compare(sample.statusPopupFrame.height, Math.ceil(sample.allocation.requestedHeight),
                        "panel height frame " + index)
            }
            const maximumFooterY = frames[0].popupTraceFooter.y + Math.max(...frames.map(frame => frame[sectionKey].height)) - collapsedSectionHeight
            verify(footerY <= maximumFooterY + 1)
            const expanded = sample[sectionKey].expanded
            if (expanded === previousExpanded)
                verify(expanded ? footerY >= previousFooterY - 1 : footerY <= previousFooterY + 1,
                       "footer reversal frame " + index)
            if (!data.input)
                fuzzyCompare(sample.inputDeviceSection.y, frames[0].inputDeviceSection.y + delta, 1,
                             "content below output frame " + index)
            previousExpanded = expanded
            previousFooterY = footerY
        }
    }

    function test_audio_constrained_scroll_correction() {
        PopupTestSeed.setAudioDeviceCount(2)
        PopupTestSeed.setAudioDeviceCount(2, true)
        const popup = createTemporaryObject(audio, root, {width: 600, height: 400,
                                                        outputExpanded: true, inputExpanded: true})
        verify(popup)
        waitForRendering(popup)
        const viewport = popup.viewportItem
        verify(viewport.interactive)
        const headerY = popup.headerItem.mapToItem(popup, 0, 0).y
        for (const input of [false, true]) {
            viewport.contentY = Math.max(0, viewport.contentHeight - viewport.height)
            const oldContentY = viewport.contentY
            const precise = controlsEvidence.beginPopupFrames(popup)
            if (input) popup.inputExpanded = false
            else popup.outputExpanded = false
            for (let index = 0; index < 24; ++index) {
                popup.Window.window.update()
                waitForRendering(popup)
                fuzzyCompare(popup.headerItem.mapToItem(popup, 0, 0).y, headerY, 1)
            }
            const frames = controlsEvidence.endPopupFrames()
            if (precise) {
                verify(frames.length > 0)
                for (let index = 0; index < frames.length; ++index) {
                    fuzzyCompare(frames[index].audioPopupPinnedHeader.y, headerY, 1,
                                 "constrained header frame " + index)
                    verify(frames[index].audioPopupViewport.contentY >= -1)
                    verify(frames[index].audioPopupViewport.contentY <= oldContentY + 1)
                }
            }
            verify(viewport.contentY >= -1)
            verify(viewport.contentY <= Math.max(0, viewport.contentHeight - viewport.height) + 1)
        }
    }

    function test_wrapper_delayed_allocation_data() {
        return [{tag: "network", id: "network"}, {tag: "audio", id: "audio"}]
    }

    function test_wrapper_delayed_allocation(data) {
        failOnWarning(/.*Binding loop detected.*/)
        const frame = createTemporaryObject(wrapper, root, {popupId: data.id})
        tryVerify(() => frame.loadedContent !== null)
        const popup = frame.loadedContent
        waitForRendering(frame)
        frame.height = Math.ceil(frame.implicitHeight)
        waitForRendering(frame)
        const actual = frame.height
        const header = popup.headerItem
        const headerY = header.mapToItem(frame, 0, 0).y
        const hero = findChild(popup, data.id === "audio" ? "audioMasterPanel" : "popupTraceHero")
        const heroY = hero ? hero.mapToItem(frame, 0, 0).y : 0
        for (let pass = 0; pass < 4; ++pass) {
            if (data.id === "network") popup.infoOpen = pass % 2 === 0
            else {
                popup.outputExpanded = pass % 2 === 0
                popup.inputExpanded = pass % 2 !== 0
            }
            waitForRendering(frame)
            waitForRendering(frame)
            compare(frame.height, actual)
            fuzzyCompare(header.mapToItem(frame, 0, 0).y, headerY, 1)
            if (hero) fuzzyCompare(hero.mapToItem(frame, 0, 0).y, heroY, 1)
            compare(frame.panelBounds.height, Math.ceil(frame.implicitHeight))
        }
        const natural = Math.ceil(frame.implicitHeight)
        for (const budget of [natural + 100, natural, natural - 100, 150, 1100]) {
            frame.maximumSurfaceHeight = budget
            waitForRendering(frame)
            fuzzyCompare(popup.height + frame.panelTop + frame.glowPadding + 2 * frame.contentPadding,
                         Math.min(natural, budget), 1)
            compare(frame.height, actual)
        }
        frame.maximumSurfaceHeight = 0
        waitForRendering(frame)
        fuzzyCompare(popup.height + frame.panelTop + frame.glowPadding + 2 * frame.contentPadding,
                     actual, 1)
    }

    function test_panel_stays_inside_surface_and_points_at_anchor_data() {
        return [{tag: "left-edge", anchor: 0}, {tag: "center", anchor: 350}, {tag: "right-edge", anchor: 700}]
    }

    function test_panel_stays_inside_surface_and_points_at_anchor(data) {
        const frame = createTemporaryObject(wrapper, root, {popupId: "audio", anchorCenter: data.anchor})
        tryVerify(() => frame.loadedContent !== null)
        waitForRendering(frame)
        verify(frame.frameX >= 0)
        verify(frame.frameX + frame.frameWidth <= frame.width)
        verify(frame.pointerX >= frame.pointerInset)
        verify(frame.pointerX <= frame.frameWidth - frame.pointerInset)
        if (data.anchor === 350) compare(frame.frameX + frame.pointerX, data.anchor)
        const bounds = frame.panelBounds
        compare([bounds.x, bounds.y, bounds.width, bounds.height],
                [frame.frameX, 0, frame.frameWidth, frame.frameHeight])
    }

    function test_oversized_content_clamps_to_surface() {
        const frame = createTemporaryObject(wrapper, root, {popupId: "audio", width: 200, anchorCenter: 100})
        tryVerify(() => frame.loadedContent !== null)
        waitForRendering(frame)
        compare(frame.frameWidth, 200)
        compare(frame.frameX, 0)
    }

    function test_password_dim_is_limited_to_the_panel() {
        const frame = createTemporaryObject(wrapper, root, {popupId: "network"})
        tryVerify(() => frame.loadedContent !== null)
        waitForRendering(frame)
        const prompt = frame.loadedContent.passwordPrompt
        const panel = findChild(frame, "statusPopupFrame")
        compare(prompt.dimTarget, panel)
        prompt.open()
        tryVerify(() => prompt.opened)
        const dim = findChild(prompt.Controls.Overlay.overlay, "wifiPasswordDim")
        verify(dim)
        compare(dim.width, panel.width)
        compare(dim.height, panel.height)
        prompt.close()
    }

    function test_delayed_allocation_keeps_header_and_scroll_state_observable() {
        const popup = createTemporaryObject(synthetic, root, { height: 250, rows: 8 })
        verify(popup)
        waitForRendering(popup)
        const header = popup.headerItem
        const footer = popup.footerItem
        const headerY = header.mapToItem(popup, 0, 0).y
        popup.viewportItem.contentY = popup.viewportItem.contentHeight - popup.viewportItem.height
        for (let pass = 0; pass < 3; ++pass) {
            popup.rows = 1
            waitForRendering(popup)
            waitForRendering(popup)
            compare(popup.height, 250)
            compare(popup.headerItem, header)
            compare(popup.footerItem, footer)
            fuzzyCompare(header.mapToItem(popup, 0, 0).y, headerY, 1)
            tryVerify(() => Math.abs(popup.viewportItem.contentY) < 1)
            popup.height = Math.ceil(popup.implicitHeight)
            waitForRendering(popup)
            popup.rows = 8
            waitForRendering(popup)
            popup.height = 250
            waitForRendering(popup)
        }
    }

    function test_rows_grow_then_scroll_and_shrink_without_blank_space() {
        const popup = createTemporaryObject(synthetic, root)
        verify(popup)
        waitForRendering(popup)
        const single = popup.height
        popup.rows = 8
        tryVerify(() => popup.viewportItem.interactive)
        compare(popup.height, 250)
        popup.viewportItem.contentY = popup.viewportItem.contentHeight - popup.viewportItem.height
        popup.rows = 1
        tryVerify(() => Math.abs(popup.height - single) < 1)
        tryVerify(() => Math.abs(popup.viewportItem.contentY) < 1)
        verify(!popup.viewportItem.interactive)
    }
}

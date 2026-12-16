pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as Controls
import HolonightShell
import Holonight.Core
import Holonight.Controls
import "../Status/PopupMetrics.js" as PopupMetrics

PopupContentLayout {
    id: root

    readonly property var device: HeadsetService.selected
    readonly property string deviceId: device.id ?? ""
    readonly property var eq: device.eq ?? ({})
    property var presets: []
    property var choices: []
    property Selector openSelector: null
    readonly property rect dropdownBounds: {
        const menu = openSelector?.popup;
        if (!menu || !menu.visible || !menu.parent)
            return Qt.rect(0, 0, 0, 0);
        return menu.parent.mapToItem(null, Qt.rect(menu.x, menu.y, menu.width, menu.height));
    }
    readonly property int micLevel: setting("CAP_SIDETONE") ?? -1
    readonly property int minutes: setting("CAP_INACTIVE_TIME") ?? -1
    readonly property int preset: setting("CAP_EQUALIZER_PRESET") ?? -1
    property var draft: []
    naturalWidth: 340

    function setting(key) {
        return device.reported?.[key] ?? device.sent?.[key];
    }
    function describe(key, text) {
        if (device.reported?.[key] != null)
            return text;
        return device.sent?.[key] != null ? qsTr("Last sent · %1").arg(text) : qsTr("Unknown");
    }
    function resetDraft() {
        const values = setting("CAP_EQUALIZER");
        draft = values ? Array.from(values) : Array(eq.bands ?? 0).fill(eq.baseline ?? 0);
    }

    // Replacing a ComboBox model resets the highlighted delegate, even for equal lists.
    function syncSelectors() {
        const names = device.presets ?? [];
        if (names.length !== presets.length || names.some((name, i) => name !== presets[i]))
            presets = names;
        const devices = HeadsetService.devices;
        if (devices.length !== choices.length || devices.some((d, i) => d.id !== choices[i].id || d.name !== choices[i].name))
            choices = devices.map(d => ({id: d.id, name: d.name}));
    }

    onDeviceChanged: syncSelectors()
    Component.onCompleted: {
        syncSelectors();
        HeadsetService.refresh();
    }
    onDeviceIdChanged: {
        if (expand)
            expand.checked = false;
        if (!deviceId && StatusPopupSurface.activePopupId === "headset")
            StatusPopupSurface.hide();
    }

    header: ColumnLayout {
        spacing: PopupMetrics.rowGap
        PopupHeader {
            Layout.fillWidth: true
            title: root.device.name ?? ""
            subtitle: root.device.charging ? qsTr("Charging") : qsTr("Connected")
            iconSource: "audio-headset-symbolic"
        }
        Selector {
            Layout.fillWidth: true
            visible: root.choices.length > 1
            model: root.choices
            textRole: "name"
            valueRole: "id"
            currentIndex: indexOfValue(root.deviceId)
            onActivated: HeadsetService.selectDevice(currentValue)
        }
    }

    component Selector: Controls.ComboBox {
        id: selector
        enabled: !HeadsetService.writing
        popup.onVisibleChanged: {
            if (selector.popup.visible)
                root.openSelector = selector;
            else if (root.openSelector === selector)
                root.openSelector = null;
        }
    }

    component Caption: HnLabel {
        Layout.fillWidth: true
        role: HnTypographyRole.Caption
        color: HoloniightPalette.textMuted
        wrapMode: Text.WordWrap
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: PopupMetrics.textGap
        Caption {
            rawText: root.device.level >= 0 ? qsTr("Battery · %1%").arg(root.device.level) : qsTr("Battery level unknown")
        }
        Controls.ProgressBar {
            Layout.fillWidth: true
            visible: root.device.level >= 0
            to: 100
            value: root.device.level ?? 0
        }
        Caption {
            visible: !!root.device.time
            rawText: (root.device.charging ? qsTr("%1 to full") : qsTr("%1 remaining")).arg(root.device.time ?? "")
        }
    }
    Caption {
        visible: HeadsetService.error.length > 0
        color: HoloniightPalette.warning
        rawText: HeadsetService.error
    }
    ColumnLayout {
        Layout.fillWidth: true
        visible: !!root.device.sidetone
        enabled: !HeadsetService.writing
        spacing: PopupMetrics.rowGap
        Caption {
            rawText: qsTr("Sidetone · %1").arg(mic.pressed ? String(Math.round(mic.value)) : root.describe("CAP_SIDETONE", String(root.micLevel)))
        }
        RowLayout {
            Controls.Slider {
                id: mic
                objectName: "headsetSidetone"
                Layout.fillWidth: true
                to: 128
                stepSize: 1
                snapMode: Controls.Slider.SnapAlways
                value: Math.max(0, root.micLevel)
                property bool edited: false
                onMoved: {
                    edited = true;
                    if (!pressed)
                        commit();
                }
                onPressedChanged: if (!pressed && edited) commit()
                function commit() {
                    edited = false;
                    HeadsetService.setSidetone(Math.round(value));
                }
                Connections {
                    target: HeadsetService
                    function onWritingChanged() {
                        if (!HeadsetService.writing && !mic.pressed)
                            mic.value = Qt.binding(() => Math.max(0, root.micLevel));
                    }
                }
            }
            Controls.Button {
                objectName: "headsetOff"
                text: qsTr("Off")
                onClicked: HeadsetService.setSidetone(0)
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: !!root.device.autoOff
        Caption { rawText: qsTr("Auto-off") }
        Selector {
            objectName: "headsetAutoOff"
            model: Array.from({length: 91}, (_, i) => i === 0 ? qsTr("Never") : qsTr("%1 min").arg(i))
            currentIndex: HeadsetService.writing ? -1 : root.minutes
            displayText: root.describe("CAP_INACTIVE_TIME", root.minutes === 0 ? qsTr("Never") : qsTr("%1 min").arg(root.minutes))
            onActivated: index => HeadsetService.setAutoOff(index)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: root.presets.length > 0
        Caption { rawText: qsTr("Preset") }
        Selector {
            objectName: "headsetPreset"
            model: root.presets
            currentIndex: HeadsetService.writing ? -1 : root.preset
            displayText: root.describe("CAP_EQUALIZER_PRESET", root.presets[root.preset] ?? "")
            onActivated: index => HeadsetService.setPreset(index)
        }
    }
    Controls.Button {
        id: expand
        objectName: "headsetExpand"
        Layout.fillWidth: true
        visible: !!root.eq.bands
        checkable: true
        text: qsTr("Custom equalizer · %1").arg(root.describe("CAP_EQUALIZER", qsTr("Custom")))
        onCheckedChanged: if (checked) root.resetDraft()
    }
    ColumnLayout {
        Layout.fillWidth: true
        visible: expand.checked && expand.visible
        enabled: !HeadsetService.writing
        spacing: PopupMetrics.rowGap
        Repeater {
            model: expand.checked ? root.eq.bands ?? 0 : 0
            RowLayout {
                id: row
                required property int index
                Layout.fillWidth: true
                Caption {
                    Layout.preferredWidth: 80
                    rawText: qsTr("Band %1").arg(row.index + 1)
                }
                Controls.Slider {
                    objectName: "headsetBand" + row.index
                    Layout.fillWidth: true
                    from: root.eq.min ?? 0
                    to: root.eq.max ?? 0
                    stepSize: root.eq.step ?? 1
                    snapMode: Controls.Slider.SnapAlways
                    value: root.draft[row.index] ?? 0
                    onMoved: {
                        const values = root.draft.slice();
                        values[row.index] = value;
                        root.draft = values;
                    }
                }
                Caption {
                    Layout.preferredWidth: 65
                    horizontalAlignment: Text.AlignRight
                    rawText: qsTr("%1 dB").arg(root.draft[row.index] ?? 0)
                }
            }
        }
        RowLayout {
            Controls.Button {
                objectName: "headsetReset"
                text: qsTr("Reset draft")
                onClicked: root.resetDraft()
            }
            Controls.Button {
                objectName: "headsetApply"
                text: qsTr("Apply")
                onClicked: HeadsetService.setEqualizer(root.draft)
            }
        }
    }
}

pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import Holonight.Core
import HolonightShell

ColumnLayout {
    id: root
    objectName: "sidebarResources"
    spacing: 10

    property bool coresExpanded: false
    readonly property var metrics: ResourceMonitorService.current
    readonly property string unavailable: qsTr("Unavailable")

    function percentage(value: real): string {
        return value >= 0 ? qsTr("%1%").arg(Math.round(value)) : unavailable
    }

    readonly property list<string> units: ["B", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB"]

    function byteUnit(value: real): int {
        let unit = 0
        while (value >= 1024 && unit < units.length - 1) {
            value /= 1024
            ++unit
        }
        return unit
    }

    function scaledBytes(value: real, unit: int): real {
        return Number((value / Math.pow(1024, unit)).toFixed(unit === 0 ? 0 : 1))
    }

    function bytes(value: real): string {
        const unit = byteUnit(value)
        return qsTr("%1 %2").arg(scaledBytes(value, unit)).arg(units[unit])
    }

    function usage(used: real, total: real): string {
        if (used < 0)
            return unavailable
        const unit = byteUnit(total)
        if (used === 0 || byteUnit(used) === unit)
            return qsTr("%1 / %2").arg(scaledBytes(used, unit)).arg(bytes(total))
        return qsTr("%1 / %2").arg(bytes(used)).arg(bytes(total))
    }

    component MetricCard: Controls.Pane {
        id: card
        required property string metric
        required property string title
        required property string reading
        required property color accent
        readonly property var samples: ResourceMonitorService.history
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.fillHeight: true
        padding: 10

        contentItem: ColumnLayout {
            HnLabel {
                rawText: card.title
                Layout.fillWidth: true
            }
            HnLabel {
                rawText: card.reading
                role: HnTypographyRole.Subheading
                color: card.accent
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
            Canvas {
                id: chart
                Layout.fillWidth: true
                Layout.preferredHeight: 64
                Layout.fillHeight: true
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const samples = card.samples
                    if (!samples.length)
                        return
                    const now = samples[samples.length - 1].time
                    ctx.strokeStyle = card.accent
                    ctx.fillStyle = card.accent
                    ctx.lineWidth = 1.5
                    ctx.beginPath()
                    let connected = false
                    for (const sample of samples) {
                        const value = sample[card.metric]
                        if (value < 0) {
                            connected = false
                            continue
                        }
                        const x = width * (1 - (now - sample.time) / 120000)
                        const y = 1 + (height - 2) * (1 - value / 100)
                        if (!connected || sample.gap) {
                            ctx.moveTo(x, y)
                            ctx.fillRect(x - 1, y - 1, 2, 2)
                        } else {
                            ctx.lineTo(x, y)
                        }
                        connected = true
                    }
                    ctx.stroke()
                }

                Connections {
                    target: card
                    function onSamplesChanged() { chart.requestPaint() }
                    function onAccentChanged() { chart.requestPaint() }
                }
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: HoloniightPalette.borderPassive
            }
            RowLayout {
                HnLabel {
                    rawText: qsTr("−2 min")
                    Layout.fillWidth: true
                }
                HnLabel { rawText: qsTr("now") }
            }
        }
    }

    GridLayout {
        objectName: "resourceCharts"
        Layout.fillWidth: true
        uniformCellWidths: true
        columns: root.width < 320 ? 1 : 2
        MetricCard {
            metric: "cpu"
            title: qsTr("CPU")
            reading: root.percentage(root.metrics.cpu ?? -1)
            accent: HoloniightPalette.accentCyan
        }
        MetricCard {
            metric: "memory"
            title: qsTr("Memory")
            reading: root.usage(root.metrics.memoryUsed ?? -1, root.metrics.memoryTotal ?? -1)
            accent: HoloniightPalette.accentViolet
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Controls.Button {
            objectName: "resourceCoreDisclosure"
            text: root.coresExpanded ? qsTr("Per-core usage ▴") : qsTr("Per-core usage ▾")
            Accessible.name: qsTr("Per-core usage")
            checkable: true
            checked: root.coresExpanded
            onClicked: root.coresExpanded = checked
        }
        HnLabel {
            visible: root.metrics.swapTotal !== 0
            rawText: qsTr("Swap %1").arg(root.usage(root.metrics.swapUsed ?? -1, root.metrics.swapTotal ?? -1))
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
            wrapMode: Text.Wrap
        }
    }

    ColumnLayout {
        visible: root.coresExpanded
        Layout.fillWidth: true
        HnLabel {
            visible: !(root.metrics.cores?.length)
            rawText: root.unavailable
        }
        Repeater {
            model: root.metrics.cores ?? []
            RowLayout {
                id: core
                required property var modelData
                Layout.fillWidth: true
                HnLabel { rawText: qsTr("CPU %1").arg(core.modelData.id) }
                Controls.ProgressBar {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    visible: core.modelData.usage >= 0
                    value: Math.max(0, core.modelData.usage / 100)
                    Accessible.name: qsTr("CPU %1 usage").arg(core.modelData.id)
                }
                HnLabel { rawText: root.percentage(core.modelData.usage) }
            }
        }
    }

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: HoloniightPalette.borderPassive
    }
    HnLabel {
        rawText: qsTr("Storage")
        role: HnTypographyRole.Heading
    }
    HnLabel {
        visible: ResourceMonitorService.storage.length === 0
        rawText: qsTr("Reading storage…")
    }
    Repeater {
        model: ResourceMonitorService.storage
        Controls.Pane {
            id: volume
            required property var modelData
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            padding: 10
            contentItem: GridLayout {
                columns: 2
                HnLabel {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    rawText: volume.modelData.label
                }
                HnLabel {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignRight
                    wrapMode: Text.Wrap
                    rawText: volume.modelData.available === undefined
                             ? root.unavailable : qsTr("%1 free").arg(root.bytes(volume.modelData.available))
                }
                HnLabel {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    rawText: volume.modelData.path
                }
                Controls.ProgressBar {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    visible: volume.modelData.usedFraction !== undefined
                    value: volume.modelData.usedFraction ?? 0
                    Accessible.name: qsTr("%1 capacity used").arg(volume.modelData.label)
                }
            }
        }
    }
}

pragma ComponentBehavior: Bound

import QmlTui
import QmlTui.Controls
import QmlTui.Charts

Terminal {
    id: root

    property int activeTab: 0
    property bool halfBlockMode: false
    property bool stackedBars: false
    property int heatmapScaleIndex: 0
    property bool heatmapFullBlock: false
    property bool heatmapShowValues: true
    property bool liveStreaming: false
    property bool inspectEnabled: false
    property int streamTick: 24
    property real cpuLoad: 64.0
    property real coreTemp: 76.5
    property real fanRpm: 2450.0

    readonly property list<string> tabTitles: ["1 Cartesian", "2 Bars & Combo", "3 Heatmap", "4 Gauges"]
    readonly property list<string> scaleNames: ["Viridis", "Plasma", "Inferno", "Thermal", "Monochrome"]

    function seedTelemetry(): void {
        const p95Seed = [22, 25, 29, 27, 34, 41, 38, 46, 54, 48, 39, 36, 44, 52, 61, 57, 45, 38, 33, 36, 42, 49, 44, 37];
        const p50Seed = [11, 13, 14, 12, 16, 19, 17, 21, 25, 22, 18, 16, 20, 24, 28, 26, 21, 18, 15, 16, 19, 22, 20, 17];
        p95Model.replaceValues(p95Seed);
        p50Model.replaceValues(p50Seed);
        root.streamTick = p95Seed.length;
    }

    function pushTelemetrySample(): void {
        const t = root.streamTick++;
        const wave = Math.sin(t * 0.45) * 14.0 + Math.cos(t * 0.21) * 8.0;
        const p95 = Math.max(12.0, Math.min(76.0, 42.0 + wave));
        const p50 = Math.max(6.0, p95 * 0.48);
        p95Model.append(p95);
        p50Model.append(p50);
    }

    function buildHeatmapMatrix(): var {
        const out = [];
        for (let r = 0; r < 8; ++r) {
            const row = [];
            for (let c = 0; c < 12; ++c) {
                const dx = c - 7.5;
                const dy = r - 3.5;
                const hotspot = 75.0 * Math.exp(-(dx * dx + dy * dy) / 14.0);
                const ridge = 20.0 * Math.sin(c * 0.45 + r * 0.35) + 25.0;
                row.push(Math.round(hotspot + ridge));
            }
            out.push(row);
        }
        return out;
    }

    title: "QmlTui.Charts Showcase"

    Component.onCompleted: {
        root.seedTelemetry();
    }

    TimeSeriesModel {
        id: p95Model
        capacity: 64
    }

    TimeSeriesModel {
        id: p50Model
        capacity: 64
    }

    Timer {
        interval: 250
        repeat: true
        running: root.liveStreaming && root.activeTab === 0
        onTriggered: root.pushTelemetrySample()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Header & tabs
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 2
            color: "default"

            Column {
                anchors.fill: parent

                Row {
                    width: parent.width
                    height: 1
                    spacing: 2

                    Text {
                        text: " QmlTui.Charts "
                        bold: true
                        reversed: true
                    }

                    Repeater {
                        model: root.tabTitles
                        delegate: Text {
                            id: tabDelegate
                            required property string modelData
                            required property int index

                            text: " " + tabDelegate.modelData + " "
                            bold: root.activeTab === tabDelegate.index
                            reversed: root.activeTab === tabDelegate.index
                            dim: root.activeTab !== tabDelegate.index

                            MouseArea {
                                anchors.fill: parent
                                onClicked: root.activeTab = tabDelegate.index
                            }
                        }
                    }
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: "transparent"

                    Text {
                        anchors.fill: parent
                        text: "─".repeat(Math.max(1, parent.width))
                        dim: true
                    }
                }
            }
        }

        // Main content area
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Tab 0: Cartesian multi-series + live TimeSeriesModel + Legend
            ColumnLayout {
                anchors.fill: parent
                visible: root.activeTab === 0
                spacing: 0

                Panel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    border {
                        style: Border.Rounded
                        color: "ansi:cyan"
                    }
                    title: Text {
                        text: " API Latency (" + (root.halfBlockMode ? "HalfBlock" : "Braille") + (root.liveStreaming ? " • LIVE" : "") + ") "
                        bold: true
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        ChartView {
                            id: cartesianChart

                            readonly property chartHit hit: (cartesianHover.containsMouse && cartesianChart.plotRevision >= 0) ? cartesianChart.pick(cartesianHover.x + cartesianHover.mouseX, cartesianHover.y + cartesianHover.mouseY) : cartesianChart.pick(-1, -1)

                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            renderMode: root.halfBlockMode ? ChartView.HalfBlock : ChartView.Braille
                            gridStyle: ChartView.Dots

                            axisX: ValueAxis {
                                id: cartesianAxisX
                                windowSpan: 23
                                tickCount: 5
                                title: "Sample Window"
                            }

                            axisY: ValueAxis {
                                id: cartesianAxisY
                                min: 0
                                max: 80
                                tickCount: 5
                                suffix: "ms"
                            }

                            ReferenceLine {
                                value: 50
                                label: "SLA 50ms"
                                color: "ansi:yellow"
                                dashed: true
                            }

                            ReferenceLine {
                                orientation: Qt.Vertical
                                behindData: true
                                visible: cartesianChart.hit.valid
                                value: cartesianChart.hit.x
                                color: "default"
                                dashed: true
                                dim: true
                            }

                            AreaSeries {
                                id: p95Series
                                name: "p95"
                                color: "ansi:cyan"
                                fillStyle: AreaSeries.Dithered
                                model: p95Model
                            }

                            LineSeries {
                                id: p50Series
                                name: "p50"
                                color: "ansi:green"
                                model: p50Model
                            }

                            ScatterSeries {
                                name: "Spikes"
                                color: "ansi:red"
                                markerStyle: ScatterSeries.Glyph
                                markerGlyph: "◆"
                                points: [
                                    {
                                        x: 8,
                                        y: 54
                                    },
                                    {
                                        x: 14,
                                        y: 61
                                    },
                                    {
                                        x: 15,
                                        y: 57
                                    }
                                ]
                            }

                            Text {
                                visible: cartesianChart.hit.valid
                                x: cartesianChart.hit.cellX
                                y: cartesianChart.hit.cellY
                                text: "●"
                                color: cartesianChart.hit.color
                                bold: true
                            }

                            Text {
                                id: cartesianReadout
                                visible: cartesianChart.hit.valid && cartesianChart.plotRect.width >= 14
                                x: cartesianChart.hit.cellX >= cartesianChart.plotRect.x + cartesianChart.plotRect.width / 2 ? cartesianChart.plotRect.x : Math.max(cartesianChart.plotRect.x, cartesianChart.plotRect.x + cartesianChart.plotRect.width - implicitWidth)
                                y: (cartesianChart.hit.cellY <= cartesianChart.plotRect.y + 1 && cartesianChart.plotRect.height >= 3) ? (cartesianChart.plotRect.y + cartesianChart.plotRect.height - 1) : cartesianChart.plotRect.y
                                text: cartesianChart.hit.valid ? ("[x:" + cartesianAxisX.formatValue(cartesianChart.hit.x) + "  p95:" + cartesianAxisY.formatValue(p95Series.nearestPoint(cartesianChart.hit.x).y) + "  p50:" + cartesianAxisY.formatValue(p50Series.nearestPoint(cartesianChart.hit.x).y) + "]") : ""
                                dim: true
                            }

                            MouseArea {
                                id: cartesianHover
                                x: cartesianChart.plotRect.x
                                y: cartesianChart.plotRect.y
                                width: cartesianChart.plotRect.width
                                height: cartesianChart.plotRect.height
                                hoverEnabled: root.inspectEnabled && root.activeTab === 0
                            }
                        }

                        ChartLegend {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            chart: cartesianChart
                            toggleable: true
                        }
                    }
                }
            }

            // Tab 1: Bars & Combo
            RowLayout {
                anchors.fill: parent
                visible: root.activeTab === 1
                spacing: 1

                Panel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    border {
                        style: Border.Rounded
                        color: "ansi:green"
                    }
                    title: Text {
                        text: " Combo Chart (" + (root.stackedBars ? "Stacked" : "Grouped") + ") "
                        bold: true
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        ChartView {
                            id: comboChart

                            readonly property chartHit hit: (comboHover.containsMouse && comboChart.plotRevision >= 0) ? comboChart.pick(comboHover.x + comboHover.mouseX, comboHover.y + comboHover.mouseY) : comboChart.pick(-1, -1)

                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            gridStyle: ChartView.Dots

                            axisX: CategoryAxis {
                                id: comboAxisX
                                categories: ["Mon", "Tue", "Wed", "Thu", "Fri"]
                                showGrid: false
                            }

                            axisY: ValueAxis {
                                id: comboAxisY
                                min: 0
                                max: 100
                                suffix: "k"
                            }

                            ReferenceLine {
                                value: 80
                                label: "Cap"
                                color: "ansi:red"
                            }

                            ReferenceLine {
                                orientation: Qt.Vertical
                                behindData: true
                                visible: comboChart.hit.valid
                                value: comboChart.hit.x
                                color: "default"
                                dashed: true
                                dim: true
                            }

                            BarSeries {
                                mode: root.stackedBars ? BarSeries.Stacked : BarSeries.Grouped

                                BarSet {
                                    label: "API"
                                    color: "ansi:cyan"
                                    values: [32, 48, 41, 56, 44]
                                }

                                BarSet {
                                    label: "Jobs"
                                    color: "ansi:magenta"
                                    values: [18, 26, 22, 31, 25]
                                }
                            }

                            LineSeries {
                                id: targetLineSeries
                                name: "Target"
                                color: "ansi:yellow"
                                values: [42, 64, 58, 74, 62]
                            }

                            Text {
                                visible: comboChart.hit.valid
                                x: comboChart.hit.cellX
                                y: comboChart.hit.cellY
                                text: "●"
                                color: comboChart.hit.color
                                bold: true
                            }

                            Text {
                                visible: comboChart.hit.valid && comboChart.plotRect.width >= 12
                                x: comboChart.hit.cellX >= comboChart.plotRect.x + comboChart.plotRect.width / 2 ? comboChart.plotRect.x : Math.max(comboChart.plotRect.x, comboChart.plotRect.x + comboChart.plotRect.width - implicitWidth)
                                y: comboChart.plotRect.y
                                text: comboChart.hit.valid ? ("[" + comboAxisX.labelAt(comboChart.hit.index) + "  " + comboChart.hit.seriesName + ":" + comboAxisY.formatValue(comboChart.hit.y) + "  Tgt:" + comboAxisY.formatValue(targetLineSeries.nearestPoint(comboChart.hit.index).y) + "]") : ""
                                dim: true
                            }

                            MouseArea {
                                id: comboHover
                                x: comboChart.plotRect.x
                                y: comboChart.plotRect.y
                                width: comboChart.plotRect.width
                                height: comboChart.plotRect.height
                                hoverEnabled: root.inspectEnabled && root.activeTab === 1
                            }
                        }

                        ChartLegend {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            chart: comboChart
                            toggleable: true
                        }
                    }
                }

                Panel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    border {
                        style: Border.Rounded
                        color: "ansi:blue"
                    }
                    title: Text {
                        text: " Host Utilization (BarChart) "
                        bold: true
                    }

                    BarChart {
                        anchors.fill: parent
                        orientation: Qt.Horizontal
                        categories: ["CPU", "RAM", "Disk", "Net", "GPU"]
                        values: [68.4, 52.1, 84.7, 39.2, 71.5]
                        color: "ansi:green"
                        showValues: true
                        valueSuffix: "%"
                        valueAxis.max: 100
                    }
                }
            }

            // Tab 2: Heatmap
            Panel {
                anchors.fill: parent
                visible: root.activeTab === 2
                border {
                    style: Border.Rounded
                    color: "ansi:magenta"
                }
                title: Text {
                    text: " Latency Heatmap (" + root.scaleNames[root.heatmapScaleIndex] + " • " + (root.heatmapFullBlock ? "FullBlock" : "HalfBlock") + ") "
                    bold: true
                }
                titleTrailing: Text {
                    visible: latencyHeatmap.hit.valid
                    text: latencyHeatmap.hit.valid ? (" [" + latencyHeatmap.hit.rowLabel + "," + latencyHeatmap.hit.columnLabel + "] " + latencyHeatmap.formatValue(latencyHeatmap.hit.value) + " ") : ""
                    color: "ansi:yellow"
                    bold: true
                }

                Heatmap {
                    id: latencyHeatmap

                    readonly property heatmapHit hit: (heatmapHover.containsMouse && latencyHeatmap.gridRevision >= 0) ? latencyHeatmap.pick(heatmapHover.x + heatmapHover.mouseX, heatmapHover.y + heatmapHover.mouseY) : latencyHeatmap.pick(-1, -1)

                    anchors.fill: parent
                    title: "Cluster Rack Thermal Profile (°C)"
                    values: root.buildHeatmapMatrix()
                    renderMode: root.heatmapFullBlock ? Heatmap.FullBlock : Heatmap.HalfBlock
                    colorScale: root.heatmapScaleIndex
                    showValues: root.heatmapShowValues
                    showColorBar: true
                    suffix: "°C"
                    xLabels: ["00", "02", "04", "06", "08", "10", "12", "14", "16", "18", "20", "22"]
                    yLabels: ["R0", "R1", "R2", "R3", "R4", "R5", "R6", "R7"]

                    MouseArea {
                        id: heatmapHover
                        x: latencyHeatmap.gridRect.x
                        y: latencyHeatmap.gridRect.y
                        width: latencyHeatmap.gridRect.width
                        height: latencyHeatmap.gridRect.height
                        hoverEnabled: root.inspectEnabled && root.activeTab === 2
                    }
                }
            }

            // Tab 3: Gauges
            ColumnLayout {
                anchors.fill: parent
                visible: root.activeTab === 3
                spacing: 1

                Panel {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    border {
                        style: Border.Rounded
                        color: "ansi:yellow"
                    }
                    title: Text {
                        text: " Vertical Zoned & Bullet Meters "
                        bold: true
                    }

                    RowLayout {
                        anchors.fill: parent
                        spacing: 2

                        Gauge {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            orientation: Qt.Vertical
                            thresholdMode: Gauge.Solid
                            showThresholdMarkers: true
                            targetValue: 75
                            label: "CPU Load"
                            unit: "%"
                            decimals: 1
                            min: 0
                            max: 100
                            warningThreshold: 70
                            dangerThreshold: 85
                            value: root.cpuLoad
                        }

                        Gauge {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            orientation: Qt.Vertical
                            thresholdMode: Gauge.Zoned
                            showThresholdMarkers: true
                            targetValue: 65
                            label: "Core Temp"
                            unit: "°C"
                            decimals: 1
                            min: 20
                            max: 100
                            warningThreshold: 70
                            dangerThreshold: 85
                            value: root.coreTemp
                        }

                        Gauge {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            orientation: Qt.Vertical
                            thresholdMode: Gauge.Zoned
                            showThresholdMarkers: true
                            targetValue: 2200
                            label: "Spindle"
                            unit: " RPM"
                            decimals: 0
                            min: 0
                            max: 3000
                            warningThreshold: 2100
                            dangerThreshold: 2600
                            value: root.fanRpm
                        }

                        Gauge {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            orientation: Qt.Vertical
                            thresholdMode: Gauge.Zoned
                            showThresholdMarkers: true
                            label: "Memory"
                            unit: "%"
                            decimals: 0
                            min: 0
                            max: 100
                            warningThreshold: 75
                            dangerThreshold: 90
                            value: Math.min(100, root.cpuLoad * 0.8 + 12)
                        }
                    }
                }

                Panel {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 11
                    border {
                        style: Border.Rounded
                        color: "ansi:green"
                    }
                    title: Text {
                        text: " Horizontal Segmented & Bullet Gauges (+ / - to step) "
                        bold: true
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 1

                        Gauge {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 2
                            thresholdMode: Gauge.Solid
                            showThresholdMarkers: true
                            targetValue: 75
                            label: "CPU Load (Solid)"
                            unit: "%"
                            decimals: 1
                            min: 0
                            max: 100
                            warningThreshold: 70
                            dangerThreshold: 85
                            value: root.cpuLoad
                        }

                        Gauge {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 2
                            thresholdMode: Gauge.Zoned
                            showThresholdMarkers: true
                            targetValue: 65
                            label: "Core Temp (Zoned)"
                            unit: "°C"
                            decimals: 1
                            min: 20
                            max: 100
                            warningThreshold: 70
                            dangerThreshold: 85
                            value: root.coreTemp
                        }

                        Gauge {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 3
                            thresholdMode: Gauge.Solid
                            showThresholdMarkers: true
                            showScale: true
                            targetValue: 2200
                            label: "Spindle Speed"
                            unit: " RPM"
                            decimals: 0
                            min: 0
                            max: 3000
                            warningThreshold: 2100
                            dangerThreshold: 2600
                            value: root.fanRpm
                        }
                    }
                }
            }
        }

        // Footer shortcut bar
        Text {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            dim: true
            text: root.activeTab === 0 ? (" [1-4/Tab] View  [M] Braille/HalfBlock  [I] Inspect:" + (root.inspectEnabled ? "ON" : "OFF") + "  [S] Sample  [L] Live  [Q/Esc] Quit") : (root.activeTab === 1 ? (" [1-4/Tab] View  [B] Grouped/Stacked  [I] Inspect:" + (root.inspectEnabled ? "ON" : "OFF") + "  [Q/Esc] Quit") : (root.activeTab === 2 ? (" [1-4/Tab] View  [M] Half/FullBlock  [C] Scale  [V] Values  [I] Inspect:" + (root.inspectEnabled ? "ON" : "OFF") + "  [Q/Esc] Quit") : " [1-4/Tab] View  [+/-] Adjust Gauge Values  [Q/Esc] Quit"))
        }
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Q || event.key === Qt.Key_Escape) {
            Qt.quit();
            event.accepted = true;
            return;
        }
        if (event.key === Qt.Key_1) {
            root.activeTab = 0;
            event.accepted = true;
        } else if (event.key === Qt.Key_2) {
            root.activeTab = 1;
            event.accepted = true;
        } else if (event.key === Qt.Key_3) {
            root.activeTab = 2;
            event.accepted = true;
        } else if (event.key === Qt.Key_4) {
            root.activeTab = 3;
            event.accepted = true;
        } else if (event.key === Qt.Key_Tab) {
            root.activeTab = (root.activeTab + 1) % 4;
            event.accepted = true;
        } else if (event.key === Qt.Key_Backtab) {
            root.activeTab = (root.activeTab + 3) % 4;
            event.accepted = true;
        } else if (event.key === Qt.Key_M) {
            if (root.activeTab === 0)
                root.halfBlockMode = !root.halfBlockMode;
            else if (root.activeTab === 2)
                root.heatmapFullBlock = !root.heatmapFullBlock;
            event.accepted = true;
        } else if (event.key === Qt.Key_S && root.activeTab === 0) {
            root.pushTelemetrySample();
            event.accepted = true;
        } else if (event.key === Qt.Key_L && root.activeTab === 0) {
            root.liveStreaming = !root.liveStreaming;
            event.accepted = true;
        } else if (event.key === Qt.Key_I && root.activeTab <= 2) {
            root.inspectEnabled = !root.inspectEnabled;
            event.accepted = true;
        } else if (event.key === Qt.Key_B && root.activeTab === 1) {
            root.stackedBars = !root.stackedBars;
            event.accepted = true;
        } else if (event.key === Qt.Key_C && root.activeTab === 2) {
            root.heatmapScaleIndex = (root.heatmapScaleIndex + 1) % root.scaleNames.length;
            event.accepted = true;
        } else if (event.key === Qt.Key_V && root.activeTab === 2) {
            root.heatmapShowValues = !root.heatmapShowValues;
            event.accepted = true;
        } else if ((event.key === Qt.Key_Plus || event.key === Qt.Key_Equal) && root.activeTab === 3) {
            root.cpuLoad = Math.min(100.0, root.cpuLoad + 8.0);
            root.coreTemp = Math.min(100.0, root.coreTemp + 5.0);
            root.fanRpm = Math.min(3000.0, root.fanRpm + 200.0);
            event.accepted = true;
        } else if (event.key === Qt.Key_Minus && root.activeTab === 3) {
            root.cpuLoad = Math.max(0.0, root.cpuLoad - 8.0);
            root.coreTemp = Math.max(20.0, root.coreTemp - 5.0);
            root.fanRpm = Math.max(0.0, root.fanRpm - 200.0);
            event.accepted = true;
        }
    }
}

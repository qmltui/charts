# QmlTui.Charts

Retained-mode terminal charting and data visualization addon for [QmlTui](https://github.com/qmltui/qmltui). Zero third-party dependencies beyond Qt 6.8 (`Qt6::Core`, `Qt6::Qml`) and `QmlTui::Core` / `QmlTui::Controls`.

## Types (`import QmlTui.Charts`)

| Type | Role |
| --- | --- |
| `ChartView` | Cartesian plot with Braille (`2x4`) and HalfBlock (`1x2`) subpixel rendering, pre-created default auto-ranging `ValueAxis` (`axisX`, `axisY`), optional dual Y-axis (`axisYRight`), combo `BarSeries` + `LineSeries` / `AreaSeries` / `ScatterSeries`, `ReferenceLine` annotations (above or behind data), and stateless `pick()` / `pickIndex()` / `mapToData()` / `mapToPlot()` primitives for custom crosshairs and readouts. |
| `LineSeries` | Multi-point, `closed` (XY phase orbits), or `stepped` (discrete signal) line series with optional gradient and markers. |
| `AreaSeries` | Filled area series with configurable `baseline`, `Solid` or `Dithered` fill, and optional outline. |
| `ScatterSeries` | Subpixel (`Dot`, `Cross`) or cell-resolution Unicode `Glyph` scatter markers. |
| `BarSeries` / `BarSet` | Vertical and horizontal `Grouped` or `Stacked` bar series with 1/8-cell sub-block precision (`▁`–`█`, `▏`–`█`) directly inside `ChartView`. |
| `BarChart` | Thin QML convenience wrapper around `ChartView` + `BarSeries` + `CategoryAxis` + `ValueAxis`. |
| `ValueAxis` / `CategoryAxis` | Numeric axes with 1-2-5 nice ticks, partial explicit bounds (`NaN` unpins), `effectiveMin`/`effectiveMax`, `formatValue()`, and `windowSpan` scrolling windows; categorical axes with auto-elision and `labelAt()`. |
| `ReferenceLine` | Horizontal or vertical threshold/guide line with optional inline label, `includeInRange`, `behindData` layer ordering, and primary or right Y-axis targeting. |
| `ChartLegend` | Declarative series/bar-set legend with colored swatches and optional click/keyboard-toggleable visibility backed by `ChartView.legendModel`. |
| `TimeSeriesModel` | Fixed-capacity ring buffer (`QAbstractListModel`) with $O(1)$-amortized bounds, batch/typed `appendValues`/`replaceValues`/`replacePoints`, and zero-copy C++ fast path for high-rate streaming. |
| `Heatmap` | 2D color matrix with `HalfBlock` (`▀` fg+bg, 2 rows per terminal row) and `FullBlock` modes, perceptual color scales (`Viridis`, `Plasma`, `Inferno`, `Thermal`, `Monochrome`), custom `Gradient`, colorbar, `QAbstractItemModel`/typed matrix input, and stateless `gridRect` + `pick()` / `pickCell()` primitives. |
| `Gauge` | Linear telemetry meter rendered with 1/8-cell sub-block precision in `Qt.Horizontal` or `Qt.Vertical` orientation, with `Solid` and `Zoned` (high or inverted) threshold coloring, compact 1-row inline layout, optional threshold markers, bullet-chart `targetValue` markers, and scale labels. |

## Quick Example

```qml
pragma ComponentBehavior: Bound
import QmlTui
import QmlTui.Charts

Terminal {
    ChartView {
        id: chart
        anchors.fill: parent
        title: "Latency (ms)"

        valueAxisY.min: 0
        valueAxisY.suffix: "ms"

        ReferenceLine {
            value: 50
            label: "SLA"
            color: "ansi:yellow"
        }

        AreaSeries {
            name: "p95"
            color: "ansi:cyan"
            values: [18, 22, 31, 27, 46, 58, 39, 29]
        }

        LineSeries {
            name: "p50"
            color: "ansi:green"
            values: [10, 12, 15, 14, 20, 24, 18, 13]
        }
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Q || event.key === Qt.Key_Escape) {
            Qt.quit();
            event.accepted = true;
        }
    }
}
```

### Composable Crosshair & Inspection

`ChartView` and `Heatmap` stay pure and non-interactive by default; compose your own crosshair, markers, or status-bar readout with `MouseArea`, `pick()`, and `ReferenceLine { behindData: true }`:

```qml
ChartView {
    id: chart
    readonly property chartHit hit: (hover.containsMouse && chart.plotRevision >= 0)
        ? chart.pick(hover.x + hover.mouseX, hover.y + hover.mouseY)
        : chart.pick(-1, -1)

    ReferenceLine {
        orientation: Qt.Vertical
        behindData: true
        visible: chart.hit.valid
        value: chart.hit.x
        dashed: true
        dim: true
    }

    LineSeries { id: s; values: [10, 22, 18, 34, 29] }

    Text { visible: chart.hit.valid; x: chart.hit.cellX; y: chart.hit.cellY; text: "●"; color: chart.hit.color; bold: true }

    MouseArea {
        id: hover
        x: chart.plotRect.x; y: chart.plotRect.y
        width: chart.plotRect.width; height: chart.plotRect.height
        hoverEnabled: true
    }
}
```

## Building

```bash
cmake -S . -B build -DQMLTUI_CHARTS_BUILD_TESTS=ON -DQMLTUI_CHARTS_BUILD_EXAMPLES=ON
cmake --build build --target all all_qmllint
ctest --test-dir build -LE Demo --output-on-failure
```

To consume an installed `QmlTui 0.6` prefix instead of `FetchContent`, and optionally install `QmlTui.Charts` (`QmlTuiChartsConfig.cmake`):

```bash
cmake -S . -B build-installed -DQMLTUI_USE_INSTALLED=ON -DCMAKE_PREFIX_PATH=/path/to/qmltui-prefix
cmake --build build-installed
ctest --test-dir build-installed -LE Demo --output-on-failure
cmake --install build-installed --prefix /path/to/qmltui-prefix
```

Downstream CMake projects can then consume the installed package with `find_package(QmlTuiCharts 0.6 REQUIRED)` and link `QmlTui::Charts`.

## License

Source and build files are **BSD-3-Clause**; documentation is **CC-BY-4.0**. See [`LICENSE.md`](LICENSE.md).

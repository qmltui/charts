# `QmlTui.Charts`

Retained-mode terminal charting and telemetry visualization add-on for [QmlTui](https://github.com/qmltui/qmltui). Zero third-party dependencies beyond Qt 6.8+ (`Qt6::Core`, `Qt6::Qml`) and `QmlTui::Core` / `QmlTui::Controls`.

![QmlTui.Charts Example](assets/casts/hello_charts.gif)

For full-scale applications built on `QmlTui.Charts`, see [`plotting_dashboard`](https://github.com/qmltui/apps/tree/main/apps/plotting_dashboard) and [`industrial_plc_hmi`](https://github.com/qmltui/apps/tree/main/apps/industrial_plc_hmi) in [`qmltui/apps`](https://github.com/qmltui/apps).

## Documentation

- **[Guides & Inspection](guide.md)**: Subpixel rendering modes, dual Y-axes, composable crosshairs with `pick()`, streaming ring buffers (`TimeSeriesModel`), heatmaps, and gauges.
- **[API Reference](reference.md)**: Complete properties, enums, and methods across all 14 charting and telemetry types.

## Provided Types (`import QmlTui.Charts`)

| Type | Role |
| :--- | :--- |
| `ChartView` | Cartesian plot with Braille (`2×4`) and HalfBlock (`1×2`) subpixel rendering, pre-created default auto-ranging `ValueAxis` (`axisX`, `axisY`), optional dual Y-axis (`axisYRight`), combo `BarSeries` + `LineSeries` / `AreaSeries` / `ScatterSeries`, `ReferenceLine` annotations (above or behind data), and stateless `pick()` / `pickIndex()` / `mapToData()` / `mapToPlot()` primitives. |
| `LineSeries` | Multi-point, `closed` (XY phase orbits), or `stepped` (discrete signal) line series with optional gradient and markers. |
| `AreaSeries` | Filled area series with configurable `baseline`, `Solid` or `Dithered` fill, and optional outline. |
| `ScatterSeries` | Subpixel (`Dot`, `Cross`) or cell-resolution Unicode `Glyph` scatter markers. |
| `BarSeries` / `BarSet` | Vertical and horizontal `Grouped` or `Stacked` bar series with 1/8-cell sub-block precision (`▁`–`█`, `▏`–`█`) directly inside `ChartView`. |
| `BarChart` | Thin QML convenience wrapper around `ChartView` + `BarSeries` + `CategoryAxis` + `ValueAxis`. |
| `ValueAxis` / `CategoryAxis` | Numeric axes with 1-2-5 nice ticks, partial explicit bounds (`NaN` unpins), `effectiveMin`/`effectiveMax`, `formatValue()`, and `windowSpan` scrolling windows; categorical axes with auto-elision and `labelAt()`. |
| `ReferenceLine` | Horizontal or vertical threshold/guide line with optional inline label, `includeInRange`, `behindData` layer ordering, and primary or right Y-axis targeting. |
| `ChartLegend` | Declarative series/bar-set legend with colored swatches and optional click/keyboard-toggleable visibility backed by `ChartView.legendModel`. |
| `TimeSeriesModel` | Fixed-capacity ring buffer (`QAbstractListModel`) with `O(1)`-amortized bounds, batch/typed `appendValues`/`replaceValues`/`replacePoints`, and zero-copy C++ fast path for high-rate streaming. |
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

See [`examples/hello_charts/`](../examples/hello_charts/) for a complete runnable demo.

## Consuming in CMake

### Option 1: CMake `FetchContent`

```cmake
include(FetchContent)
FetchContent_Declare(
    qmltui_charts
    GIT_REPOSITORY https://github.com/qmltui/charts.git
    GIT_TAG main
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(qmltui_charts)

qt_add_qml_module(my_app
    URI MyApp
    QML_FILES Main.qml
    DEPENDENCIES TARGET QmlTui::Core TARGET QmlTui::Controls TARGET QmlTuiCharts
)
target_link_libraries(my_app PRIVATE QmlTui::Core QmlTui::Controls QmlTui::Charts)
```

### Option 2: Installed Package (`find_package`)

```cmake
find_package(QmlTui 0.6 REQUIRED COMPONENTS Core Controls)
find_package(QmlTuiCharts 0.6 REQUIRED)
target_link_libraries(my_app PRIVATE QmlTui::Core QmlTui::Controls QmlTui::Charts)
```

## Standalone Build & Tests

```sh
cmake -S . -B build -DQMLTUI_CHARTS_BUILD_TESTS=ON -DQMLTUI_CHARTS_BUILD_EXAMPLES=ON
cmake --build build --target all all_qmllint
ctest --test-dir build -LE Demo --output-on-failure
```

To build against an installed `QmlTui` prefix and install `QmlTui.Charts` (`QmlTuiChartsConfig.cmake`):

```sh
cmake -S . -B build-installed -DQMLTUI_USE_INSTALLED=ON -DCMAKE_PREFIX_PATH=/path/to/qmltui-prefix
cmake --build build-installed
ctest --test-dir build-installed -LE Demo --output-on-failure
cmake --install build-installed --prefix /path/to/qmltui-prefix
```

## License

Source and build files are **BSD-3-Clause**; documentation is **CC-BY-4.0**. See [`LICENSE.md`](../LICENSE.md).

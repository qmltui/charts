# `QmlTui.Charts`

Retained-mode terminal charting and data visualization add-on for [QmlTui](https://github.com/qmltui/qmltui). Zero third-party dependencies beyond Qt 6.8+ (`Qt6::Core`, `Qt6::Qml`) and `QmlTui::Core` / `QmlTui::Controls`.

![QmlTui.Charts Example](docs/assets/casts/hello_charts.gif)

For full-scale applications built on `QmlTui.Charts`, see [`plotting_dashboard`](https://github.com/qmltui/apps/tree/main/apps/plotting_dashboard) and [`industrial_plc_hmi`](https://github.com/qmltui/apps/tree/main/apps/industrial_plc_hmi) in [`qmltui/apps`](https://github.com/qmltui/apps).

## Documentation

- **[Overview & Quickstart](docs/index.md)** ([Online Portal](https://qmltui.github.io/addons/charts/))
- **[Guides & Interactive Inspection](docs/guide.md)**: Subpixel rendering modes, dual Y-axes, composable crosshairs with `pick()`, high-rate `TimeSeriesModel` streaming, heatmaps, and gauges.
- **[API Reference](docs/reference.md)**: Complete properties, enums, and methods for `ChartView`, `LineSeries`, `AreaSeries`, `ScatterSeries`, `BarSeries`, `BarSet`, `BarChart`, `ValueAxis`, `CategoryAxis`, `ReferenceLine`, `ChartLegend`, `TimeSeriesModel`, `Heatmap`, and `Gauge`.

## Consuming via CMake `FetchContent`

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

Or with an installed package:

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

To build against an installed `QmlTui` prefix and optionally install `QmlTui.Charts` (`QmlTuiChartsConfig.cmake`):

```sh
cmake -S . -B build-installed -DQMLTUI_USE_INSTALLED=ON -DCMAKE_PREFIX_PATH=/path/to/qmltui-prefix
cmake --build build-installed
ctest --test-dir build-installed -LE Demo --output-on-failure
cmake --install build-installed --prefix /path/to/qmltui-prefix
```

## License

Source and build files are **BSD-3-Clause**; documentation is **CC-BY-4.0**. See [`LICENSE.md`](LICENSE.md).

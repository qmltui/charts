# Guides & Interactive Inspection

## Subpixel Rendering & Axes

`ChartView` renders Cartesian series onto a subpixel canvas mapped directly to terminal cells:

- **`ChartView.Braille`** *(default)*: `2×4` dots per cell for crisp line, area, and scatter curves.
- **`ChartView.HalfBlock`**: `1×2` half-block pixels (`▀`/`▄`) for higher-contrast filled blocks.
- **`cellColorMode`**: Choose `ChartView.LastDot` or `ChartView.Average` when overlapping series land in the same terminal cell.

Every `ChartView` creates default auto-ranging `ValueAxis` instances (`valueAxisX` / `valueAxisY`). Set `min` or `max` explicitly (assign `NaN` to unpin one side), or attach a secondary `axisYRight: ValueAxis { ... }` and bind a series's `axisY: chart.axisYRight` for dual-scale plots.

## Composable Crosshair & Inspection

`ChartView` and `Heatmap` stay pure and non-interactive by default; compose your own crosshair, markers, or status-bar readout with `MouseArea`, `pick()`, and `ReferenceLine { behindData: true }`. Depend on `chart.plotRevision >= 0` (or `heatmap.gridRevision >= 0`) in your binding so hover hits recompute automatically whenever data or layout updates:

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

    Text {
        visible: chart.hit.valid
        x: chart.hit.cellX
        y: chart.hit.cellY
        text: "●"
        color: chart.hit.color
        bold: true
    }

    MouseArea {
        id: hover
        x: chart.plotRect.x
        y: chart.plotRect.y
        width: chart.plotRect.width
        height: chart.plotRect.height
        hoverEnabled: true
    }
}
```

Use `chart.pick(cellX, cellY, snapMode)` with `ChartView.SnapAuto`, `ChartView.NearestX`, or `ChartView.NearestPoint`, or step through data points via keyboard with `chart.pickIndex(index, series)`.

## High-Rate Streaming with `TimeSeriesModel`

For real-time telemetry, feed a fixed-capacity `TimeSeriesModel` (a `QAbstractListModel` ring buffer with `O(1)`-amortized min/max bounds and a zero-copy C++ fast path into `AbstractSeries`) and pin the horizontal axis with `windowSpan`:

```qml
TimeSeriesModel {
    id: cpuModel
    capacity: 300
    autoXStep: 1.0
}

ChartView {
    valueAxisX.windowSpan: 120
    valueAxisY.min: 0
    valueAxisY.max: 100
    valueAxisY.suffix: "%"

    LineSeries {
        name: "CPU"
        color: "ansi:cyan"
        model: cpuModel
    }
}
```

From C++, push batches efficiently with `append(y)`, `appendPoint(x, y)`, `appendValues(QList<double>)`, `replaceValues(...)`, or `replacePoints(...)`.

## Heatmaps & Telemetry Gauges

- **`Heatmap`**: Set `rows`, `columns`, and `values` (or a `QAbstractItemModel` via `model`, or call `setMatrixValues()` from C++). Pick `Heatmap.HalfBlock` (2 matrix rows per cell row) or `Heatmap.FullBlock`, select a perceptual `colorScale` (`Viridis`, `Plasma`, `Inferno`, `Thermal`, `Monochrome`) or custom `Gradient`, and inspect cells with `heatmap.pick(cellX, cellY)` / `pickCell(row, col)`.
- **`Gauge`**: Renders 1/8-cell sub-block precision meters in `Qt.Horizontal` or `Qt.Vertical` orientation. Use `thresholdMode: Gauge.Zoned` with `warningThreshold`, `dangerThreshold`, `invertThresholds`, and `targetValue` for bullet-chart telemetry bars.

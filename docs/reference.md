# `QmlTui.Charts` API Reference

- **QML Import**: `import QmlTui.Charts`
- **CMake Target**: `QmlTui::Charts` (`find_package(QmlTuiCharts)`)
- **Dependencies**: `QmlTui::Core`, `QmlTui::Controls`

## `ChartView`

Cartesian plot item (`qmltui::Item`) hosting series, axes, and reference lines.

- **Enums**:
  - `RenderMode`: `Braille`, `HalfBlock`
  - `CellColorMode`: `LastDot`, `Average`
  - `GridStyle`: `NoGrid`, `Dots`, `Lines`
  - `SnapMode`: `SnapAuto`, `NearestX`, `NearestPoint`
- **Properties**: `title`, `titleColor`, `backgroundColor`, `axisX` (`ChartAxis`), `axisY` (`ChartAxis`), `valueAxisX` (`ValueAxis`, read-only), `valueAxisY` (`ValueAxis`, read-only), `axisYRight` (`ValueAxis`), `seriesList` (read-only), `legendEntries` (read-only), `legendModel` (`QAbstractItemModel`, read-only), `plotRect` (`rect`, read-only), `plotRevision` (`int`, read-only), `renderMode`, `cellColorMode`, `gridStyle`.
- **Methods (`Q_INVOKABLE`)**:
  - `addSeries(series)`, `removeSeries(series)`
  - `addReferenceLine(line)`, `removeReferenceLine(line)`
  - `mapToData(cellX, cellY, yAxis = null)` → `point`
  - `mapToPlot(x, y, yAxis = null)` → `point`
  - `pick(cellX, cellY, snapMode = ChartView.SnapAuto)` → `chartHit`
  - `pickIndex(index, series = null)` → `chartHit`

### `chartHit` (`qmltui::charts::ChartHit`)

Value type returned by `ChartView.pick()` and `pickIndex()`:
`valid` (`bool`), `series` (`AbstractSeries`), `seriesName` (`string`), `index` (`int`), `x` (`real`), `y` (`real`), `cellX` (`int`), `cellY` (`int`), `color` (`color`), `isNearestX` (`bool`).

## Series Types

### `AbstractSeries` (Base)

Common base (`QObject`) for `LineSeries`, `AreaSeries`, `ScatterSeries`, and `BarSeries`.

- **Properties**: `name`, `visible`, `color`, `gradient` (`Gradient`), `dim`, `axisY` (`ValueAxis`), `model` (`QAbstractItemModel`), `xRole`, `yRole`, `values` (`var`), `points` (`var`), `count` (`int`, read-only).
- **Methods**: `setNumericValues(QList<double>)`, `setPointList(QList<QPointF>)`, `nearestIndex(double x)`, `nearestPoint(double x)`.

### `LineSeries` (inherits `AbstractSeries`)

- **Properties**: `closed` (`bool`, for XY phase orbits), `stepped` (`bool`), `showMarkers` (`bool`).

### `AreaSeries` (inherits `AbstractSeries`)

- **Enum `FillStyle`**: `Solid`, `Dithered`.
- **Properties**: `stepped`, `showMarkers`, `baseline` (`real`), `fillColor` (`color`), `fillDim` (`bool`), `drawOutline` (`bool`), `fillStyle`.

### `ScatterSeries` (inherits `AbstractSeries`)

- **Enum `MarkerStyle`**: `Dot`, `Cross`, `Glyph`.
- **Properties**: `markerStyle`, `markerGlyph` (`string`).

### `BarSeries`, `BarSet`, and `BarChart`

- **`BarSet`**: `label`, `color`, `gradient`, `values`, `visible`, `count` (read-only); method `setNumericValues(QList<double>)`.
- **`BarSeries`** (inherits `AbstractSeries`):
  - **Enum `Mode`**: `Grouped`, `Stacked`.
  - **Properties**: `barSets` (default property), `barSetList` (read-only), `orientation` (`Qt.Vertical` / `Qt.Horizontal`), `mode`, `barWidth`, `barSpacing`, `groupSpacing`, `showValues`, `valueSuffix`, `valueFormat`.
  - **Methods**: `appendBarSet(set)`, `clearBarSets()`.
- **`BarChart`** (QML `ChartView` convenience wrapper): `categories`, `values`, `model`, `orientation`, `mode`, `color`, `gradient`, `barWidth`, `barSpacing`, `groupSpacing`, `showValues`, `valueSuffix`, `valueFormat`, `barSets`, plus `barSeries`, `categoryAxis`, and `valueAxis`.

## Axes, Annotations & Legend

### `ChartAxis`, `ValueAxis`, and `CategoryAxis`

- **`ChartAxis` (base)**: `title`, `visible`, `showLabels`, `showGrid`, `showAxisLine`, `color`, `labelColor`, `gridColor`, `dimGrid`.
- **`ValueAxis`**: `min`, `max`, `effectiveMin` (read-only), `effectiveMax` (read-only), `autoRange`, `niceBounds`, `windowSpan`, `tickCount`, `labelFormat`, `suffix`, `labelWidth`; methods `resetRange()`, `formatValue(value)`.
- **`CategoryAxis`**: `categories` (`list<string>`), `maxLabelWidth` (`int`); method `labelAt(index)`.

### `ReferenceLine`

- **Properties**: `orientation` (`Qt.Horizontal` / `Qt.Vertical`), `value` (`real`), `axis` (`ValueAxis`), `label` (`string`), `color` (`color`), `dashed` (`bool`), `dim` (`bool`), `visible` (`bool`), `includeInRange` (`bool`), `behindData` (`bool`).

### `ChartLegend`

- **Properties**: `chart` (`ChartView`), `entries` (`var`), `orientation`, `spacing`, `verticalSpacing`, `swatch` (`string`), `toggleable` (`bool`), `textColor` (`color`).

## `TimeSeriesModel`

Fixed-capacity ring-buffer `QAbstractListModel` (`Roles`: `XRole`, `YRole`, `IndexRole`).

- **Properties**: `capacity`, `count` (read-only), `autoXStep`, `minX`, `maxX`, `minY`, `maxY`, `latestX`, `latestY` (all bounds/latest read-only).
- **Methods**: `at(index)`, `append(y)`, `appendPoint(x, y)`, `appendValues(QList<double>)`, `appendPoints(QList<QPointF>)`, `replaceValues(QList<double>)`, `replacePoints(QList<QPointF>)`, `setValues(QVariantList)`, `setPoints(QVariantList)`, `clear()`.

## `Heatmap`

2D color matrix (`qmltui::Item`) with perceptual palettes and inspection.

- **Enums**:
  - `RenderMode`: `HalfBlock`, `FullBlock`
  - `ColorScale`: `Viridis`, `Plasma`, `Inferno`, `Thermal`, `Monochrome`
- **Properties**: `title`, `titleColor`, `labelColor`, `backgroundColor`, `rows`, `columns`, `values`, `model` (`QAbstractItemModel`), `min`, `max`, `effectiveMin` (read-only), `effectiveMax` (read-only), `autoRange`, `renderMode`, `colorScale`, `gradient`, `xLabels`, `yLabels`, `showColorBar`, `showValues`, `valueFormat`, `suffix`, `gridRect` (read-only), `gridRevision` (read-only).
- **Methods**: `setCell(row, col, value)`, `setMatrix(rows, cols, flatValues)`, `setMatrixValues(rows, cols, flatValues)`, `resetRange()`, `pick(cellX, cellY)` → `heatmapHit`, `pickCell(row, column)` → `heatmapHit`, `formatValue(value)`.
- **`heatmapHit` fields**: `valid`, `row`, `column`, `value`, `rowLabel`, `columnLabel`, `cellRect`.

## `Gauge`

Linear telemetry meter (`qmltui::Item`) with 1/8-cell sub-block precision.

- **Enum `ThresholdMode`**: `Solid`, `Zoned`.
- **Properties**: `value`, `min`, `max`, `label`, `unit`, `decimals`, `valueFormat`, `showValue`, `showScale`, `orientation` (`Qt.Horizontal` / `Qt.Vertical`), `thresholdMode`, `showThresholdMarkers`, `invertThresholds`, `warningThreshold`, `dangerThreshold`, `targetValue`, `color`, `warningColor`, `dangerColor`, `targetColor`, `trackColor`, `labelColor`, `valueColor`, `gradient`, `backgroundColor`.

pragma ComponentBehavior: Bound

import QmlTui
import QmlTui.Charts

// Convenience wrapper composing ChartView + BarSeries + CategoryAxis + ValueAxis.
// Automatically swaps CategoryAxis onto axisY when orientation is Qt.Horizontal.
ChartView {
    id: root

    property list<string> categories: []
    property alias values: internalBarSeries.values
    property alias model: internalBarSeries.model
    property alias orientation: internalBarSeries.orientation
    property alias mode: internalBarSeries.mode
    property alias color: internalBarSeries.color
    property alias gradient: internalBarSeries.gradient
    property alias barWidth: internalBarSeries.barWidth
    property alias barSpacing: internalBarSeries.barSpacing
    property alias groupSpacing: internalBarSeries.groupSpacing
    property alias showValues: internalBarSeries.showValues
    property alias valueSuffix: internalBarSeries.valueSuffix
    property alias valueFormat: internalBarSeries.valueFormat
    default property alias barSets: internalBarSeries.barSets
    readonly property BarSeries barSeries: internalBarSeries
    readonly property CategoryAxis categoryAxis: CategoryAxis {
        id: catAxis
        categories: root.categories
        showGrid: false
    }
    readonly property ValueAxis valueAxis: ValueAxis {
        id: numericAxis
        min: 0
        labelFormat: root.valueFormat
        suffix: root.valueSuffix
    }

    axisX: root.orientation === Qt.Horizontal ? numericAxis : catAxis
    axisY: root.orientation === Qt.Horizontal ? catAxis : numericAxis

    data: [
        BarSeries {
            id: internalBarSeries
        }
    ]
}

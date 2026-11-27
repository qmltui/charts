pragma ComponentBehavior: Bound

import QmlTui
import QmlTui.Charts

// Declarative legend displaying color swatches and series/bar-set labels.
// Binds to ChartView.legendModel (in-place updates without delegate teardown)
// or accepts an explicit entries list of { name, color, visible, target }.
Item {
    id: root

    property ChartView chart: null
    property var entries: []
    property int orientation: Qt.Horizontal
    property int spacing: 2
    property int verticalSpacing: 0
    property string swatch: "■"
    property bool toggleable: false
    property color textColor: "default"

    readonly property bool useCustomEntries: root.entries !== undefined && root.entries !== null && root.entries.length > 0

    clip: true
    implicitWidth: root.orientation === Qt.Horizontal ? rowContainer.implicitWidth : colContainer.implicitWidth
    implicitHeight: root.orientation === Qt.Horizontal ? rowContainer.implicitHeight : colContainer.implicitHeight

    component LegendEntryItem: Item {
        id: entryItem

        required property string itemName
        required property color itemColor
        required property bool itemVisible
        required property QtObject itemTarget

        readonly property bool canToggle: root.toggleable && entryItem.itemTarget !== null

        function toggleVisibility(): void {
            if (!entryItem.canToggle)
                return;
            if (entryItem.itemTarget instanceof AbstractSeries) {
                const s = entryItem.itemTarget as AbstractSeries;
                s.visible = !s.visible;
            } else if (entryItem.itemTarget instanceof BarSet) {
                const bs = entryItem.itemTarget as BarSet;
                bs.visible = !bs.visible;
            }
        }

        implicitWidth: entryRow.implicitWidth
        implicitHeight: 1
        width: implicitWidth
        height: 1
        focusPolicy: entryItem.canToggle ? Qt.StrongFocus : Qt.NoFocus

        Keys.onPressed: event => {
            if (!entryItem.canToggle)
                return;
            if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                entryItem.toggleVisibility();
                event.accepted = true;
            }
        }

        Row {
            id: entryRow
            spacing: 1

            Text {
                text: entryItem.itemVisible ? root.swatch : "□"
                color: entryItem.itemColor
                dim: !entryItem.itemVisible
                bold: entryItem.activeFocus
            }

            Text {
                text: entryItem.itemName
                color: root.textColor
                dim: !entryItem.itemVisible
                strikethrough: !entryItem.itemVisible
                bold: entryItem.activeFocus
                underline: entryItem.activeFocus
            }
        }

        MouseArea {
            anchors.fill: parent
            enabled: entryItem.canToggle
            onClicked: entryItem.toggleVisibility()
        }
    }

    Row {
        id: rowContainer
        visible: root.orientation === Qt.Horizontal
        spacing: root.spacing

        Repeater {
            model: (root.orientation === Qt.Horizontal && !root.useCustomEntries && root.chart) ? root.chart.legendModel : null
            delegate: LegendEntryItem {
                id: hModelDelegate
                required property string name
                required property color color
                required property bool entryVisible
                required property QtObject target

                itemName: hModelDelegate.name
                itemColor: hModelDelegate.color
                itemVisible: hModelDelegate.entryVisible
                itemTarget: hModelDelegate.target
            }
        }

        Repeater {
            model: (root.orientation === Qt.Horizontal && root.useCustomEntries) ? root.entries : []
            delegate: LegendEntryItem {
                id: hCustomDelegate
                required property var modelData

                itemName: hCustomDelegate.modelData.name !== undefined ? String(hCustomDelegate.modelData.name) : ""
                itemColor: hCustomDelegate.modelData.color !== undefined ? hCustomDelegate.modelData.color : "default"
                itemVisible: hCustomDelegate.modelData.visible !== false
                itemTarget: (hCustomDelegate.modelData.target !== undefined && hCustomDelegate.modelData.target !== null) ? hCustomDelegate.modelData.target : null
            }
        }
    }

    Column {
        id: colContainer
        visible: root.orientation === Qt.Vertical
        spacing: root.verticalSpacing

        Repeater {
            model: (root.orientation === Qt.Vertical && !root.useCustomEntries && root.chart) ? root.chart.legendModel : null
            delegate: LegendEntryItem {
                id: vModelDelegate
                required property string name
                required property color color
                required property bool entryVisible
                required property QtObject target

                itemName: vModelDelegate.name
                itemColor: vModelDelegate.color
                itemVisible: vModelDelegate.entryVisible
                itemTarget: vModelDelegate.target
            }
        }

        Repeater {
            model: (root.orientation === Qt.Vertical && root.useCustomEntries) ? root.entries : []
            delegate: LegendEntryItem {
                id: vCustomDelegate
                required property var modelData

                itemName: vCustomDelegate.modelData.name !== undefined ? String(vCustomDelegate.modelData.name) : ""
                itemColor: vCustomDelegate.modelData.color !== undefined ? vCustomDelegate.modelData.color : "default"
                itemVisible: vCustomDelegate.modelData.visible !== false
                itemTarget: (vCustomDelegate.modelData.target !== undefined && vCustomDelegate.modelData.target !== null) ? vCustomDelegate.modelData.target : null
            }
        }
    }
}

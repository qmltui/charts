#include "AbstractSeries.h"
#include "BarSeries.h"
#include "ChartAxis.h"
#include "ChartView.h"
#include "Gauge.h"
#include "Heatmap.h"
#include "TimeSeriesModel.h"

#include <QmlTui/Core/Items/Item.h>
#include <QmlTui/Core/Items/Terminal.h>
#include <QmlTui/Core/Items/Text.h>
#include <QmlTui/Core/Primitives/TextGridBuffer.h>
#include <QAbstractTableModel>
#include <QElapsedTimer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QSignalSpy>
#include <QTest>
#include <cmath>
#include <limits>
#include <memory>

using namespace qmltui;
using namespace qmltui::charts;

namespace {

struct PaintedScene {
    QQmlEngine engine;
    std::unique_ptr<QObject> root;
    TextGridBuffer buffer;

    Item* rootItem() const { return qobject_cast<Item*>(root.get()); }
    Terminal* terminal() const { return qobject_cast<Terminal*>(root.get()); }
};

void paintKnownSubtree(Item* item, TextGridBuffer& buffer, int absX, int absY,
                       const ClipRect& clip) {
    if (!item || !item->visible()) {
        return;
    }
    if (auto* chart = qobject_cast<ChartView*>(item)) {
        chart->updateLayout();
        chart->paint(buffer, absX, absY, clip);
    } else if (auto* hm = qobject_cast<Heatmap*>(item)) {
        hm->paint(buffer, absX, absY, clip);
    } else if (auto* gauge = qobject_cast<Gauge*>(item)) {
        gauge->paint(buffer, absX, absY, clip);
    } else if (auto* text = qobject_cast<Text*>(item)) {
        text->paint(buffer, absX, absY, clip);
    }
    for (QObject* childObj : item->children()) {
        if (auto* child = qobject_cast<Item*>(childObj)) {
            paintKnownSubtree(child, buffer, absX + child->x(), absY + child->y(), clip);
        }
    }
}

bool loadAndPaint(PaintedScene& scene, const QByteArray& qmlSource, int width, int height) {
    QQmlComponent component(&scene.engine);
    component.setData(qmlSource, QUrl(QStringLiteral("qrc:/test_charts.qml")));
    if (component.isError()) {
        qWarning("QML compile errors: %s", qPrintable(component.errorString()));
        return false;
    }
    scene.root.reset(component.create());
    if (!scene.root) {
        qWarning("QML create failed: %s", qPrintable(component.errorString()));
        return false;
    }
    Item* root = scene.rootItem();
    if (!root) {
        return false;
    }
    root->setWidth(width);
    root->setHeight(height);
    scene.buffer.resize(width, height);
    scene.buffer.clear();
    paintKnownSubtree(root, scene.buffer, 0, 0, ClipRect{0, 0, width, height});
    return true;
}

QString bufferText(const TextGridBuffer& buffer) {
    QString out;
    for (int y = 0; y < buffer.height(); ++y) {
        for (int x = 0; x < buffer.width(); ++x) {
            const Cell& cell = buffer.cellAt(x, y);
            if (cell.continuation) {
                continue;
            }
            const QByteArrayView ch = cell.character();
            out += ch.isEmpty() ? QStringLiteral(" ") : QString::fromUtf8(ch.data(), ch.size());
        }
        if (y + 1 < buffer.height()) {
            out += QLatin1Char('\n');
        }
    }
    return out;
}

bool containsBraille(const QString& text) {
    for (QChar ch : text) {
        if (ch.unicode() >= 0x2801 && ch.unicode() <= 0x28FF) {
            return true;
        }
    }
    return false;
}

} // namespace

class TestCharts : public QObject {
    Q_OBJECT

private slots:
    void timeSeriesRingBufferAndBounds();
    void chartViewDefaultAxesAndPartialRange();
    void chartViewDualAxisAndReferenceLines();
    void chartViewSeriesTypesHalfBlockAndDegenerate();
    void barSeriesComboAndBarChartWrapper();
    void chartViewPickingAndUserCrosshair();
    void chartLegendExpandsSeriesAndBarSets();
    void heatmapHalfBlockFullBlockAndPicking();
    void gaugeHorizontalAndVerticalMeters();
    void noDirtyDuringPaint();
    void timeSeriesIncrementalBoundsAndBatchOps();
    void granularitySignalsAndLegendModelStability();
    void axisErgonomicsTitlesAndReferenceLineRange();
    void clippingDecimationAndNegativeBars();
    void chartViewAndHeatmapStayStatelessNoFocusNoMotion();
    void heatmapModelPickingAndLazyValues();
    void gaugeCompactInvertedAndVerticalScale();
};

void TestCharts::timeSeriesRingBufferAndBounds() {
    TimeSeriesModel model;
    model.setCapacity(4);
    model.setAutoXStep(2.0);

    model.append(10.0);
    model.append(30.0);
    model.append(20.0);
    model.append(40.0);
    QCOMPARE(model.count(), 4);
    QCOMPARE(model.rowCount(), 4);
    QCOMPARE(model.minX(), 0.0);
    QCOMPARE(model.maxX(), 6.0);
    QCOMPARE(model.minY(), 10.0);
    QCOMPARE(model.maxY(), 40.0);

    // Wraparound evicts (0, 10) and appends (8, 5).
    model.append(5.0);
    QCOMPARE(model.count(), 4);
    QCOMPARE(model.pointAt(0), QPointF(2.0, 30.0));
    QCOMPARE(model.pointAt(3), QPointF(8.0, 5.0));
    QCOMPARE(model.minX(), 2.0);
    QCOMPARE(model.maxX(), 8.0);
    QCOMPARE(model.minY(), 5.0);
    QCOMPARE(model.maxY(), 40.0);

    // Model roles match.
    QCOMPARE(model.data(model.index(0), TimeSeriesModel::XRole).toDouble(), 2.0);
    QCOMPARE(model.data(model.index(3), TimeSeriesModel::YRole).toDouble(), 5.0);

    model.clear();
    QCOMPARE(model.count(), 0);
}

void TestCharts::chartViewDefaultAxesAndPartialRange() {
    PaintedScene scene;
    const QByteArray qml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            title: "Default Axes"
            LineSeries {
                values: [10, 25, 18, 42, 35]
            }
        }
    )QML";
    QVERIFY(loadAndPaint(scene, qml, 44, 14));
    const QString text = bufferText(scene.buffer);
    QVERIFY(text.contains(QStringLiteral("Default Axes")));
    QVERIFY(text.contains(QStringLiteral("\u2502"))); // │ Y spine
    QVERIFY(text.contains(QStringLiteral("\u2500"))); // ─ X spine
    QVERIFY(containsBraille(text));

    // Partial min pinning + windowSpan streaming.
    PaintedScene streamScene;
    const QByteArray streamQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            axisX: ValueAxis { windowSpan: 10; tickCount: 3 }
            axisY: ValueAxis { min: 0; suffix: "%" }
            LineSeries {
                values: [20, 40, 60, 80]
            }
        }
    )QML";
    QVERIFY(loadAndPaint(streamScene, streamQml, 40, 12));
    const QString streamText = bufferText(streamScene.buffer);
    QVERIFY(streamText.contains(QStringLiteral("0%")));
    QVERIFY(containsBraille(streamText));
}

void TestCharts::chartViewDualAxisAndReferenceLines() {
    PaintedScene scene;
    const QByteArray qml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            axisY: ValueAxis { min: 20; max: 100; suffix: "C" }
            axisYRight: ValueAxis { id: rpmAxis; min: 0; max: 3000; suffix: "RPM" }

            ReferenceLine {
                value: 75
                label: "MAX"
                color: "ansi:yellow"
            }

            ReferenceLine {
                orientation: Qt.Vertical
                value: 2
                label: "T2"
                color: "ansi:cyan"
            }

            LineSeries {
                name: "Temp"
                color: "ansi:red"
                values: [30, 50, 72, 85, 65]
            }

            LineSeries {
                name: "Speed"
                color: "ansi:green"
                axisY: rpmAxis
                values: [500, 1200, 2100, 2800, 1900]
            }
        }
    )QML";
    QVERIFY(loadAndPaint(scene, qml, 64, 14));
    const QString text = bufferText(scene.buffer);
    QVERIFY(text.contains(QStringLiteral("100C")));
    QVERIFY(text.contains(QStringLiteral("3000RPM")));
    QVERIFY(text.contains(QStringLiteral("MAX")));
    QVERIFY(text.contains(QStringLiteral("T2")));
    QVERIFY(containsBraille(text));
}

void TestCharts::chartViewSeriesTypesHalfBlockAndDegenerate() {
    PaintedScene scene;
    const QByteArray qml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            renderMode: ChartView.HalfBlock
            AreaSeries {
                name: "Area"
                fillStyle: AreaSeries.Dithered
                values: [10, 30, NaN, 25, 40]
            }
            LineSeries {
                name: "Orbit"
                closed: true
                points: [
                    { x: 0, y: 10 },
                    { x: 2, y: 35 },
                    { x: 4, y: 15 }
                ]
            }
            ScatterSeries {
                name: "Marks"
                markerStyle: ScatterSeries.Glyph
                markerGlyph: "◆"
                points: [{ x: 2, y: 35 }]
            }
        }
    )QML";
    QVERIFY(loadAndPaint(scene, qml, 40, 12));
    const QString text = bufferText(scene.buffer);
    QVERIFY(text.contains(QStringLiteral("\u25C6"))); // ◆ glyph scatter
    QVERIFY(text.contains(QStringLiteral("\u2580")) || text.contains(QStringLiteral("\u2584")) ||
            text.contains(QStringLiteral("\u2588"))); // half/full blocks

    // Tiny viewport & flat constant data should never crash or paint out of bounds.
    PaintedScene tinyScene;
    const QByteArray tinyQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            title: "Tiny"
            LineSeries { values: [5, 5, 5, 5] }
        }
    )QML";
    QVERIFY(loadAndPaint(tinyScene, tinyQml, 8, 4));
}

void TestCharts::barSeriesComboAndBarChartWrapper() {
    // Combo BarSeries + LineSeries inside ChartView.
    PaintedScene comboScene;
    const QByteArray comboQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            axisX: CategoryAxis { categories: ["Q1", "Q2", "Q3"] }
            axisY: ValueAxis { min: 0; max: 100 }
            BarSeries {
                mode: BarSeries.Stacked
                showValues: true
                BarSet { label: "A"; color: "ansi:cyan"; values: [30, 45, 25] }
                BarSet { label: "B"; color: "ansi:green"; values: [20, 30, 40] }
            }
            LineSeries {
                name: "Trend"
                values: [40, 70, 60]
            }
        }
    )QML";
    QVERIFY(loadAndPaint(comboScene, comboQml, 48, 14));
    const QString comboText = bufferText(comboScene.buffer);
    QVERIFY(comboText.contains(QStringLiteral("Q1")));
    QVERIFY(comboText.contains(QStringLiteral("Q3")));
    QVERIFY(comboText.contains(QStringLiteral("\u2588"))); // █ bars
    QVERIFY(containsBraille(comboText));                   // overlaid LineSeries

    // Horizontal BarChart QML wrapper.
    PaintedScene hBarScene;
    const QByteArray hBarQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        BarChart {
            orientation: Qt.Horizontal
            categories: ["CPU", "RAM", "Disk"]
            values: [64, 41, 88]
            showValues: true
            valueSuffix: "%"
            valueAxis.max: 100
        }
    )QML";
    QVERIFY(loadAndPaint(hBarScene, hBarQml, 44, 10));
    const QString hText = bufferText(hBarScene.buffer);
    QVERIFY(hText.contains(QStringLiteral("CPU")));
    QVERIFY(hText.contains(QStringLiteral("Disk")));
    QVERIFY(hText.contains(QStringLiteral("88%")));
    QVERIFY(hText.contains(QStringLiteral("\u2588")));
}

void TestCharts::chartViewPickingAndUserCrosshair() {
    PaintedScene scene;
    const QByteArray qml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            id: chart
            objectName: "chart"
            valueAxisX.suffix: "s"
            valueAxisY.labelFormat: "%.1f"
            valueAxisY.suffix: "%"

            LineSeries {
                id: cpu
                objectName: "cpu"
                name: "CPU"
                color: "ansi:cyan"
                values: [10, 40, 25, 70, 50]
            }

            ReferenceLine {
                id: guide
                objectName: "guide"
                orientation: Qt.Vertical
                behindData: true
                dashed: true
                dim: true
                value: 2
                visible: true
            }
        }
    )QML";
    QVERIFY(loadAndPaint(scene, qml, 48, 14));
    auto* chart = qobject_cast<ChartView*>(scene.root.get());
    QVERIFY(chart != nullptr);
    auto* cpu = chart->findChild<AbstractSeries*>(QStringLiteral("cpu"));
    auto* guide = chart->findChild<ReferenceLine*>(QStringLiteral("guide"));
    QVERIFY(cpu != nullptr);
    QVERIFY(guide != nullptr);

    const QRect pr = chart->plotRect();
    QVERIFY(!pr.isEmpty());

    // Axis formatting & series binary-search lookup helpers.
    QCOMPARE(chart->valueAxisX()->formatValue(2.0), QStringLiteral("2s"));
    QCOMPARE(chart->valueAxisY()->formatValue(42.5), QStringLiteral("42.5%"));
    QCOMPARE(cpu->nearestIndex(2.1), 2);
    QCOMPARE(cpu->nearestPoint(2.1), QPointF(2.0, 25.0));

    // Out-of-bounds pick returns an invalid ChartHit.
    const ChartHit miss = chart->pick(-1, -1);
    QVERIFY(!miss.valid);
    QCOMPARE(miss.index, -1);
    QCOMPARE(miss.series, nullptr);

    // Pick at plot center snaps to a valid point in SnapAuto / NearestX / NearestPoint.
    const ChartHit autoHit = chart->pick(pr.center().x(), pr.center().y());
    QVERIFY(autoHit.valid);
    QCOMPARE(autoHit.series, cpu);
    QCOMPARE(autoHit.seriesName, QStringLiteral("CPU"));
    QVERIFY(autoHit.index >= 0 && autoHit.index < 5);
    QVERIFY(pr.contains(autoHit.cellX, autoHit.cellY));
    QVERIFY(autoHit.isNearestX);

    const ChartHit nearestPtHit =
        chart->pick(pr.center().x(), pr.center().y(), ChartView::SnapMode::NearestPoint);
    QVERIFY(nearestPtHit.valid);
    QVERIFY(!nearestPtHit.isNearestX);

    // Deterministic keyboard-stepping primitive: pickIndex.
    const ChartHit idxHit = chart->pickIndex(3);
    QVERIFY(idxHit.valid);
    QCOMPARE(idxHit.series, cpu);
    QCOMPARE(idxHit.index, 3);
    QCOMPARE(idxHit.x, 3.0);
    QCOMPARE(idxHit.y, 70.0);
    QVERIFY(pr.contains(idxHit.cellX, idxHit.cellY));
    QVERIFY(!chart->pickIndex(99).valid);

    // ReferenceLine with behindData: true paints vertical guide behind Braille without erasing it.
    const QString paintedText = bufferText(scene.buffer);
    QVERIFY(paintedText.contains(QStringLiteral("\u2506"))); // ┆ vertical guide
    QVERIFY(containsBraille(paintedText));
    const QPoint pt2 = chart->mapToPlot(2.0, 25.0);
    const QString pt2Char = QString::fromUtf8(scene.buffer.cellAt(pt2.x(), pt2.y()).character());
    QVERIFY(pt2Char != QStringLiteral("\u2506")); // curve cell not overwritten by behindData guide

    // Moving a crosshair ReferenceLine (includeInRange: false) only marks SelfDirty — no layout
    // recomputation and no plotRevision churn.
    const int revBeforeMove = chart->plotRevision();
    chart->clearDirty(Item::DirtyFlag::SelfDirty | Item::DirtyFlag::LayoutDirty);
    guide->setValue(3.0);
    QVERIFY(chart->dirtyFlags().testFlag(Item::DirtyFlag::SelfDirty));
    QVERIFY(!chart->dirtyFlags().testFlag(Item::DirtyFlag::LayoutDirty));
    QCOMPARE(chart->plotRevision(), revBeforeMove);

    // Geometry/data changes bump plotRevision so stationary pick() bindings refresh.
    QSignalSpy revSpy(chart, &ChartView::plotRevisionChanged);
    chart->setWidth(52);
    chart->updateLayout();
    QVERIFY(chart->plotRevision() > revBeforeMove);
    QVERIFY(revSpy.count() >= 1);

    // CategoryAxis::labelAt and BarSeries picking (vertical & horizontal).
    PaintedScene barScene;
    const QByteArray barQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            axisX: CategoryAxis {
                id: cats
                objectName: "cats"
                categories: ["Q1", "Q2", "Q3"]
            }
            BarSeries {
                BarSet { label: "Rev"; color: "ansi:green"; values: [20, 60, 40] }
            }
        }
    )QML";
    QVERIFY(loadAndPaint(barScene, barQml, 44, 12));
    auto* barChart = qobject_cast<ChartView*>(barScene.root.get());
    auto* cats = barChart->findChild<CategoryAxis*>(QStringLiteral("cats"));
    QVERIFY(barChart != nullptr && cats != nullptr);
    QCOMPARE(cats->labelAt(1), QStringLiteral("Q2"));
    QCOMPARE(cats->labelAt(9), QStringLiteral("10"));
    QCOMPARE(cats->labelAt(-1), QString());

    const ChartHit barHit =
        barChart->pick(barChart->plotRect().center().x(), barChart->plotRect().center().y());
    QVERIFY(barHit.valid);
    QCOMPARE(barHit.seriesName, QStringLiteral("Rev"));
    QCOMPARE(barHit.index, 1);
    QCOMPARE(barHit.y, 60.0);
}

void TestCharts::chartLegendExpandsSeriesAndBarSets() {
    PaintedScene scene;
    const QByteArray qml = R"QML(
        import QmlTui
        import QmlTui.Charts

        Item {
            ChartView {
                id: chart
                objectName: "chart"
                width: 44
                height: 10
                BarSeries {
                    BarSet { label: "API"; color: "ansi:cyan"; values: [10, 20] }
                    BarSet { label: "Worker"; color: "ansi:green"; values: [15, 25] }
                }
                LineSeries { name: "Budget"; values: [20, 35] }
            }
            ChartLegend {
                id: legend
                objectName: "legend"
                y: 10
                chart: chart
                width: 44
                height: 1
            }
        }
    )QML";
    QVERIFY(loadAndPaint(scene, qml, 44, 12));
    auto* chart = scene.root->findChild<ChartView*>(QStringLiteral("chart"));
    QVERIFY(chart != nullptr);
    const QVariantList entries = chart->legendEntries();
    QCOMPARE(entries.size(), 3);
    QCOMPARE(entries[0].toMap().value(QStringLiteral("name")).toString(), QStringLiteral("API"));
    QCOMPARE(entries[1].toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Worker"));
    QCOMPARE(entries[2].toMap().value(QStringLiteral("name")).toString(), QStringLiteral("Budget"));
}

void TestCharts::heatmapHalfBlockFullBlockAndPicking() {
    PaintedScene halfScene;
    const QByteArray halfQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        Heatmap {
            objectName: "hm"
            title: "Heat"
            renderMode: Heatmap.HalfBlock
            colorScale: Heatmap.Viridis
            showColorBar: true
            suffix: "ms"
            xLabels: ["C0", "C1", "C2", "C3"]
            yLabels: ["R0", "R1", "R2", "R3"]
            values: [
                [0, 25, 50, 100],
                [10, 35, 60, 90],
                [20, 45, 70, 80],
                [30, 55, 85, 95]
            ]
        }
    )QML";
    QVERIFY(loadAndPaint(halfScene, halfQml, 36, 10));
    const QString halfText = bufferText(halfScene.buffer);
    QVERIFY(halfText.contains(QStringLiteral("Heat")));
    QVERIFY(halfText.contains(QStringLiteral("\u2580"))); // ▀ half-block cells
    QVERIFY(halfText.contains(QStringLiteral("100")));    // colorbar max

    auto* hm = qobject_cast<Heatmap*>(halfScene.root.get());
    QVERIFY(hm != nullptr);
    hm->updateLayout();
    const QRect gr = hm->gridRect();
    QVERIFY(!gr.isEmpty());

    // Out-of-bounds pick returns invalid HeatmapHit.
    QVERIFY(!hm->pick(-1, -1).valid);
    QVERIFY(!hm->pick(gr.left() - 1, gr.top()).valid);

    // Pick inside grid returns valid cell metadata and enclosing cellRect.
    const HeatmapHit hit = hm->pick(gr.left(), gr.top());
    QVERIFY(hit.valid);
    QCOMPARE(hit.row, 0);
    QCOMPARE(hit.column, 0);
    QCOMPARE(hit.value, 0.0);
    QCOMPARE(hit.rowLabel, QStringLiteral("R0"));
    QCOMPARE(hit.columnLabel, QStringLiteral("C0"));
    QVERIFY(hit.cellRect.contains(gr.left(), gr.top()));

    // pickCell and formatValue work for deterministic keyboard / table inspection.
    const HeatmapHit cHit = hm->pickCell(2, 3);
    QVERIFY(cHit.valid);
    QCOMPARE(cHit.value, 80.0);
    QCOMPARE(cHit.rowLabel, QStringLiteral("R2"));
    QCOMPARE(cHit.columnLabel, QStringLiteral("C3"));
    QVERIFY(gr.contains(cHit.cellRect));
    QCOMPARE(hm->formatValue(80.0), QStringLiteral("80ms"));
    QVERIFY(!hm->pickCell(9, 0).valid);

    // Mutating a cell increments gridRevision on next layout so stationary QML pick() bindings
    // refresh.
    const int revBefore = hm->gridRevision();
    hm->setCell(0, 0, 42.0);
    hm->updateLayout();
    QVERIFY(hm->gridRevision() > revBefore);
    QCOMPARE(hm->pickCell(0, 0).value, 42.0);

    // FullBlock mode with contrasted values.
    PaintedScene fullScene;
    const QByteArray fullQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        Heatmap {
            renderMode: Heatmap.FullBlock
            showValues: true
            showColorBar: false
            values: [
                [10, 90],
                [40, 70]
            ]
        }
    )QML";
    QVERIFY(loadAndPaint(fullScene, fullQml, 20, 6));
    const QString fullText = bufferText(fullScene.buffer);
    QVERIFY(fullText.contains(QStringLiteral("10")));
    QVERIFY(fullText.contains(QStringLiteral("90")));
}

void TestCharts::gaugeHorizontalAndVerticalMeters() {
    PaintedScene hScene;
    const QByteArray hQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        Gauge {
            thresholdMode: Gauge.Zoned
            showThresholdMarkers: true
            showScale: true
            targetValue: 75
            label: "TEMP"
            unit: "C"
            decimals: 1
            min: 0
            max: 100
            warningThreshold: 70
            dangerThreshold: 85
            value: 60
        }
    )QML";
    QVERIFY(loadAndPaint(hScene, hQml, 28, 3));
    const QString hText = bufferText(hScene.buffer);
    QVERIFY(hText.contains(QStringLiteral("TEMP")));
    QVERIFY(hText.contains(QStringLiteral("60.0C")));
    QVERIFY(hText.contains(QStringLiteral("\u2588"))); // █ filled bar
    QVERIFY(hText.contains(QStringLiteral("\u2502"))); // │ threshold marker
    QVERIFY(hText.contains(QStringLiteral("\u2503"))); // ┃ target bullet marker
    QVERIFY(hText.contains(QStringLiteral("100C")));   // scale max

    PaintedScene vScene;
    const QByteArray vQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        Gauge {
            orientation: Qt.Vertical
            thresholdMode: Gauge.Zoned
            showThresholdMarkers: true
            targetValue: 75
            label: "CPU"
            unit: "%"
            min: 0
            max: 100
            warningThreshold: 70
            dangerThreshold: 90
            value: 82
        }
    )QML";
    QVERIFY(loadAndPaint(vScene, vQml, 10, 8));
    const QString vText = bufferText(vScene.buffer);
    QVERIFY(vText.contains(QStringLiteral("CPU")));
    QVERIFY(vText.contains(QStringLiteral("82%")));
    QVERIFY(vText.contains(QStringLiteral("\u2588"))); // █ vertical meter fill
    QVERIFY(vText.contains(QStringLiteral("\u2501"))); // ━ vertical target marker
}

void TestCharts::noDirtyDuringPaint() {
    PaintedScene scene;
    const QByteArray qml = R"QML(
        import QmlTui
        import QmlTui.Charts

        Column {
            ChartView {
                id: c
                objectName: "c"
                width: 40
                height: 10
                LineSeries { values: [1, 3, 2, 5] }
            }
            Heatmap {
                id: h
                objectName: "h"
                width: 40
                height: 6
                values: [[1, 2], [3, 4]]
            }
            Gauge {
                id: g
                objectName: "g"
                width: 40
                height: 2
                label: "G"
                value: 50
            }
        }
    )QML";
    QVERIFY(loadAndPaint(scene, qml, 40, 18));
    auto* c = scene.root->findChild<ChartView*>(QStringLiteral("c"));
    auto* h = scene.root->findChild<Heatmap*>(QStringLiteral("h"));
    auto* g = scene.root->findChild<Gauge*>(QStringLiteral("g"));
    QVERIFY(c && h && g);

    const Item::DirtyFlags allDirty =
        Item::DirtyFlags(Item::DirtyFlag::SelfDirty) | Item::DirtyFlag::DescendantDirty |
        Item::DirtyFlag::LayoutDirty | Item::DirtyFlag::DescendantLayoutDirty;
    c->clearDirty(allDirty);
    h->clearDirty(allDirty);
    g->clearDirty(allDirty);

    scene.buffer.clear();
    c->paint(scene.buffer, 0, 0, ClipRect{0, 0, 40, 10});
    h->paint(scene.buffer, 0, 10, ClipRect{0, 10, 40, 6});
    g->paint(scene.buffer, 0, 16, ClipRect{0, 16, 40, 2});

    QCOMPARE(c->dirtyFlags(), Item::DirtyFlags{});
    QCOMPARE(h->dirtyFlags(), Item::DirtyFlags{});
    QCOMPARE(g->dirtyFlags(), Item::DirtyFlags{});
}

void TestCharts::timeSeriesIncrementalBoundsAndBatchOps() {
    TimeSeriesModel model;
    model.setCapacity(5);
    model.setAutoXStep(1.0);

    // Batch append without wraparound.
    model.appendValues({10.0, 50.0, 20.0, 40.0});
    QCOMPARE(model.count(), 4);
    QCOMPARE(model.minX(), 0.0);
    QCOMPARE(model.maxX(), 3.0);
    QCOMPARE(model.minY(), 10.0);
    QCOMPARE(model.maxY(), 50.0);
    QCOMPARE(model.latestX(), 3.0);
    QCOMPARE(model.latestY(), 40.0);
    QCOMPARE(model.at(1), QPointF(1.0, 50.0));
    QCOMPARE(model.lowerBoundX(1.5), 2);
    QVERIFY(!model.roleNames().values().contains(QByteArrayLiteral("index")));
    QVERIFY(model.roleNames().values().contains(QByteArrayLiteral("sampleIndex")));

    // Non-evicting append updates bounds in O(1).
    model.append(30.0);
    QCOMPARE(model.count(), 5);
    QCOMPARE(model.minY(), 10.0);
    QCOMPARE(model.maxY(), 50.0);

    // Evicting minimum (10.0) triggers accurate rescan -> new minY is 20.0.
    model.append(35.0);
    QCOMPARE(model.minX(), 1.0);
    QCOMPARE(model.maxX(), 5.0);
    QCOMPARE(model.minY(), 20.0);
    QCOMPARE(model.maxY(), 50.0);

    // Evicting maximum (50.0) triggers accurate rescan -> new maxY is 40.0.
    model.append(25.0);
    QCOMPARE(model.minX(), 2.0);
    QCOMPARE(model.maxX(), 6.0);
    QCOMPARE(model.minY(), 20.0);
    QCOMPARE(model.maxY(), 40.0);

    // Non-extremum eviction (20.0 is min; first push 15.0 then evict 20.0 -> min stays 15.0).
    model.replacePoints(
        {QPointF(0, 25), QPointF(1, 10), QPointF(2, 40), QPointF(3, 30), QPointF(4, 20)});
    QCOMPARE(model.minY(), 10.0);
    QCOMPARE(model.maxY(), 40.0);
    model.appendPoint(5.0, 35.0); // evicts 25 (non-extremum)
    QCOMPARE(model.minX(), 1.0);
    QCOMPARE(model.maxX(), 5.0);
    QCOMPARE(model.minY(), 10.0);
    QCOMPARE(model.maxY(), 40.0);
}

void TestCharts::granularitySignalsAndLegendModelStability() {
    PaintedScene scene;
    const QByteArray qml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            id: chart
            objectName: "chart"
            BarSeries {
                id: bars
                objectName: "bars"
                BarSet { id: sA; objectName: "sA"; label: "A"; values: [10, 20, 30] }
                BarSet { id: sB; objectName: "sB"; label: "B"; values: [15, 25, 35] }
            }
            LineSeries {
                id: line
                objectName: "line"
                name: "Trend"
                values: [20, 30, 25]
            }
        }
    )QML";
    QVERIFY(loadAndPaint(scene, qml, 48, 12));
    auto* chart = qobject_cast<ChartView*>(scene.root.get());
    auto* bars = chart->findChild<BarSeries*>(QStringLiteral("bars"));
    auto* sA = chart->findChild<BarSet*>(QStringLiteral("sA"));
    auto* line = chart->findChild<AbstractSeries*>(QStringLiteral("line"));
    QVERIFY(chart && bars && sA && line);

    // BarSeries.count reflects categoryCount when using BarSets.
    QCOMPARE(bars->count(), 3);
    QCOMPARE(sA->count(), 3);

    // Updating BarSet values must NOT fire ChartView::legendChanged().
    QSignalSpy legendSpy(chart, &ChartView::legendChanged);
    QSignalSpy modelResetSpy(chart->legendModel(), &QAbstractItemModel::modelReset);
    QSignalSpy modelDataChangedSpy(chart->legendModel(), &QAbstractItemModel::dataChanged);
    sA->setNumericValues({12.0, 24.0, 36.0});
    QCOMPARE(legendSpy.count(), 0);
    QCOMPARE(modelResetSpy.count(), 0);

    // Toggling visibility updates legendModel in-place via dataChanged, NOT modelReset.
    sA->setVisible(false);
    QCOMPARE(legendSpy.count(), 1);
    QCOMPARE(modelResetSpy.count(), 0);
    QCOMPARE(modelDataChangedSpy.count(), 1);
    QCOMPARE(chart->legendModel()->rowCount(), 3);
    sA->setVisible(true);

    // Default palette color of LineSeries after 2 BarSets must match legendEntries()!
    const QVariantList entries = chart->legendEntries();
    QCOMPARE(entries.size(), 3);
    const Color legendLineColor = entries[2].toMap().value(QStringLiteral("color")).value<Color>();
    QCOMPARE(legendLineColor.ansiIndex(), 3); // 3rd color in ANSI cycle (yellow)
    scene.buffer.clear();
    chart->paint(scene.buffer, 0, 0, ClipRect{0, 0, 48, 12});
    bool foundMatchingBraille = false;
    for (int y = 0; y < scene.buffer.height(); ++y) {
        for (int x = 0; x < scene.buffer.width(); ++x) {
            const Cell& cell = scene.buffer.cellAt(x, y);
            const QString ch = QString::fromUtf8(cell.character().data(), cell.character().size());
            if (containsBraille(ch) && cell.fgColor == legendLineColor.argb32()) {
                foundMatchingBraille = true;
            }
        }
    }
    QVERIFY(foundMatchingBraille);
}

void TestCharts::axisErgonomicsTitlesAndReferenceLineRange() {
    PaintedScene scene;
    const QByteArray qml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            id: chart
            title: "Scope"
            valueAxisY.min: 0
            valueAxisY.suffix: "ms"
            valueAxisY.title: "LAT"
            axisYRight: ValueAxis {
                id: rAxis
                title: "RPM"
                min: 0
                max: 2000
                suffix: "r"
            }

            ReferenceLine {
                value: 120
                label: "SLA"
                includeInRange: true
            }

            LineSeries {
                id: s1
                objectName: "s1"
                name: "p95"
                values: [10, 20, 30]
            }
            LineSeries {
                id: s2
                objectName: "s2"
                name: "Spd"
                axisY: rAxis
                values: [500, 1000, 1500]
            }
        }
    )QML";
    QVERIFY(loadAndPaint(scene, qml, 56, 14));
    auto* chart = qobject_cast<ChartView*>(scene.root.get());
    QVERIFY(chart != nullptr);
    const QString text = bufferText(scene.buffer);
    QVERIFY(text.contains(QStringLiteral("LAT")));
    QVERIFY(text.contains(QStringLiteral("RPM")));
    QVERIFY(text.contains(QStringLiteral("SLA")));
    QVERIFY(chart->valueAxisY()->effectiveMax() >= 120.0);

    // NaN unpins only min without disturbing max.
    chart->valueAxisY()->setMax(200.0);
    chart->valueAxisY()->setMin(std::numeric_limits<double>::quiet_NaN());
    QVERIFY(!chart->valueAxisY()->hasExplicitMin());
    QVERIFY(chart->valueAxisY()->hasExplicitMax());

    // autoRange: true when already true must NOT wipe explicit min.
    chart->valueAxisY()->setMin(5.0);
    chart->valueAxisY()->setAutoRange(true);
    QVERIFY(chart->valueAxisY()->hasExplicitMin());

    // Coordinate conversion helpers work cleanly.
    const QPoint p = chart->mapToPlot(1.0, 60.0);
    QVERIFY(chart->plotRect().contains(p));
    const QPointF back = chart->mapToData(p.x(), p.y());
    QVERIFY(std::abs(back.x() - 1.0) < 0.25);

    // Data growth marks LayoutDirty and updates plotRect when Y label width grows.
    const QRect beforeRect = chart->plotRect();
    auto* s1 = chart->findChild<AbstractSeries*>(QStringLiteral("s1"));
    chart->valueAxisY()->resetRange();
    s1->setNumericValues({1000.0, 5000.0, 9999.0});
    QVERIFY(chart->dirtyFlags().testFlag(Item::DirtyFlag::LayoutDirty));
    chart->updateLayout();
    QVERIFY(chart->plotRect().x() >= beforeRect.x());
}

void TestCharts::clippingDecimationAndNegativeBars() {
    // Extreme off-screen / zoomed values must clip in O(1) without hanging or UB.
    PaintedScene clipScene;
    const QByteArray clipQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            cellColorMode: ChartView.Average
            axisX: ValueAxis { min: 0; max: 10 }
            axisY: ValueAxis { min: 0; max: 100 }
            AreaSeries {
                color: "ansi:cyan"
                points: [
                    { x: -1e9, y: -1e9 },
                    { x: 2, y: 20 },
                    { x: 5, y: 80 },
                    { x: 1e9, y: 1e9 }
                ]
            }
            LineSeries {
                id: dense
                objectName: "dense"
                color: "ansi:red"
            }
        }
    )QML";
    QVERIFY(loadAndPaint(clipScene, clipQml, 60, 16));
    auto* chart = qobject_cast<ChartView*>(clipScene.root.get());
    auto* dense = chart->findChild<AbstractSeries*>(QStringLiteral("dense"));
    QList<QPointF> many;
    many.reserve(20000);
    for (int i = 0; i < 20000; ++i) {
        const double x = static_cast<double>(i) * 0.001;
        many.append(QPointF(x, 50.0 + 30.0 * std::sin(x * 3.0)));
    }
    dense->setPointList(many);
    QElapsedTimer timer;
    timer.start();
    clipScene.buffer.clear();
    chart->updateLayout();
    chart->paint(clipScene.buffer, 0, 0, ClipRect{0, 0, 60, 16});
    QVERIFY2(timer.elapsed() < 200,
             qPrintable(QStringLiteral("Paint took %1 ms").arg(timer.elapsed())));
    QVERIFY(containsBraille(bufferText(clipScene.buffer)));

    // Negative stacked bars must render below zero as well as above.
    PaintedScene negScene;
    const QByteArray negQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        ChartView {
            axisX: CategoryAxis { categories: ["A", "B"] }
            BarSeries {
                mode: BarSeries.Stacked
                BarSet { label: "Pos"; color: "ansi:green"; values: [30, 10] }
                BarSet { label: "Neg"; color: "ansi:red"; values: [-20, -40] }
            }
        }
    )QML";
    QVERIFY(loadAndPaint(negScene, negQml, 40, 12));
    bool foundRedBlock = false;
    const uint32_t redArgb = Color::fromAnsiIndex(1).argb32();
    for (int y = 0; y < negScene.buffer.height(); ++y) {
        for (int x = 0; x < negScene.buffer.width(); ++x) {
            const Cell& cell = negScene.buffer.cellAt(x, y);
            if (cell.fgColor == redArgb && !cell.character().isEmpty() && cell.character() != " ") {
                foundRedBlock = true;
            }
        }
    }
    QVERIFY(foundRedBlock);
}

void TestCharts::chartViewAndHeatmapStayStatelessNoFocusNoMotion() {
    Terminal term;
    ChartView chart;
    Heatmap hm;
    chart.setParentItem(&term);
    hm.setParentItem(&term);

    QCOMPARE(chart.focusPolicy(), Qt::NoFocus);
    QCOMPARE(hm.focusPolicy(), Qt::NoFocus);
    QVERIFY(!term.hasMouseMotionRequests());

    chart.setParentItem(nullptr);
    hm.setParentItem(nullptr);
}

void TestCharts::heatmapModelPickingAndLazyValues() {
    class MiniTableModel : public QAbstractTableModel {
    public:
        int rowCount(const QModelIndex& parent = QModelIndex()) const override {
            return parent.isValid() ? 0 : 2;
        }
        int columnCount(const QModelIndex& parent = QModelIndex()) const override {
            return parent.isValid() ? 0 : 3;
        }
        QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
            if (!index.isValid() || role != Qt::DisplayRole) {
                return {};
            }
            return static_cast<double>(index.row() * 10 + index.column() * 25);
        }
    };

    MiniTableModel tableModel;
    Heatmap hm;
    hm.setWidth(30);
    hm.setHeight(8);
    hm.setModel(&tableModel);
    hm.updateLayout();
    QCOMPARE(hm.rows(), 2);
    QCOMPARE(hm.columns(), 3);
    QCOMPARE(hm.effectiveMin(), 0.0);
    QCOMPARE(hm.effectiveMax(), 60.0);

    // pickCell and pick() agree on every cell center even without labels or title.
    const HeatmapHit c12 = hm.pickCell(1, 2);
    QVERIFY(c12.valid);
    QCOMPARE(c12.value, 60.0);
    QCOMPARE(c12.rowLabel, QStringLiteral("1"));
    QCOMPARE(c12.columnLabel, QStringLiteral("2"));
    const HeatmapHit picked = hm.pick(c12.cellRect.center().x(), c12.cellRect.center().y());
    QVERIFY(picked.valid);
    QCOMPARE(picked.column, 2);

    // setCell invalidates raw values() lazily so values() is never stale.
    hm.setCell(0, 0, 99.0);
    QCOMPARE(hm.values().first().toDouble(), 99.0);
    QCOMPARE(hm.pickCell(0, 0).value, 99.0);
}

void TestCharts::gaugeCompactInvertedAndVerticalScale() {
    // 1-row compact horizontal gauge preserves label and value inline.
    PaintedScene compactScene;
    const QByteArray compactQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        Gauge {
            label: "BAT"
            unit: "%"
            valueFormat: "%.0f"
            min: 0
            max: 100
            invertThresholds: true
            warningThreshold: 30
            dangerThreshold: 15
            value: 10
        }
    )QML";
    QVERIFY(loadAndPaint(compactScene, compactQml, 28, 1));
    const QString compactText = bufferText(compactScene.buffer);
    QVERIFY(compactText.contains(QStringLiteral("BAT")));
    QVERIFY(compactText.contains(QStringLiteral("10%")));

    // Inverted low-threshold alarm uses dangerColor (ansi:red) at value=10.
    bool hasDangerCell = false;
    const uint32_t redArgb = Color::fromAnsiIndex(1).argb32();
    for (int x = 0; x < compactScene.buffer.width(); ++x) {
        if (compactScene.buffer.cellAt(x, 0).fgColor == redArgb) {
            hasDangerCell = true;
            break;
        }
    }
    QVERIFY(hasDangerCell);

    // Vertical gauge renders scale labels when showScale is enabled.
    PaintedScene vScaleScene;
    const QByteArray vScaleQml = R"QML(
        import QmlTui
        import QmlTui.Charts

        Gauge {
            orientation: Qt.Vertical
            showScale: true
            label: "PSI"
            min: 0
            max: 100
            value: 55
        }
    )QML";
    QVERIFY(loadAndPaint(vScaleScene, vScaleQml, 12, 8));
    const QString vText = bufferText(vScaleScene.buffer);
    QVERIFY(vText.contains(QStringLiteral("100")));
    QVERIFY(vText.contains(QStringLiteral("0")));
}

QTEST_GUILESS_MAIN(TestCharts)
#include "tst_charts.moc"

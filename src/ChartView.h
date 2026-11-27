#pragma once

#include "AbstractSeries.h"
#include "BarSeries.h"
#include "ChartAxis.h"
#include "ChartHelpers.h"
#include "ReferenceLine.h"

#include <QmlTui/Core/Items/Item.h>
#include <QmlTui/Core/Primitives/Color.h>
#include <QAbstractListModel>
#include <QList>
#include <QMetaType>
#include <QPoint>
#include <QPointF>
#include <QPointer>
#include <QQmlParserStatus>
#include <QRect>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include <cstdint>
#include <vector>

namespace qmltui::charts {

namespace detail {
class ChartLegendModel;
}

// Value type returned by ChartView::pick() and ChartView::pickIndex() so user
// QML can compose custom crosshairs, markers, and readouts with zero boxing.
struct ChartHit {
    Q_GADGET
    QML_VALUE_TYPE(chartHit)

    Q_PROPERTY(bool valid MEMBER valid CONSTANT)
    Q_PROPERTY(qmltui::charts::AbstractSeries* series MEMBER series CONSTANT)
    Q_PROPERTY(QString seriesName MEMBER seriesName CONSTANT)
    Q_PROPERTY(int index MEMBER index CONSTANT)
    Q_PROPERTY(double x MEMBER x CONSTANT)
    Q_PROPERTY(double y MEMBER y CONSTANT)
    Q_PROPERTY(int cellX MEMBER cellX CONSTANT)
    Q_PROPERTY(int cellY MEMBER cellY CONSTANT)
    Q_PROPERTY(qmltui::Color color MEMBER color CONSTANT)
    Q_PROPERTY(bool isNearestX MEMBER isNearestX CONSTANT)

public:
    bool valid = false;
    AbstractSeries* series = nullptr;
    QString seriesName;
    int index = -1;
    double x = 0.0;
    double y = 0.0;
    int cellX = -1;
    int cellY = -1;
    Color color = Color::Default;
    bool isNearestX = true;

    friend bool operator==(const ChartHit& a, const ChartHit& b) noexcept {
        return a.valid == b.valid && a.series == b.series && a.seriesName == b.seriesName &&
               a.index == b.index && a.x == b.x && a.y == b.y && a.cellX == b.cellX &&
               a.cellY == b.cellY && a.color == b.color && a.isNearestX == b.isNearestX;
    }
    friend bool operator!=(const ChartHit& a, const ChartHit& b) noexcept { return !(a == b); }
};

// Retained-mode Cartesian chart container supporting Braille (2x4), HalfBlock (1x2),
// and 1/8-cell sub-block BarSeries rendering, pre-created default auto-ranging
// ValueAxis instances, dual Y-axes (axisYRight), ReferenceLine annotations, and
// stateless coordinate/picking primitives for composable user-built crosshairs.
class ChartView : public Item, public QQmlParserStatus {
    Q_OBJECT
    QML_ELEMENT
    Q_INTERFACES(QQmlParserStatus)

    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(
        qmltui::Color titleColor READ titleColor WRITE setTitleColor NOTIFY titleColorChanged)
    Q_PROPERTY(qmltui::Color backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY
                   backgroundColorChanged)

    Q_PROPERTY(qmltui::charts::ChartAxis* axisX READ axisX WRITE setAxisX NOTIFY axisXChanged)
    Q_PROPERTY(qmltui::charts::ChartAxis* axisY READ axisY WRITE setAxisY NOTIFY axisYChanged)
    // Typed ValueAxis convenience accessors for configuring default numeric axes in-place.
    Q_PROPERTY(qmltui::charts::ValueAxis* valueAxisX READ valueAxisX NOTIFY axisXChanged)
    Q_PROPERTY(qmltui::charts::ValueAxis* valueAxisY READ valueAxisY NOTIFY axisYChanged)
    Q_PROPERTY(qmltui::charts::ValueAxis* axisYRight READ axisYRight WRITE setAxisYRight NOTIFY
                   axisYRightChanged)

    Q_PROPERTY(
        QList<qmltui::charts::AbstractSeries*> seriesList READ seriesList NOTIFY seriesListChanged)
    Q_PROPERTY(QVariantList legendEntries READ legendEntries NOTIFY legendChanged)
    Q_PROPERTY(QAbstractItemModel* legendModel READ legendModel CONSTANT)
    Q_PROPERTY(QRect plotRect READ plotRect NOTIFY plotRectChanged)
    // Monotonic revision bumped when data, axes, or geometry change so QML
    // pick() bindings stay live while the pointer is stationary.
    Q_PROPERTY(int plotRevision READ plotRevision NOTIFY plotRevisionChanged)

    Q_PROPERTY(RenderMode renderMode READ renderMode WRITE setRenderMode NOTIFY renderModeChanged)
    Q_PROPERTY(CellColorMode cellColorMode READ cellColorMode WRITE setCellColorMode NOTIFY
                   cellColorModeChanged)
    Q_PROPERTY(GridStyle gridStyle READ gridStyle WRITE setGridStyle NOTIFY gridStyleChanged)

public:
    enum class RenderMode : uint8_t { Braille, HalfBlock };
    Q_ENUM(RenderMode)

    enum class CellColorMode : uint8_t { LastDot, Average };
    Q_ENUM(CellColorMode)

    enum class GridStyle : uint8_t { NoGrid, Dots, Lines };
    Q_ENUM(GridStyle)

    enum class SnapMode : uint8_t { SnapAuto, NearestX, NearestPoint };
    Q_ENUM(SnapMode)

    explicit ChartView(QObject* parent = nullptr);
    ~ChartView() override = default;

    QString title() const { return m_title; }
    void setTitle(const QString& title);

    Color titleColor() const { return m_titleColor; }
    void setTitleColor(Color color);

    Color backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(Color color);

    ChartAxis* axisX() const { return m_axisX.data(); }
    void setAxisX(ChartAxis* axis);

    ChartAxis* axisY() const { return m_axisY.data(); }
    void setAxisY(ChartAxis* axis);

    ValueAxis* valueAxisX() const { return qobject_cast<ValueAxis*>(m_axisX.data()); }
    ValueAxis* valueAxisY() const { return qobject_cast<ValueAxis*>(m_axisY.data()); }

    ValueAxis* axisYRight() const { return m_axisYRight.data(); }
    void setAxisYRight(ValueAxis* axis);

    QList<AbstractSeries*> seriesList() const;
    QVariantList legendEntries() const;
    QAbstractItemModel* legendModel() const;
    QRect plotRect() const { return m_publishedPlotRect; }
    int plotRevision() const { return m_plotRevision; }

    Q_INVOKABLE void addSeries(AbstractSeries* series);
    Q_INVOKABLE void removeSeries(AbstractSeries* series);
    Q_INVOKABLE void addReferenceLine(ReferenceLine* line);
    Q_INVOKABLE void removeReferenceLine(ReferenceLine* line);
    Q_INVOKABLE QPointF mapToData(int cellX, int cellY, ValueAxis* yAxis = nullptr) const;
    Q_INVOKABLE QPoint mapToPlot(double x, double y, ValueAxis* yAxis = nullptr) const;
    Q_INVOKABLE qmltui::charts::ChartHit
    pick(int cellX, int cellY,
         qmltui::charts::ChartView::SnapMode snapMode = SnapMode::SnapAuto) const;
    Q_INVOKABLE qmltui::charts::ChartHit
    pickIndex(int index, qmltui::charts::AbstractSeries* series = nullptr) const;

    RenderMode renderMode() const { return m_renderMode; }
    void setRenderMode(RenderMode mode);

    CellColorMode cellColorMode() const { return m_cellColorMode; }
    void setCellColorMode(CellColorMode mode);

    GridStyle gridStyle() const { return m_gridStyle; }
    void setGridStyle(GridStyle style);

    void classBegin() override {}
    void componentComplete() override;

    void updateLayout() override;
    void paint(TextGridBuffer& buffer, int absX, int absY,
               const ClipRect& clipRect = ClipRect()) const override;

signals:
    void titleChanged();
    void titleColorChanged();
    void backgroundColorChanged();
    void axisXChanged();
    void axisYChanged();
    void axisYRightChanged();
    void seriesListChanged();
    void legendChanged();
    void plotRectChanged();
    void plotRevisionChanged();
    void renderModeChanged();
    void cellColorModeChanged();
    void gridStyleChanged();

protected:
    void childEvent(QChildEvent* event) override;

private:
    struct CellAccumulator {
        uint32_t r = 0;
        uint32_t g = 0;
        uint32_t b = 0;
        uint32_t count = 0;
    };

    struct CachedAxisLabel {
        int pos = 0; // cellY for vertical axes, tickX for horizontal axes
        int drawX = 0;
        QString text;
    };

    struct CachedRefLineLabel {
        QString tag;
        int width = 0;
    };

    struct ComputedLayout {
        int width = 0;
        int height = 0;
        QRect plotRect;
        bool hasTopRow = false;
        QString elidedTitle;
        int titleX = 0;
        QString elidedLeftYTitle;
        int leftYTitleX = 0;
        QString elidedRightYTitle;
        int rightYTitleX = 0;
        QString elidedXTitle;
        int xTitleX = 0;

        bool horizontalBars = false;
        bool xIsCategory = false;
        bool yIsCategory = false;
        int xCategoryCount = 0;
        int yCategoryCount = 0;
        bool showLeftY = false;
        bool showLeftLabels = false;
        bool showLeftSpine = false;
        int leftLabelWidth = 0;
        bool showRightY = false;
        bool showRightLabels = false;
        bool showRightSpine = false;
        int rightLabelWidth = 0;
        bool showBottomX = false;
        bool showBottomLabels = false;
        bool showBottomSpine = false;
        bool showBottomTitle = false;
        detail::AxisTicks xTicks;
        detail::AxisTicks yTicks;
        detail::AxisTicks yRightTicks;

        std::vector<int> seriesColorBase;
        std::vector<CachedAxisLabel> leftLabels;
        std::vector<CachedAxisLabel> rightLabels;
        std::vector<CachedAxisLabel> bottomLabels;
        std::vector<CachedRefLineLabel> refLineLabels;
    };

    void syncChildren(bool emitSignals = true);
    void registerChildObject(QObject* child, bool emitSignals = true);
    void unregisterChildObject(QObject* child);
    void connectAxis(ChartAxis* axis, bool isDefault);
    void disconnectAxis(ChartAxis* axis);
    void invalidateComputed();
    void ensureComputed(int w, int h) const;
    void notifyLegendUpdated();
    void syncLegendModel() const;

    SnapMode resolveSnapMode(SnapMode requested, const ComputedLayout& layout) const;
    Color resolvedColorForSeries(const AbstractSeries* series, const ComputedLayout& layout) const;

    void paintGrid(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                   const ComputedLayout& layout) const;
    void paintAxes(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                   const ComputedLayout& layout) const;
    void paintBarSeries(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                        const ComputedLayout& layout) const;
    void paintSubpixelSeries(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                             const ComputedLayout& layout) const;
    void paintGlyphScatters(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                            const ComputedLayout& layout) const;
    void paintReferenceLines(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                             const ComputedLayout& layout, bool behindData) const;

    void ensureScratchCapacity(int plotW, int plotH) const;
    void plotSubpixel(int px, int py, int plotW, int plotH, uint32_t argb, bool dim) const;
    void drawSubpixelLine(int x0, int y0, int x1, int y1, int plotW, int plotH, uint32_t argb,
                          bool dim, const uint32_t* gradLut, int lutSize, bool lutHorizontal) const;

    QString m_title;
    Color m_titleColor = Color::Default;
    Color m_backgroundColor = Color::Transparent;

    ValueAxis* m_defaultAxisX = nullptr;
    ValueAxis* m_defaultAxisY = nullptr;
    QPointer<ChartAxis> m_axisX;
    QPointer<ChartAxis> m_axisY;
    QPointer<ValueAxis> m_axisYRight;

    QList<QPointer<AbstractSeries>> m_series;
    QList<QPointer<ReferenceLine>> m_referenceLines;
    QRect m_publishedPlotRect;
    int m_plotRevision = 0;
    detail::ChartLegendModel* m_legendModel = nullptr;

    RenderMode m_renderMode = RenderMode::Braille;
    CellColorMode m_cellColorMode = CellColorMode::LastDot;
    GridStyle m_gridStyle = GridStyle::Dots;

    mutable bool m_layoutDirty = true;
    bool m_childrenDirty = false;
    mutable ComputedLayout m_layout;

    // Reusable const-paint scratch buffers (zero per-frame heap churn).
    mutable std::vector<uint8_t> m_brailleBits;
    mutable std::vector<uint32_t> m_brailleColors;
    mutable std::vector<uint8_t> m_brailleDim;
    mutable std::vector<CellAccumulator> m_brailleAccum;
    mutable std::vector<uint8_t> m_halfSet;
    mutable std::vector<uint32_t> m_halfColors;
    mutable std::vector<uint8_t> m_halfDim;
    mutable std::vector<uint32_t> m_gradLut;
};

} // namespace qmltui::charts

Q_DECLARE_METATYPE(qmltui::charts::ChartHit)

#pragma once

#include <QmlTui/Core/Items/Gradient.h>
#include <QmlTui/Core/Items/Item.h>
#include <QmlTui/Core/Primitives/Color.h>
#include <QAbstractItemModel>
#include <QList>
#include <QMetaType>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace qmltui::charts {

// Value type returned by Heatmap::pick() and Heatmap::pickCell() so user QML
// can compose custom hover readouts, highlights, and keyboard navigation.
struct HeatmapHit {
    Q_GADGET
    QML_VALUE_TYPE(heatmapHit)

    Q_PROPERTY(bool valid MEMBER valid CONSTANT)
    Q_PROPERTY(int row MEMBER row CONSTANT)
    Q_PROPERTY(int column MEMBER column CONSTANT)
    Q_PROPERTY(double value MEMBER value CONSTANT)
    Q_PROPERTY(QString rowLabel MEMBER rowLabel CONSTANT)
    Q_PROPERTY(QString columnLabel MEMBER columnLabel CONSTANT)
    Q_PROPERTY(QRect cellRect MEMBER cellRect CONSTANT)

public:
    bool valid = false;
    int row = -1;
    int column = -1;
    double value = std::numeric_limits<double>::quiet_NaN();
    QString rowLabel;
    QString columnLabel;
    QRect cellRect;

    friend bool operator==(const HeatmapHit& a, const HeatmapHit& b) noexcept {
        return a.valid == b.valid && a.row == b.row && a.column == b.column &&
               ((std::isnan(a.value) && std::isnan(b.value)) || a.value == b.value) &&
               a.rowLabel == b.rowLabel && a.columnLabel == b.columnLabel &&
               a.cellRect == b.cellRect;
    }
    friend bool operator!=(const HeatmapHit& a, const HeatmapHit& b) noexcept { return !(a == b); }
};

// 2D numeric matrix heatmap supporting HalfBlock (2 matrix rows per terminal
// row using upper-half fg/bg truecolor) and FullBlock (with optional luminance-
// contrasted cell value labels), perceptual color ramps, custom Gradient,
// colorbar legend, QAbstractItemModel / typed flat-array input, and stateless
// cell picking primitives for composable user-built inspection.
class Heatmap : public Item {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(
        qmltui::Color titleColor READ titleColor WRITE setTitleColor NOTIFY titleColorChanged)
    Q_PROPERTY(
        qmltui::Color labelColor READ labelColor WRITE setLabelColor NOTIFY labelColorChanged)
    Q_PROPERTY(qmltui::Color backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY
                   backgroundColorChanged)

    Q_PROPERTY(int rows READ rows WRITE setRows NOTIFY rowsChanged)
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged)
    // Accepts either a 2D nested array [[r0c0, ...], ...] or a flat 1D array of rows * columns.
    Q_PROPERTY(QVariantList values READ values WRITE setValues NOTIFY valuesChanged)
    // Optional QAbstractItemModel (e.g. QAbstractTableModel) data source.
    Q_PROPERTY(QAbstractItemModel* model READ model WRITE setModel NOTIFY modelChanged)

    Q_PROPERTY(double min READ min WRITE setMin NOTIFY minChanged)
    Q_PROPERTY(double max READ max WRITE setMax NOTIFY maxChanged)
    Q_PROPERTY(double effectiveMin READ effectiveMin NOTIFY effectiveRangeChanged)
    Q_PROPERTY(double effectiveMax READ effectiveMax NOTIFY effectiveRangeChanged)
    Q_PROPERTY(bool autoRange READ autoRange WRITE setAutoRange NOTIFY autoRangeChanged)

    Q_PROPERTY(RenderMode renderMode READ renderMode WRITE setRenderMode NOTIFY renderModeChanged)
    Q_PROPERTY(ColorScale colorScale READ colorScale WRITE setColorScale NOTIFY colorScaleChanged)
    Q_PROPERTY(qmltui::Gradient* gradient READ gradient WRITE setGradient NOTIFY gradientChanged)

    Q_PROPERTY(QStringList xLabels READ xLabels WRITE setXLabels NOTIFY xLabelsChanged)
    Q_PROPERTY(QStringList yLabels READ yLabels WRITE setYLabels NOTIFY yLabelsChanged)
    Q_PROPERTY(bool showColorBar READ showColorBar WRITE setShowColorBar NOTIFY showColorBarChanged)
    Q_PROPERTY(bool showValues READ showValues WRITE setShowValues NOTIFY showValuesChanged)
    Q_PROPERTY(QString valueFormat READ valueFormat WRITE setValueFormat NOTIFY valueFormatChanged)
    Q_PROPERTY(QString suffix READ suffix WRITE setSuffix NOTIFY suffixChanged)

    Q_PROPERTY(QRect gridRect READ gridRect NOTIFY gridRectChanged)
    // Monotonic revision bumped when data, bounds, or layout change so QML
    // pick() bindings stay live while the pointer is stationary.
    Q_PROPERTY(int gridRevision READ gridRevision NOTIFY gridRevisionChanged)

public:
    enum class RenderMode : uint8_t { HalfBlock, FullBlock };
    Q_ENUM(RenderMode)

    enum class ColorScale : uint8_t { Viridis, Plasma, Inferno, Thermal, Monochrome };
    Q_ENUM(ColorScale)

    explicit Heatmap(QObject* parent = nullptr);
    ~Heatmap() override = default;

    QString title() const { return m_title; }
    void setTitle(const QString& title);

    Color titleColor() const { return m_titleColor; }
    void setTitleColor(Color color);

    Color labelColor() const { return m_labelColor; }
    void setLabelColor(Color color);

    Color backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(Color color);

    int rows() const { return m_rows; }
    void setRows(int rows);

    int columns() const { return m_columns; }
    void setColumns(int columns);

    QVariantList values() const;
    void setValues(const QVariantList& values);

    QAbstractItemModel* model() const { return m_model.data(); }
    void setModel(QAbstractItemModel* model);

    double min() const { return m_min; }
    void setMin(double min);

    double max() const { return m_max; }
    void setMax(double max);

    double effectiveMin() const { return m_publishedMin; }
    double effectiveMax() const { return m_publishedMax; }

    bool autoRange() const { return m_autoRange; }
    void setAutoRange(bool autoRange);

    RenderMode renderMode() const { return m_renderMode; }
    void setRenderMode(RenderMode mode);

    ColorScale colorScale() const { return m_colorScale; }
    void setColorScale(ColorScale scale);

    Gradient* gradient() const { return m_gradient.data(); }
    void setGradient(Gradient* gradient);

    QStringList xLabels() const { return m_xLabels; }
    void setXLabels(const QStringList& labels);

    QStringList yLabels() const { return m_yLabels; }
    void setYLabels(const QStringList& labels);

    bool showColorBar() const { return m_showColorBar; }
    void setShowColorBar(bool show);

    bool showValues() const { return m_showValues; }
    void setShowValues(bool show);

    QString valueFormat() const { return m_valueFormat; }
    void setValueFormat(const QString& format);

    QString suffix() const { return m_suffix; }
    void setSuffix(const QString& suffix);

    QRect gridRect() const { return m_publishedGridRect; }
    int gridRevision() const { return m_gridRevision; }

    Q_INVOKABLE void setCell(int row, int col, double value);
    Q_INVOKABLE void setMatrix(int rows, int cols, const QVariantList& flatValues);
    Q_INVOKABLE void setMatrixValues(int rows, int cols, const QList<double>& flatValues);
    Q_INVOKABLE void resetRange();
    Q_INVOKABLE qmltui::charts::HeatmapHit pick(int cellX, int cellY) const;
    Q_INVOKABLE qmltui::charts::HeatmapHit pickCell(int row, int column) const;
    Q_INVOKABLE QString formatValue(double value) const;

    void updateLayout() override;
    void paint(TextGridBuffer& buffer, int absX, int absY,
               const ClipRect& clipRect = ClipRect()) const override;

signals:
    void titleChanged();
    void titleColorChanged();
    void labelColorChanged();
    void backgroundColorChanged();
    void rowsChanged();
    void columnsChanged();
    void valuesChanged();
    void modelChanged();
    void minChanged();
    void maxChanged();
    void effectiveRangeChanged();
    void autoRangeChanged();
    void renderModeChanged();
    void colorScaleChanged();
    void gradientChanged();
    void xLabelsChanged();
    void yLabelsChanged();
    void showColorBarChanged();
    void showValuesChanged();
    void valueFormatChanged();
    void suffixChanged();
    void gridRectChanged();
    void gridRevisionChanged();
    void appearanceChanged();
    void dataChanged();

private:
    struct CachedLabel {
        int x = 0;
        int y = 0;
        QString text;
    };

    struct LayoutInfo {
        int width = 0;
        int height = 0;
        QRect gridRect;
        QRect colorBarRect;
        bool hasTitle = false;
        int leftLabelWidth = 0;
        bool hasXLabels = false;
        bool hasColorBar = false;
        double effMin = 0.0;
        double effMax = 1.0;
        QString elidedTitle;
        int titleX = 0;
        QString maxBarLabel;
        QString minBarLabel;
        std::vector<CachedLabel> yRenderedLabels;
        std::vector<CachedLabel> xRenderedLabels;
        std::vector<uint32_t> colorBarTop;
        std::vector<uint32_t> colorBarBot;
    };

    void invalidateLayout();
    void invalidateColors();
    void syncFromModel();
    void ensureBounds() const;
    void ensureLayout(int w, int h) const;
    void ensureColorCache(double effMin, double effMax) const;
    double valueAt(int row, int col) const;
    uint32_t colorForValue(double value, double effMin, double effMax) const;
    QRect computeCellRect(int row, int col, const LayoutInfo& layout) const;

    QString m_title;
    Color m_titleColor = Color::Default;
    Color m_labelColor = Color::Default;
    Color m_backgroundColor = Color::Transparent;

    int m_rows = 0;
    int m_columns = 0;
    mutable QVariantList m_rawValues;
    mutable bool m_rawValuesDirty = false;
    std::vector<double> m_matrix;
    QPointer<QAbstractItemModel> m_model;

    double m_min = 0.0;
    double m_max = 1.0;
    double m_publishedMin = 0.0;
    double m_publishedMax = 1.0;
    bool m_hasExplicitMin = false;
    bool m_hasExplicitMax = false;
    bool m_autoRange = true;

    RenderMode m_renderMode = RenderMode::HalfBlock;
    ColorScale m_colorScale = ColorScale::Viridis;
    QPointer<Gradient> m_gradient;

    QStringList m_xLabels;
    QStringList m_yLabels;
    bool m_showColorBar = true;
    bool m_showValues = false;
    QString m_valueFormat;
    QString m_suffix;

    QRect m_publishedGridRect;
    int m_gridRevision = 0;

    mutable bool m_boundsDirty = true;
    mutable bool m_hasFiniteData = false;
    mutable double m_dataMin = 0.0;
    mutable double m_dataMax = 1.0;

    mutable bool m_layoutDirty = true;
    mutable LayoutInfo m_layout;

    mutable bool m_colorsDirty = true;
    mutable double m_cachedColorMin = 0.0;
    mutable double m_cachedColorMax = 1.0;
    mutable std::vector<uint32_t> m_cellColors;
    mutable std::vector<uint32_t> m_cellContrastFg;
};

} // namespace qmltui::charts

Q_DECLARE_METATYPE(qmltui::charts::HeatmapHit)

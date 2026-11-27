#pragma once

#include "AbstractSeries.h"

#include <QList>
#include <QPointer>
#include <QQmlListProperty>
#include <vector>

namespace qmltui::charts {

// One named data set inside a BarSeries (matching Qt Charts/Graphs BarSet).
class BarSet : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString label READ label WRITE setLabel NOTIFY labelChanged)
    Q_PROPERTY(qmltui::Color color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(qmltui::Gradient* gradient READ gradient WRITE setGradient NOTIFY gradientChanged)
    Q_PROPERTY(QVariantList values READ values WRITE setValues NOTIFY valuesChanged)
    Q_PROPERTY(bool visible READ visible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    explicit BarSet(QObject* parent = nullptr);

    QString label() const { return m_label; }
    void setLabel(const QString& label);

    Color color() const { return m_color; }
    void setColor(Color color);

    Gradient* gradient() const { return m_gradient.data(); }
    void setGradient(Gradient* gradient);

    QVariantList values() const { return m_values; }
    void setValues(const QVariantList& values);

    Q_INVOKABLE void setNumericValues(const QList<double>& values);

    bool visible() const { return m_visible; }
    void setVisible(bool visible);

    int count() const noexcept { return static_cast<int>(m_numeric.size()); }
    const std::vector<double>& numericValues() const noexcept { return m_numeric; }

signals:
    void labelChanged();
    void colorChanged();
    void gradientChanged();
    void valuesChanged();
    void visibleChanged();
    void countChanged();

    void legendChanged();
    void appearanceChanged();
    void dataChanged();
    void changed();

private:
    QString m_label;
    Color m_color = Color::Default;
    QPointer<Gradient> m_gradient;
    QVariantList m_values;
    std::vector<double> m_numeric;
    bool m_visible = true;
};

// Grouped or stacked bar series rendered with 1/8-cell sub-block precision
// inside ChartView (supporting both vertical and horizontal layouts as well as
// combo charts with LineSeries, AreaSeries, and ReferenceLine).
class BarSeries : public AbstractSeries {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("DefaultProperty", "barSets")

    Q_PROPERTY(QQmlListProperty<qmltui::charts::BarSet> barSets READ barSets NOTIFY barSetsChanged)
    Q_PROPERTY(QList<qmltui::charts::BarSet*> barSetList READ barSetList NOTIFY barSetsChanged)
    Q_PROPERTY(
        Qt::Orientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)
    Q_PROPERTY(qmltui::charts::BarSeries::Mode mode READ mode WRITE setMode NOTIFY modeChanged)
    // Explicit bar thickness in cells; 0 auto-fits each bar to the category band.
    Q_PROPERTY(int barWidth READ barWidth WRITE setBarWidth NOTIFY barWidthChanged)
    Q_PROPERTY(int barSpacing READ barSpacing WRITE setBarSpacing NOTIFY barSpacingChanged)
    Q_PROPERTY(int groupSpacing READ groupSpacing WRITE setGroupSpacing NOTIFY groupSpacingChanged)
    Q_PROPERTY(bool showValues READ showValues WRITE setShowValues NOTIFY showValuesChanged)
    Q_PROPERTY(QString valueSuffix READ valueSuffix WRITE setValueSuffix NOTIFY valueSuffixChanged)
    Q_PROPERTY(QString valueFormat READ valueFormat WRITE setValueFormat NOTIFY valueFormatChanged)

public:
    enum class Mode : uint8_t { Grouped, Stacked };
    Q_ENUM(Mode)

    explicit BarSeries(QObject* parent = nullptr);

    Kind kind() const noexcept override { return Kind::Bar; }
    int count() const override { return categoryCount(); }

    QQmlListProperty<BarSet> barSets();
    QList<BarSet*> barSetList() const;
    const QList<QPointer<BarSet>>& rawBarSets() const noexcept { return m_sets; }

    Q_INVOKABLE void appendBarSet(BarSet* set);
    Q_INVOKABLE void clearBarSets();

    Qt::Orientation orientation() const { return m_orientation; }
    void setOrientation(Qt::Orientation orientation);

    Mode mode() const { return m_mode; }
    void setMode(Mode mode);

    int barWidth() const { return m_barWidth; }
    void setBarWidth(int width);

    int barSpacing() const { return m_barSpacing; }
    void setBarSpacing(int spacing);

    int groupSpacing() const { return m_groupSpacing; }
    void setGroupSpacing(int spacing);

    bool showValues() const { return m_showValues; }
    void setShowValues(bool show);

    QString valueSuffix() const { return m_valueSuffix; }
    void setValueSuffix(const QString& suffix);

    QString valueFormat() const { return m_valueFormat; }
    void setValueFormat(const QString& format);

    // Effective category count and value bounds across child BarSets (or inherited values).
    int categoryCount() const;
    bool valueRange(double& outMin, double& outMax) const;

signals:
    void barSetsChanged();
    void orientationChanged();
    void modeChanged();
    void barWidthChanged();
    void barSpacingChanged();
    void groupSpacingChanged();
    void showValuesChanged();
    void valueSuffixChanged();
    void valueFormatChanged();

private:
    static void appendBarSetProp(QQmlListProperty<BarSet>* list, BarSet* set);
    static qsizetype countBarSetsProp(QQmlListProperty<BarSet>* list);
    static BarSet* barSetAtProp(QQmlListProperty<BarSet>* list, qsizetype index);
    static void clearBarSetsProp(QQmlListProperty<BarSet>* list);

    QList<QPointer<BarSet>> m_sets;
    Qt::Orientation m_orientation = Qt::Vertical;
    Mode m_mode = Mode::Grouped;
    int m_barWidth = 0;
    int m_barSpacing = 1;
    int m_groupSpacing = 1;
    bool m_showValues = false;
    QString m_valueSuffix;
    QString m_valueFormat;
};

} // namespace qmltui::charts

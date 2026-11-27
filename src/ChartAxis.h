#pragma once

#include <QmlTui/Core/Primitives/Color.h>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

namespace qmltui::charts {

// Base axis configuration shared by ValueAxis and CategoryAxis.
class ChartAxis : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("ChartAxis is an abstract base; use ValueAxis or CategoryAxis.")

    Q_PROPERTY(QString title READ title WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(bool visible READ visible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(bool showLabels READ showLabels WRITE setShowLabels NOTIFY showLabelsChanged)
    Q_PROPERTY(bool showGrid READ showGrid WRITE setShowGrid NOTIFY showGridChanged)
    Q_PROPERTY(bool showAxisLine READ showAxisLine WRITE setShowAxisLine NOTIFY showAxisLineChanged)
    Q_PROPERTY(qmltui::Color color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(
        qmltui::Color labelColor READ labelColor WRITE setLabelColor NOTIFY labelColorChanged)
    Q_PROPERTY(qmltui::Color gridColor READ gridColor WRITE setGridColor NOTIFY gridColorChanged)
    Q_PROPERTY(bool dimGrid READ dimGrid WRITE setDimGrid NOTIFY dimGridChanged)

public:
    explicit ChartAxis(QObject* parent = nullptr);
    ~ChartAxis() override = default;

    QString title() const { return m_title; }
    void setTitle(const QString& title);

    bool visible() const { return m_visible; }
    void setVisible(bool visible);

    bool showLabels() const { return m_showLabels; }
    void setShowLabels(bool show);

    bool showGrid() const { return m_showGrid; }
    void setShowGrid(bool show);

    bool showAxisLine() const { return m_showAxisLine; }
    void setShowAxisLine(bool show);

    Color color() const { return m_color; }
    void setColor(Color color);

    Color labelColor() const { return m_labelColor; }
    void setLabelColor(Color color);

    Color gridColor() const { return m_gridColor; }
    void setGridColor(Color color);

    bool dimGrid() const { return m_dimGrid; }
    void setDimGrid(bool dim);

signals:
    void titleChanged();
    void visibleChanged();
    void showLabelsChanged();
    void showGridChanged();
    void showAxisLineChanged();
    void colorChanged();
    void labelColorChanged();
    void gridColorChanged();
    void dimGridChanged();
    void changed();

private:
    QString m_title;
    bool m_visible = true;
    bool m_showLabels = true;
    bool m_showGrid = true;
    bool m_showAxisLine = true;
    Color m_color = Color::Default;
    Color m_labelColor = Color::Default;
    Color m_gridColor = Color::Default;
    bool m_dimGrid = true;
};

// Numeric axis with optional nice-number ticks, partial explicit bounds
// (setting min pins min while max keeps auto-ranging; assigning NaN unpins a
// bound declaratively), and fixed-width streaming windows via windowSpan.
class ValueAxis : public ChartAxis {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(double min READ min WRITE setMin NOTIFY minChanged)
    Q_PROPERTY(double max READ max WRITE setMax NOTIFY maxChanged)
    Q_PROPERTY(double effectiveMin READ effectiveMin NOTIFY effectiveRangeChanged)
    Q_PROPERTY(double effectiveMax READ effectiveMax NOTIFY effectiveRangeChanged)
    Q_PROPERTY(bool autoRange READ autoRange WRITE setAutoRange NOTIFY autoRangeChanged)
    Q_PROPERTY(bool niceBounds READ niceBounds WRITE setNiceBounds NOTIFY niceBoundsChanged)
    // When > 0 and bounds are auto-ranged, displays a fixed-width scrolling window
    // [maxData - windowSpan, maxData] even during initial warmup.
    Q_PROPERTY(double windowSpan READ windowSpan WRITE setWindowSpan NOTIFY windowSpanChanged)
    Q_PROPERTY(int tickCount READ tickCount WRITE setTickCount NOTIFY tickCountChanged)
    Q_PROPERTY(QString labelFormat READ labelFormat WRITE setLabelFormat NOTIFY labelFormatChanged)
    Q_PROPERTY(QString suffix READ suffix WRITE setSuffix NOTIFY suffixChanged)
    // Explicit column budget for Y-axis tick labels; 0 measures automatically.
    Q_PROPERTY(int labelWidth READ labelWidth WRITE setLabelWidth NOTIFY labelWidthChanged)

public:
    explicit ValueAxis(QObject* parent = nullptr);

    double min() const { return m_min; }
    void setMin(double min);
    bool hasExplicitMin() const { return m_hasExplicitMin; }

    double max() const { return m_max; }
    void setMax(double max);
    bool hasExplicitMax() const { return m_hasExplicitMax; }

    double effectiveMin() const { return m_effectiveMin; }
    double effectiveMax() const { return m_effectiveMax; }
    void setEffectiveRange(double lo, double hi);

    bool autoRange() const { return m_autoRange; }
    void setAutoRange(bool autoRange);

    bool niceBounds() const { return m_niceBounds; }
    void setNiceBounds(bool nice);

    double windowSpan() const { return m_windowSpan; }
    void setWindowSpan(double span);

    int tickCount() const { return m_tickCount; }
    void setTickCount(int count);

    QString labelFormat() const { return m_labelFormat; }
    void setLabelFormat(const QString& format);

    QString suffix() const { return m_suffix; }
    void setSuffix(const QString& suffix);

    int labelWidth() const { return m_labelWidth; }
    void setLabelWidth(int width);

    // Restores full auto-ranging on both bounds.
    Q_INVOKABLE void resetRange();
    // Formats a numeric value using this axis's labelFormat and suffix.
    Q_INVOKABLE QString formatValue(double value) const;

signals:
    void minChanged();
    void maxChanged();
    void effectiveRangeChanged();
    void autoRangeChanged();
    void niceBoundsChanged();
    void windowSpanChanged();
    void tickCountChanged();
    void labelFormatChanged();
    void suffixChanged();
    void labelWidthChanged();

private:
    double m_min = 0.0;
    double m_max = 1.0;
    double m_effectiveMin = 0.0;
    double m_effectiveMax = 1.0;
    bool m_hasExplicitMin = false;
    bool m_hasExplicitMax = false;
    bool m_autoRange = true;
    bool m_niceBounds = true;
    double m_windowSpan = 0.0;
    int m_tickCount = 5;
    QString m_labelFormat;
    QString m_suffix;
    int m_labelWidth = 0;
};

// Discrete categorical axis for bar charts and grouped series.
class CategoryAxis : public ChartAxis {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QStringList categories READ categories WRITE setCategories NOTIFY categoriesChanged)
    // Maximum column width per category label; 0 elides automatically to fit.
    Q_PROPERTY(
        int maxLabelWidth READ maxLabelWidth WRITE setMaxLabelWidth NOTIFY maxLabelWidthChanged)

public:
    explicit CategoryAxis(QObject* parent = nullptr);

    QStringList categories() const { return m_categories; }
    void setCategories(const QStringList& categories);

    int maxLabelWidth() const { return m_maxLabelWidth; }
    void setMaxLabelWidth(int width);

    Q_INVOKABLE QString labelAt(int index) const;

signals:
    void categoriesChanged();
    void maxLabelWidthChanged();

private:
    QStringList m_categories;
    int m_maxLabelWidth = 0;
};

} // namespace qmltui::charts

#pragma once

#include "ChartAxis.h"

#include <QmlTui/Core/Primitives/Color.h>
#include <QObject>
#include <QPointer>
#include <QString>
#include <Qt>
#include <QtQml/qqmlregistration.h>

namespace qmltui::charts {

// Horizontal or vertical threshold/annotation line painted inside ChartView.
// Defaults to ChartView.axisY for horizontal lines and ChartView.axisX for
// vertical lines, or targets an explicit axis (such as axisYRight).
class ReferenceLine : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(
        Qt::Orientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(qmltui::charts::ValueAxis* axis READ axis WRITE setAxis NOTIFY axisChanged)
    Q_PROPERTY(QString label READ label WRITE setLabel NOTIFY labelChanged)
    Q_PROPERTY(qmltui::Color color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(bool dashed READ dashed WRITE setDashed NOTIFY dashedChanged)
    Q_PROPERTY(bool dim READ dim WRITE setDim NOTIFY dimChanged)
    Q_PROPERTY(bool visible READ visible WRITE setVisible NOTIFY visibleChanged)
    // When true, the target auto-ranging axis expands so this threshold stays visible.
    Q_PROPERTY(bool includeInRange READ includeInRange WRITE setIncludeInRange NOTIFY
                   includeInRangeChanged)
    // When true, painted behind series curves/bars (ideal for non-destructive crosshair guides).
    Q_PROPERTY(bool behindData READ behindData WRITE setBehindData NOTIFY behindDataChanged)

public:
    explicit ReferenceLine(QObject* parent = nullptr);

    Qt::Orientation orientation() const { return m_orientation; }
    void setOrientation(Qt::Orientation orientation);

    double value() const { return m_value; }
    void setValue(double value);

    ValueAxis* axis() const { return m_axis.data(); }
    void setAxis(ValueAxis* axis);

    QString label() const { return m_label; }
    void setLabel(const QString& label);

    Color color() const { return m_color; }
    void setColor(Color color);

    bool dashed() const { return m_dashed; }
    void setDashed(bool dashed);

    bool dim() const { return m_dim; }
    void setDim(bool dim);

    bool visible() const { return m_visible; }
    void setVisible(bool visible);

    bool includeInRange() const { return m_includeInRange; }
    void setIncludeInRange(bool include);

    bool behindData() const { return m_behindData; }
    void setBehindData(bool behind);

signals:
    void orientationChanged();
    void valueChanged();
    void axisChanged();
    void labelChanged();
    void colorChanged();
    void dashedChanged();
    void dimChanged();
    void visibleChanged();
    void includeInRangeChanged();
    void behindDataChanged();
    void changed();

private:
    Qt::Orientation m_orientation = Qt::Horizontal;
    double m_value = 0.0;
    QPointer<ValueAxis> m_axis;
    QString m_label;
    Color m_color = Color::fromAnsiIndex(3); // ansi:yellow
    bool m_dashed = true;
    bool m_dim = false;
    bool m_visible = true;
    bool m_includeInRange = false;
    bool m_behindData = false;
};

} // namespace qmltui::charts

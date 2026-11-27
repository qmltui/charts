#pragma once

#include "ChartAxis.h"
#include "TimeSeriesModel.h"

#include <QmlTui/Core/Items/Gradient.h>
#include <QmlTui/Core/Primitives/Color.h>
#include <QAbstractItemModel>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QPointer>
#include <QString>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <cstdint>
#include <vector>

namespace qmltui::charts {

// Abstract base for declarative ChartView series (LineSeries, AreaSeries,
// ScatterSeries, BarSeries). Accepts TimeSeriesModel (zero-copy fast path),
// generic QAbstractItemModel (xRole/yRole), typed QList<double>/QList<QPointF>,
// or QML values/points arrays.
class AbstractSeries : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE(
        "AbstractSeries is a base type; use LineSeries, AreaSeries, ScatterSeries, or BarSeries.")

    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    Q_PROPERTY(bool visible READ visible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(qmltui::Color color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(qmltui::Gradient* gradient READ gradient WRITE setGradient NOTIFY gradientChanged)
    Q_PROPERTY(bool dim READ dim WRITE setDim NOTIFY dimChanged)
    // Optional Y-axis override (e.g. bind to ChartView.axisYRight for dual-scale plots).
    Q_PROPERTY(qmltui::charts::ValueAxis* axisY READ axisY WRITE setAxisY NOTIFY axisYChanged)
    Q_PROPERTY(QAbstractItemModel* model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(QString xRole READ xRole WRITE setXRole NOTIFY xRoleChanged)
    Q_PROPERTY(QString yRole READ yRole WRITE setYRole NOTIFY yRoleChanged)
    Q_PROPERTY(QVariantList values READ values WRITE setValues NOTIFY valuesChanged)
    Q_PROPERTY(QVariantList points READ points WRITE setPoints NOTIFY pointsChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum class Kind : uint8_t { Line, Area, Scatter, Bar };

    explicit AbstractSeries(QObject* parent = nullptr);
    ~AbstractSeries() override = default;

    virtual Kind kind() const noexcept = 0;

    QString name() const { return m_name; }
    void setName(const QString& name);

    bool visible() const { return m_visible; }
    void setVisible(bool visible);

    Color color() const { return m_color; }
    void setColor(Color color);

    Gradient* gradient() const { return m_gradient.data(); }
    void setGradient(Gradient* gradient);

    bool dim() const { return m_dim; }
    void setDim(bool dim);

    ValueAxis* axisY() const { return m_axisY.data(); }
    void setAxisY(ValueAxis* axis);

    QAbstractItemModel* model() const { return m_model.data(); }
    void setModel(QAbstractItemModel* model);

    QString xRole() const { return m_xRole; }
    void setXRole(const QString& role);

    QString yRole() const { return m_yRole; }
    void setYRole(const QString& role);

    QVariantList values() const { return m_values; }
    void setValues(const QVariantList& values);

    QVariantList points() const { return m_points; }
    void setPoints(const QVariantList& points);

    // Typed zero-boxing setters for C++ and QML numeric/point arrays.
    Q_INVOKABLE void setNumericValues(const QList<double>& values);
    Q_INVOKABLE void setPointList(const QList<QPointF>& points);

    virtual int count() const;

    // Fast-path data access used by ChartView during layout and const paint().
    int sampleCount() const;
    QPointF sampleAt(int index) const;
    bool finiteBounds(double& outMinX, double& outMaxX, double& outMinY, double& outMaxY) const;
    bool isMonotonicX() const;
    // First index in [0, sampleCount()] with point.x() >= x (requires isMonotonicX()).
    int lowerBoundX(double x) const;
    // Nearest finite sample index / point to `x` (O(log N) when monotonic X).
    Q_INVOKABLE int nearestIndex(double x) const;
    Q_INVOKABLE QPointF nearestPoint(double x) const;

signals:
    void nameChanged();
    void visibleChanged();
    void colorChanged();
    void gradientChanged();
    void dimChanged();
    void axisYChanged();
    void modelChanged();
    void xRoleChanged();
    void yRoleChanged();
    void valuesChanged();
    void pointsChanged();
    void countChanged();

    void legendChanged();
    void appearanceChanged();
    void dataChanged();

private:
    void disconnectModel();
    void invalidateCache();
    void ensureCache() const;
    void computeCachedBounds() const;

    QString m_name;
    bool m_visible = true;
    Color m_color = Color::Default;
    QPointer<Gradient> m_gradient;
    bool m_dim = false;
    QPointer<ValueAxis> m_axisY;

    QPointer<QAbstractItemModel> m_model;
    QPointer<TimeSeriesModel> m_timeSeries;
    QString m_xRole = QStringLiteral("x");
    QString m_yRole = QStringLiteral("y");
    QVariantList m_values;
    QVariantList m_points;
    bool m_usingTypedPoints = false;

    mutable bool m_cacheDirty = true;
    mutable std::vector<QPointF> m_cachedPoints;
    mutable bool m_hasFiniteBounds = false;
    mutable bool m_monotonicX = true;
    mutable double m_minX = 0.0;
    mutable double m_maxX = 0.0;
    mutable double m_minY = 0.0;
    mutable double m_maxY = 0.0;
};

} // namespace qmltui::charts

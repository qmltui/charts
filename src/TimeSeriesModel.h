#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QPointF>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <vector>

namespace qmltui::charts {

// Fixed-capacity ring buffer for streaming time-series samples.
// Exposes standard QAbstractListModel roles ("x", "y", "sampleIndex") for QML
// views alongside a zero-copy C++ fast path with O(1)-amortized bounds and
// O(log N) monotonic X lookup consumed directly by AbstractSeries/ChartView.
class TimeSeriesModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int capacity READ capacity WRITE setCapacity NOTIFY capacityChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    // X increment applied automatically by append(y) and appendValues().
    Q_PROPERTY(double autoXStep READ autoXStep WRITE setAutoXStep NOTIFY autoXStepChanged)
    Q_PROPERTY(double minX READ minX NOTIFY boundsChanged)
    Q_PROPERTY(double maxX READ maxX NOTIFY boundsChanged)
    Q_PROPERTY(double minY READ minY NOTIFY boundsChanged)
    Q_PROPERTY(double maxY READ maxY NOTIFY boundsChanged)
    Q_PROPERTY(double latestX READ latestX NOTIFY dataModified)
    Q_PROPERTY(double latestY READ latestY NOTIFY dataModified)

public:
    enum Roles {
        XRole = Qt::UserRole + 1,
        YRole,
        IndexRole,
    };

    explicit TimeSeriesModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int capacity() const { return m_capacity; }
    void setCapacity(int capacity);

    int count() const { return m_count; }

    double autoXStep() const { return m_autoXStep; }
    void setAutoXStep(double step);

    double minX() const;
    double maxX() const;
    double minY() const;
    double maxY() const;
    double latestX() const;
    double latestY() const;

    // Zero-copy C++ fast-path accessors.
    int size() const noexcept { return m_count; }
    QPointF pointAt(int index) const noexcept;
    bool finiteBounds(double& outMinX, double& outMaxX, double& outMinY, double& outMaxY) const;
    bool isMonotonicX() const;
    // First index in [0, m_count] with point.x() >= x (requires isMonotonicX()).
    int lowerBoundX(double x) const noexcept;

    Q_INVOKABLE QPointF at(int index) const { return pointAt(index); }
    Q_INVOKABLE void append(double y);
    Q_INVOKABLE void appendPoint(double x, double y);
    Q_INVOKABLE void appendValues(const QList<double>& values);
    Q_INVOKABLE void appendPoints(const QList<QPointF>& points);
    Q_INVOKABLE void replaceValues(const QList<double>& values);
    Q_INVOKABLE void replacePoints(const QList<QPointF>& points);
    Q_INVOKABLE void setValues(const QVariantList& values);
    Q_INVOKABLE void setPoints(const QVariantList& points);
    Q_INVOKABLE void clear();

signals:
    void capacityChanged();
    void countChanged();
    void autoXStepChanged();
    void boundsChanged();
    void dataModified();

private:
    void ensureBounds() const;
    void invalidateBounds();
    void updateBoundsAfterAppend(const QPointF& added, bool evicted, const QPointF& removed);
    void notifyWrapDataChanged();

    std::vector<QPointF> m_ring;
    int m_capacity = 256;
    int m_head = 0;
    int m_count = 0;
    double m_autoXStep = 1.0;
    double m_nextX = 0.0;
    bool m_hasNextX = false;

    mutable bool m_boundsDirty = true;
    mutable bool m_hasFiniteBounds = false;
    mutable bool m_monotonicX = true;
    mutable double m_minX = 0.0;
    mutable double m_maxX = 0.0;
    mutable double m_minY = 0.0;
    mutable double m_maxY = 0.0;
};

} // namespace qmltui::charts

#include "AbstractSeries.h"

#include <QPoint>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <limits>

namespace qmltui::charts {

AbstractSeries::AbstractSeries(QObject* parent) : QObject(parent) {}

void AbstractSeries::setName(const QString& name) {
    if (m_name == name) {
        return;
    }
    m_name = name;
    emit nameChanged();
    emit legendChanged();
    emit appearanceChanged();
}

void AbstractSeries::setVisible(bool visible) {
    if (m_visible == visible) {
        return;
    }
    m_visible = visible;
    emit visibleChanged();
    emit legendChanged();
    emit appearanceChanged();
}

void AbstractSeries::setColor(Color color) {
    if (m_color == color) {
        return;
    }
    m_color = color;
    emit colorChanged();
    emit legendChanged();
    emit appearanceChanged();
}

void AbstractSeries::setGradient(Gradient* gradient) {
    if (m_gradient.data() == gradient) {
        return;
    }
    if (m_gradient) {
        disconnect(m_gradient, nullptr, this, nullptr);
    }
    m_gradient = gradient;
    if (m_gradient) {
        connect(m_gradient, &Gradient::updated, this, &AbstractSeries::appearanceChanged);
        connect(m_gradient, &QObject::destroyed, this, [this]() {
            m_gradient = nullptr;
            emit gradientChanged();
            emit appearanceChanged();
        });
    }
    emit gradientChanged();
    emit appearanceChanged();
}

void AbstractSeries::setDim(bool dim) {
    if (m_dim == dim) {
        return;
    }
    m_dim = dim;
    emit dimChanged();
    emit appearanceChanged();
}

void AbstractSeries::setAxisY(ValueAxis* axis) {
    if (m_axisY.data() == axis) {
        return;
    }
    if (m_axisY) {
        disconnect(m_axisY, &QObject::destroyed, this, nullptr);
    }
    m_axisY = axis;
    if (m_axisY) {
        connect(m_axisY, &QObject::destroyed, this, [this]() {
            m_axisY = nullptr;
            emit axisYChanged();
            emit appearanceChanged();
        });
    }
    emit axisYChanged();
    emit appearanceChanged();
}

void AbstractSeries::disconnectModel() {
    if (m_timeSeries) {
        disconnect(m_timeSeries, nullptr, this, nullptr);
    }
    if (m_model) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_timeSeries = nullptr;
}

void AbstractSeries::setModel(QAbstractItemModel* model) {
    if (m_model.data() == model) {
        return;
    }
    disconnectModel();
    m_model = model;
    m_timeSeries = qobject_cast<TimeSeriesModel*>(model);
    if (m_model) {
        m_usingTypedPoints = false;
    }

    if (m_timeSeries) {
        connect(m_timeSeries, &TimeSeriesModel::dataModified, this, [this]() {
            invalidateCache();
            emit dataChanged();
        });
        connect(m_timeSeries, &TimeSeriesModel::countChanged, this, &AbstractSeries::countChanged);
        connect(m_timeSeries, &QObject::destroyed, this, [this]() {
            m_model = nullptr;
            m_timeSeries = nullptr;
            invalidateCache();
            emit modelChanged();
            emit countChanged();
            emit dataChanged();
        });
    } else if (m_model) {
        auto onChanged = [this]() {
            invalidateCache();
            emit countChanged();
            emit dataChanged();
        };
        connect(m_model, &QAbstractItemModel::modelReset, this, onChanged);
        connect(m_model, &QAbstractItemModel::rowsInserted, this, onChanged);
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, onChanged);
        connect(m_model, &QAbstractItemModel::dataChanged, this, [this]() {
            invalidateCache();
            emit dataChanged();
        });
        connect(m_model, &QAbstractItemModel::layoutChanged, this, onChanged);
        connect(m_model, &QObject::destroyed, this, [this]() {
            m_model = nullptr;
            invalidateCache();
            emit modelChanged();
            emit countChanged();
            emit dataChanged();
        });
    }

    invalidateCache();
    emit modelChanged();
    emit countChanged();
    emit dataChanged();
}

void AbstractSeries::setXRole(const QString& role) {
    if (m_xRole == role) {
        return;
    }
    m_xRole = role;
    invalidateCache();
    emit xRoleChanged();
    emit dataChanged();
}

void AbstractSeries::setYRole(const QString& role) {
    if (m_yRole == role) {
        return;
    }
    m_yRole = role;
    invalidateCache();
    emit yRoleChanged();
    emit dataChanged();
}

void AbstractSeries::setValues(const QVariantList& values) {
    m_values = values;
    m_usingTypedPoints = false;
    invalidateCache();
    emit valuesChanged();
    emit countChanged();
    emit dataChanged();
}

void AbstractSeries::setPoints(const QVariantList& points) {
    m_points = points;
    m_usingTypedPoints = false;
    invalidateCache();
    emit pointsChanged();
    emit countChanged();
    emit dataChanged();
}

void AbstractSeries::setNumericValues(const QList<double>& values) {
    const int oldCount = count();
    m_values.clear();
    m_points.clear();
    m_usingTypedPoints = true;
    m_cacheDirty = false;
    m_cachedPoints.clear();
    m_cachedPoints.reserve(static_cast<size_t>(values.size()));
    for (qsizetype i = 0; i < values.size(); ++i) {
        m_cachedPoints.emplace_back(static_cast<double>(i), values[i]);
    }
    computeCachedBounds();
    emit valuesChanged();
    if (count() != oldCount) {
        emit countChanged();
    }
    emit dataChanged();
}

void AbstractSeries::setPointList(const QList<QPointF>& points) {
    const int oldCount = count();
    m_values.clear();
    m_points.clear();
    m_usingTypedPoints = true;
    m_cacheDirty = false;
    m_cachedPoints.assign(points.cbegin(), points.cend());
    computeCachedBounds();
    emit pointsChanged();
    if (count() != oldCount) {
        emit countChanged();
    }
    emit dataChanged();
}

void AbstractSeries::invalidateCache() {
    m_cacheDirty = true;
}

void AbstractSeries::computeCachedBounds() const {
    m_hasFiniteBounds = false;
    m_monotonicX = true;
    m_minX = 0.0;
    m_maxX = 0.0;
    m_minY = 0.0;
    m_maxY = 0.0;

    double minX = std::numeric_limits<double>::infinity();
    double maxX = -std::numeric_limits<double>::infinity();
    double minY = std::numeric_limits<double>::infinity();
    double maxY = -std::numeric_limits<double>::infinity();
    bool hasPrevX = false;
    double prevX = 0.0;

    for (const QPointF& pt : m_cachedPoints) {
        if (std::isfinite(pt.x())) {
            minX = std::min(minX, pt.x());
            maxX = std::max(maxX, pt.x());
            if (hasPrevX && pt.x() < prevX) {
                m_monotonicX = false;
            }
            prevX = pt.x();
            hasPrevX = true;
        }
        if (std::isfinite(pt.x()) && std::isfinite(pt.y())) {
            minY = std::min(minY, pt.y());
            maxY = std::max(maxY, pt.y());
            m_hasFiniteBounds = true;
        }
    }

    if (m_hasFiniteBounds) {
        m_minX = minX;
        m_maxX = maxX;
        m_minY = minY;
        m_maxY = maxY;
    }
}

void AbstractSeries::ensureCache() const {
    if (!m_cacheDirty) {
        return;
    }
    m_cacheDirty = false;
    if (m_usingTypedPoints && !m_model) {
        computeCachedBounds();
        return;
    }

    m_cachedPoints.clear();
    if (m_timeSeries) {
        return;
    }

    if (m_model) {
        const int rows = m_model->rowCount();
        m_cachedPoints.reserve(static_cast<size_t>(std::max(0, rows)));
        const QHash<int, QByteArray> roles = m_model->roleNames();
        const QByteArray xRoleBytes = m_xRole.toUtf8();
        const QByteArray yRoleBytes = m_yRole.toUtf8();
        int xRoleId = -1;
        int yRoleId = -1;
        for (auto it = roles.cbegin(); it != roles.cend(); ++it) {
            if (it.value() == xRoleBytes) {
                xRoleId = it.key();
            }
            if (it.value() == yRoleBytes) {
                yRoleId = it.key();
            }
        }
        if (yRoleId < 0) {
            yRoleId = Qt::DisplayRole;
        }
        for (int r = 0; r < rows; ++r) {
            const QModelIndex idx = m_model->index(r, 0);
            double x = static_cast<double>(r);
            if (xRoleId >= 0) {
                bool okX = false;
                const double vx = m_model->data(idx, xRoleId).toDouble(&okX);
                if (okX) {
                    x = vx;
                }
            }
            bool okY = false;
            const double vy = m_model->data(idx, yRoleId).toDouble(&okY);
            const double y = okY ? vy : std::numeric_limits<double>::quiet_NaN();
            m_cachedPoints.emplace_back(x, y);
        }
    } else if (!m_points.isEmpty()) {
        m_cachedPoints.reserve(static_cast<size_t>(m_points.size()));
        const QString xKey = QStringLiteral("x");
        const QString yKey = QStringLiteral("y");
        for (qsizetype i = 0; i < m_points.size(); ++i) {
            const QVariant& item = m_points[i];
            double x = static_cast<double>(i);
            double y = std::numeric_limits<double>::quiet_NaN();
            switch (item.metaType().id()) {
            case QMetaType::QPointF: {
                const QPointF p = item.toPointF();
                x = p.x();
                y = p.y();
                break;
            }
            case QMetaType::QPoint: {
                const QPoint p = item.toPoint();
                x = static_cast<double>(p.x());
                y = static_cast<double>(p.y());
                break;
            }
            case QMetaType::QVariantMap: {
                const QVariantMap map = item.toMap();
                bool okX = false;
                bool okY = false;
                const double mx = map.value(xKey).toDouble(&okX);
                const double my = map.value(yKey).toDouble(&okY);
                if (okX) {
                    x = mx;
                }
                if (okY) {
                    y = my;
                }
                break;
            }
            case QMetaType::QVariantList: {
                const QVariantList pair = item.toList();
                if (pair.size() >= 2) {
                    bool okX = false;
                    bool okY = false;
                    const double px = pair[0].toDouble(&okX);
                    const double py = pair[1].toDouble(&okY);
                    if (okX) {
                        x = px;
                    }
                    if (okY) {
                        y = py;
                    }
                }
                break;
            }
            default:
                if (item.canConvert<QPointF>()) {
                    const QPointF p = item.toPointF();
                    x = p.x();
                    y = p.y();
                }
                break;
            }
            m_cachedPoints.emplace_back(x, y);
        }
    } else if (!m_values.isEmpty()) {
        m_cachedPoints.reserve(static_cast<size_t>(m_values.size()));
        for (qsizetype i = 0; i < m_values.size(); ++i) {
            bool ok = false;
            const double v = m_values[i].toDouble(&ok);
            m_cachedPoints.emplace_back(static_cast<double>(i),
                                        ok ? v : std::numeric_limits<double>::quiet_NaN());
        }
    }

    computeCachedBounds();
}

int AbstractSeries::count() const {
    return sampleCount();
}

int AbstractSeries::sampleCount() const {
    if (m_timeSeries) {
        return m_timeSeries->size();
    }
    ensureCache();
    return static_cast<int>(m_cachedPoints.size());
}

QPointF AbstractSeries::sampleAt(int index) const {
    if (m_timeSeries) {
        return m_timeSeries->pointAt(index);
    }
    ensureCache();
    if (index < 0 || index >= static_cast<int>(m_cachedPoints.size())) {
        return {};
    }
    return m_cachedPoints[static_cast<size_t>(index)];
}

bool AbstractSeries::finiteBounds(double& outMinX, double& outMaxX, double& outMinY,
                                  double& outMaxY) const {
    if (m_timeSeries) {
        return m_timeSeries->finiteBounds(outMinX, outMaxX, outMinY, outMaxY);
    }
    ensureCache();
    if (!m_hasFiniteBounds) {
        return false;
    }
    outMinX = m_minX;
    outMaxX = m_maxX;
    outMinY = m_minY;
    outMaxY = m_maxY;
    return true;
}

bool AbstractSeries::isMonotonicX() const {
    if (m_timeSeries) {
        return m_timeSeries->isMonotonicX();
    }
    ensureCache();
    return m_monotonicX;
}

int AbstractSeries::lowerBoundX(double x) const {
    if (m_timeSeries) {
        return m_timeSeries->lowerBoundX(x);
    }
    ensureCache();
    int lo = 0;
    int hi = static_cast<int>(m_cachedPoints.size());
    while (lo < hi) {
        const int mid = lo + (hi - lo) / 2;
        const double mx = m_cachedPoints[static_cast<size_t>(mid)].x();
        if (std::isfinite(mx) && mx < x) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

int AbstractSeries::nearestIndex(double x) const {
    const int n = sampleCount();
    if (n <= 0 || !std::isfinite(x)) {
        return -1;
    }
    if (isMonotonicX()) {
        const int lb = lowerBoundX(x);
        int bestIdx = -1;
        double bestDx = std::numeric_limits<double>::infinity();
        for (int i = lb; i < n; ++i) {
            const QPointF pt = sampleAt(i);
            if (std::isfinite(pt.x()) && std::isfinite(pt.y())) {
                const double dx = std::abs(pt.x() - x);
                if (dx < bestDx) {
                    bestDx = dx;
                    bestIdx = i;
                }
                break;
            }
        }
        for (int i = std::min(lb - 1, n - 1); i >= 0; --i) {
            const QPointF pt = sampleAt(i);
            if (std::isfinite(pt.x()) && std::isfinite(pt.y())) {
                const double dx = std::abs(pt.x() - x);
                if (dx < bestDx) {
                    bestDx = dx;
                    bestIdx = i;
                }
                break;
            }
        }
        return bestIdx;
    }

    int bestIdx = -1;
    double bestDx = std::numeric_limits<double>::infinity();
    for (int i = 0; i < n; ++i) {
        const QPointF pt = sampleAt(i);
        if (!std::isfinite(pt.x()) || !std::isfinite(pt.y())) {
            continue;
        }
        const double dx = std::abs(pt.x() - x);
        if (dx < bestDx) {
            bestDx = dx;
            bestIdx = i;
        }
    }
    return bestIdx;
}

QPointF AbstractSeries::nearestPoint(double x) const {
    const int idx = nearestIndex(x);
    if (idx < 0) {
        const double nan = std::numeric_limits<double>::quiet_NaN();
        return QPointF(nan, nan);
    }
    return sampleAt(idx);
}

} // namespace qmltui::charts

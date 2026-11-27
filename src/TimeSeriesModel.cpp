#include "TimeSeriesModel.h"

#include <QMetaMethod>
#include <QVariantMap>
#include <algorithm>
#include <cmath>
#include <limits>

namespace qmltui::charts {

TimeSeriesModel::TimeSeriesModel(QObject* parent) : QAbstractListModel(parent) {
    m_ring.resize(static_cast<size_t>(m_capacity));
}

int TimeSeriesModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return m_count;
}

QVariant TimeSeriesModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_count) {
        return {};
    }
    const QPointF pt = pointAt(index.row());
    switch (role) {
    case XRole:
        return pt.x();
    case YRole:
        return pt.y();
    case IndexRole:
        return index.row();
    case Qt::DisplayRole:
        return QStringLiteral("(%1, %2)").arg(pt.x()).arg(pt.y());
    default:
        return {};
    }
}

QHash<int, QByteArray> TimeSeriesModel::roleNames() const {
    return {
        {XRole, QByteArrayLiteral("x")},
        {YRole, QByteArrayLiteral("y")},
        {IndexRole, QByteArrayLiteral("sampleIndex")},
    };
}

void TimeSeriesModel::setCapacity(int capacity) {
    const int clamped = std::max(1, capacity);
    if (m_capacity == clamped) {
        return;
    }

    beginResetModel();
    std::vector<QPointF> nextRing(static_cast<size_t>(clamped));
    const int keep = std::min(m_count, clamped);
    const int startOffset = m_count - keep;
    for (int i = 0; i < keep; ++i) {
        nextRing[static_cast<size_t>(i)] = pointAt(startOffset + i);
    }
    const int oldCount = m_count;
    m_ring = std::move(nextRing);
    m_capacity = clamped;
    m_head = 0;
    m_count = keep;
    endResetModel();

    emit capacityChanged();
    if (m_count != oldCount) {
        emit countChanged();
    }
    invalidateBounds();
    emit dataModified();
}

void TimeSeriesModel::setAutoXStep(double step) {
    if (!std::isfinite(step) || step <= 0.0 || m_autoXStep == step) {
        return;
    }
    m_autoXStep = step;
    emit autoXStepChanged();
}

QPointF TimeSeriesModel::pointAt(int index) const noexcept {
    if (index < 0 || index >= m_count || m_ring.empty()) {
        return {};
    }
    const int pos = (m_head + index) % m_capacity;
    return m_ring[static_cast<size_t>(pos)];
}

int TimeSeriesModel::lowerBoundX(double x) const noexcept {
    int lo = 0;
    int hi = m_count;
    while (lo < hi) {
        const int mid = lo + (hi - lo) / 2;
        const double mx = pointAt(mid).x();
        if (std::isfinite(mx) && mx < x) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

void TimeSeriesModel::ensureBounds() const {
    if (!m_boundsDirty) {
        return;
    }
    m_boundsDirty = false;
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

    for (int i = 0; i < m_count; ++i) {
        const QPointF pt = pointAt(i);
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

void TimeSeriesModel::invalidateBounds() {
    m_boundsDirty = true;
    emit boundsChanged();
}

void TimeSeriesModel::updateBoundsAfterAppend(const QPointF& added, bool evicted,
                                              const QPointF& removed) {
    if (m_boundsDirty) {
        emit boundsChanged();
        return;
    }

    const bool addedXFinite = std::isfinite(added.x());
    const bool addedFinite = addedXFinite && std::isfinite(added.y());
    const bool removedFinite = evicted && std::isfinite(removed.x()) && std::isfinite(removed.y());

    // If an evicted sample could have been a Y extremum, or the series wasn't
    // monotonic (so min/max X or monotonicity could recover), fall back to lazy rescan.
    if (evicted) {
        const bool yExtremumEvicted =
            removedFinite && m_hasFiniteBounds && (removed.y() <= m_minY || removed.y() >= m_maxY);
        const bool xNonTrivial = !m_monotonicX || !std::isfinite(removed.x());
        if (yExtremumEvicted || xNonTrivial) {
            invalidateBounds();
            return;
        }
    }

    const double oldMinX = m_minX;
    const double oldMaxX = m_maxX;
    const double oldMinY = m_minY;
    const double oldMaxY = m_maxY;
    const bool oldHas = m_hasFiniteBounds;

    if (addedXFinite && m_count >= 2) {
        const double prevX = pointAt(m_count - 2).x();
        if (std::isfinite(prevX) && added.x() < prevX) {
            m_monotonicX = false;
        }
    }

    if (addedFinite) {
        if (!m_hasFiniteBounds) {
            m_hasFiniteBounds = true;
            m_minX = added.x();
            m_maxX = added.x();
            m_minY = added.y();
            m_maxY = added.y();
        } else {
            if (evicted && m_monotonicX && m_count > 0) {
                const double headX = pointAt(0).x();
                if (std::isfinite(headX)) {
                    m_minX = headX;
                } else {
                    invalidateBounds();
                    return;
                }
            } else {
                m_minX = std::min(m_minX, added.x());
            }
            m_maxX = std::max(m_maxX, added.x());
            m_minY = std::min(m_minY, added.y());
            m_maxY = std::max(m_maxY, added.y());
        }
    } else if (evicted) {
        // Non-finite point pushed out a finite point — rescan lazily.
        invalidateBounds();
        return;
    }

    if (m_hasFiniteBounds != oldHas || m_minX != oldMinX || m_maxX != oldMaxX ||
        m_minY != oldMinY || m_maxY != oldMaxY) {
        emit boundsChanged();
    }
}

void TimeSeriesModel::notifyWrapDataChanged() {
    static const QMetaMethod dataChangedSignal =
        QMetaMethod::fromSignal(&QAbstractItemModel::dataChanged);
    if (m_count > 0 && isSignalConnected(dataChangedSignal)) {
        static const QList<int> changedRoles = {XRole, YRole, IndexRole};
        emit dataChanged(index(0), index(m_count - 1), changedRoles);
    }
}

double TimeSeriesModel::minX() const {
    ensureBounds();
    return m_minX;
}

double TimeSeriesModel::maxX() const {
    ensureBounds();
    return m_maxX;
}

double TimeSeriesModel::minY() const {
    ensureBounds();
    return m_minY;
}

double TimeSeriesModel::maxY() const {
    ensureBounds();
    return m_maxY;
}

double TimeSeriesModel::latestX() const {
    return m_count > 0 ? pointAt(m_count - 1).x() : std::numeric_limits<double>::quiet_NaN();
}

double TimeSeriesModel::latestY() const {
    return m_count > 0 ? pointAt(m_count - 1).y() : std::numeric_limits<double>::quiet_NaN();
}

bool TimeSeriesModel::finiteBounds(double& outMinX, double& outMaxX, double& outMinY,
                                   double& outMaxY) const {
    ensureBounds();
    if (!m_hasFiniteBounds) {
        return false;
    }
    outMinX = m_minX;
    outMaxX = m_maxX;
    outMinY = m_minY;
    outMaxY = m_maxY;
    return true;
}

bool TimeSeriesModel::isMonotonicX() const {
    ensureBounds();
    return m_monotonicX;
}

void TimeSeriesModel::append(double y) {
    const double x = m_hasNextX ? m_nextX : 0.0;
    appendPoint(x, y);
}

void TimeSeriesModel::appendPoint(double x, double y) {
    if (m_capacity <= 0) {
        return;
    }
    if (std::isfinite(x)) {
        m_nextX = x + m_autoXStep;
        m_hasNextX = true;
    }

    const QPointF pt(x, y);
    bool evicted = false;
    QPointF removed;

    if (m_count < m_capacity) {
        const int row = m_count;
        beginInsertRows(QModelIndex(), row, row);
        const int pos = (m_head + m_count) % m_capacity;
        m_ring[static_cast<size_t>(pos)] = pt;
        ++m_count;
        endInsertRows();
        emit countChanged();
    } else {
        evicted = true;
        removed = m_ring[static_cast<size_t>(m_head)];
        m_ring[static_cast<size_t>(m_head)] = pt;
        m_head = (m_head + 1) % m_capacity;
        notifyWrapDataChanged();
    }

    updateBoundsAfterAppend(pt, evicted, removed);
    emit dataModified();
}

void TimeSeriesModel::appendValues(const QList<double>& values) {
    if (values.isEmpty() || m_capacity <= 0) {
        return;
    }
    const int n = static_cast<int>(values.size());
    if (m_count + n <= m_capacity) {
        const int first = m_count;
        const int last = m_count + n - 1;
        beginInsertRows(QModelIndex(), first, last);
        for (int i = 0; i < n; ++i) {
            const double x = m_hasNextX ? m_nextX : 0.0;
            m_nextX = x + m_autoXStep;
            m_hasNextX = true;
            const int pos = (m_head + m_count) % m_capacity;
            m_ring[static_cast<size_t>(pos)] = QPointF(x, values[i]);
            ++m_count;
        }
        endInsertRows();
        emit countChanged();
    } else {
        const int oldCount = m_count;
        beginResetModel();
        for (int i = 0; i < n; ++i) {
            const double x = m_hasNextX ? m_nextX : 0.0;
            m_nextX = x + m_autoXStep;
            m_hasNextX = true;
            if (m_count < m_capacity) {
                const int pos = (m_head + m_count) % m_capacity;
                m_ring[static_cast<size_t>(pos)] = QPointF(x, values[i]);
                ++m_count;
            } else {
                m_ring[static_cast<size_t>(m_head)] = QPointF(x, values[i]);
                m_head = (m_head + 1) % m_capacity;
            }
        }
        endResetModel();
        if (m_count != oldCount) {
            emit countChanged();
        }
    }
    invalidateBounds();
    emit dataModified();
}

void TimeSeriesModel::appendPoints(const QList<QPointF>& points) {
    if (points.isEmpty() || m_capacity <= 0) {
        return;
    }
    const int n = static_cast<int>(points.size());
    if (m_count + n <= m_capacity) {
        const int first = m_count;
        const int last = m_count + n - 1;
        beginInsertRows(QModelIndex(), first, last);
        for (int i = 0; i < n; ++i) {
            const QPointF& pt = points[i];
            if (std::isfinite(pt.x())) {
                m_nextX = pt.x() + m_autoXStep;
                m_hasNextX = true;
            }
            const int pos = (m_head + m_count) % m_capacity;
            m_ring[static_cast<size_t>(pos)] = pt;
            ++m_count;
        }
        endInsertRows();
        emit countChanged();
    } else {
        const int oldCount = m_count;
        beginResetModel();
        for (int i = 0; i < n; ++i) {
            const QPointF& pt = points[i];
            if (std::isfinite(pt.x())) {
                m_nextX = pt.x() + m_autoXStep;
                m_hasNextX = true;
            }
            if (m_count < m_capacity) {
                const int pos = (m_head + m_count) % m_capacity;
                m_ring[static_cast<size_t>(pos)] = pt;
                ++m_count;
            } else {
                m_ring[static_cast<size_t>(m_head)] = pt;
                m_head = (m_head + 1) % m_capacity;
            }
        }
        endResetModel();
        if (m_count != oldCount) {
            emit countChanged();
        }
    }
    invalidateBounds();
    emit dataModified();
}

void TimeSeriesModel::replaceValues(const QList<double>& values) {
    beginResetModel();
    const int oldCount = m_count;
    const int total = static_cast<int>(values.size());
    const int keep = std::min(total, m_capacity);
    const int start = total - keep;
    m_head = 0;
    m_count = keep;
    for (int i = 0; i < keep; ++i) {
        const double x = static_cast<double>(start + i) * m_autoXStep;
        m_ring[static_cast<size_t>(i)] = QPointF(x, values[start + i]);
    }
    m_nextX = static_cast<double>(total) * m_autoXStep;
    m_hasNextX = total > 0;
    endResetModel();

    if (m_count != oldCount) {
        emit countChanged();
    }
    invalidateBounds();
    emit dataModified();
}

void TimeSeriesModel::replacePoints(const QList<QPointF>& points) {
    beginResetModel();
    const int oldCount = m_count;
    const int total = static_cast<int>(points.size());
    const int keep = std::min(total, m_capacity);
    const int start = total - keep;
    m_head = 0;
    m_count = keep;
    double lastX = 0.0;
    bool hasX = false;
    for (int i = 0; i < keep; ++i) {
        const QPointF& pt = points[start + i];
        m_ring[static_cast<size_t>(i)] = pt;
        if (std::isfinite(pt.x())) {
            lastX = pt.x();
            hasX = true;
        }
    }
    m_nextX = hasX ? (lastX + m_autoXStep) : 0.0;
    m_hasNextX = hasX;
    endResetModel();

    if (m_count != oldCount) {
        emit countChanged();
    }
    invalidateBounds();
    emit dataModified();
}

void TimeSeriesModel::setValues(const QVariantList& values) {
    beginResetModel();
    const int oldCount = m_count;
    const int total = static_cast<int>(values.size());
    const int keep = std::min(total, m_capacity);
    const int start = total - keep;
    m_head = 0;
    m_count = keep;
    for (int i = 0; i < keep; ++i) {
        bool ok = false;
        const double y = values[start + i].toDouble(&ok);
        const double x = static_cast<double>(start + i) * m_autoXStep;
        m_ring[static_cast<size_t>(i)] =
            QPointF(x, ok ? y : std::numeric_limits<double>::quiet_NaN());
    }
    m_nextX = static_cast<double>(total) * m_autoXStep;
    m_hasNextX = total > 0;
    endResetModel();

    if (m_count != oldCount) {
        emit countChanged();
    }
    invalidateBounds();
    emit dataModified();
}

void TimeSeriesModel::setPoints(const QVariantList& points) {
    beginResetModel();
    const int oldCount = m_count;
    const int total = static_cast<int>(points.size());
    const int keep = std::min(total, m_capacity);
    const int start = total - keep;
    m_head = 0;
    m_count = keep;
    double lastX = 0.0;
    bool hasX = false;

    for (int i = 0; i < keep; ++i) {
        const QVariant& item = points[start + i];
        double x = static_cast<double>(start + i) * m_autoXStep;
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
            const double mx = map.value(QStringLiteral("x")).toDouble(&okX);
            const double my = map.value(QStringLiteral("y")).toDouble(&okY);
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
        m_ring[static_cast<size_t>(i)] = QPointF(x, y);
        if (std::isfinite(x)) {
            lastX = x;
            hasX = true;
        }
    }
    m_nextX = hasX ? (lastX + m_autoXStep) : 0.0;
    m_hasNextX = hasX;
    endResetModel();

    if (m_count != oldCount) {
        emit countChanged();
    }
    invalidateBounds();
    emit dataModified();
}

void TimeSeriesModel::clear() {
    if (m_count == 0 && !m_hasNextX) {
        return;
    }
    beginResetModel();
    const int oldCount = m_count;
    m_head = 0;
    m_count = 0;
    m_nextX = 0.0;
    m_hasNextX = false;
    endResetModel();

    if (oldCount != 0) {
        emit countChanged();
    }
    invalidateBounds();
    emit dataModified();
}

} // namespace qmltui::charts

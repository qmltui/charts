#include "ChartView.h"

#include "AreaSeries.h"
#include "LineSeries.h"
#include "ScatterSeries.h"

#include <QmlTui/Core/Primitives/Subpixel.h>
#include <QmlTui/Core/Primitives/UnicodeText.h>
#include <QChildEvent>
#include <algorithm>
#include <cmath>
#include <limits>

namespace qmltui::charts {

namespace detail {

struct LegendEntryData {
    QString name;
    Color color = Color::Default;
    bool visible = true;
    QPointer<QObject> target;
};

// Lightweight in-place-updating list model backing ChartLegend so visibility
// toggles emit dataChanged() instead of destroying/recreating delegates.
class ChartLegendModel : public QAbstractListModel {
public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        ColorRole,
        EntryVisibleRole,
        TargetRole,
    };

    explicit ChartLegendModel(QObject* parent = nullptr) : QAbstractListModel(parent) {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const override {
        return parent.isValid() ? 0 : static_cast<int>(m_entries.size());
    }

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
        if (!index.isValid() || index.row() < 0 ||
            index.row() >= static_cast<int>(m_entries.size())) {
            return {};
        }
        const auto& e = m_entries[static_cast<size_t>(index.row())];
        switch (role) {
        case NameRole:
        case Qt::DisplayRole:
            return e.name;
        case ColorRole:
            return QVariant::fromValue(e.color);
        case EntryVisibleRole:
            return e.visible;
        case TargetRole:
            return QVariant::fromValue<QObject*>(e.target.data());
        default:
            return {};
        }
    }

    QHash<int, QByteArray> roleNames() const override {
        return {
            {NameRole, QByteArrayLiteral("name")},
            {ColorRole, QByteArrayLiteral("color")},
            {EntryVisibleRole, QByteArrayLiteral("entryVisible")},
            {TargetRole, QByteArrayLiteral("target")},
        };
    }

    void sync(std::vector<LegendEntryData>&& next) {
        if (next.size() != m_entries.size()) {
            beginResetModel();
            m_entries = std::move(next);
            endResetModel();
            return;
        }
        for (size_t i = 0; i < next.size(); ++i) {
            auto& cur = m_entries[i];
            const auto& nxt = next[i];
            QList<int> changedRoles;
            if (cur.name != nxt.name) {
                cur.name = nxt.name;
                changedRoles.append(NameRole);
            }
            if (cur.color != nxt.color) {
                cur.color = nxt.color;
                changedRoles.append(ColorRole);
            }
            if (cur.visible != nxt.visible) {
                cur.visible = nxt.visible;
                changedRoles.append(EntryVisibleRole);
            }
            if (cur.target.data() != nxt.target.data()) {
                cur.target = nxt.target;
                changedRoles.append(TargetRole);
            }
            if (!changedRoles.isEmpty()) {
                const QModelIndex idx = index(static_cast<int>(i));
                emit dataChanged(idx, idx, changedRoles);
            }
        }
    }

private:
    std::vector<LegendEntryData> m_entries;
};

} // namespace detail

namespace {

double mapToUnit(double v, double lo, double hi) {
    const double span = hi - lo;
    if (!(span > 0.0) || !std::isfinite(span)) {
        return 0.5;
    }
    return (v - lo) / span;
}

int mapXToCell(double x, const QRect& plot, double minX, double maxX) {
    if (plot.width() <= 1) {
        return plot.x();
    }
    const double t = mapToUnit(x, minX, maxX);
    const double raw = t * static_cast<double>(plot.width() - 1);
    const double clamped = std::clamp(raw, -1e6, 1e6);
    return plot.x() + static_cast<int>(std::lround(clamped));
}

int mapYToCell(double y, const QRect& plot, double minY, double maxY) {
    if (plot.height() <= 1) {
        return plot.y();
    }
    const double t = mapToUnit(y, minY, maxY);
    const double raw = t * static_cast<double>(plot.height() - 1);
    const double clamped = std::clamp(raw, -1e6, 1e6);
    return plot.y() + plot.height() - 1 - static_cast<int>(std::lround(clamped));
}

QString categoryLabelAt(const CategoryAxis* axis, int index) {
    return axis ? axis->labelAt(index) : QString::number(index + 1);
}

int seriesColorSlotCount(const AbstractSeries* s) {
    if (!s) {
        return 0;
    }
    if (s->kind() == AbstractSeries::Kind::Bar) {
        const auto* bar = static_cast<const BarSeries*>(s);
        int validSets = 0;
        for (const auto& bs : bar->rawBarSets()) {
            if (bs) {
                ++validSets;
            }
        }
        if (validSets > 0) {
            return validSets;
        }
    }
    return 1;
}

inline uint32_t lutColorAt(const uint32_t* gradLut, int lutSize, bool lutHorizontal, int px, int py,
                           uint32_t fallbackArgb) noexcept {
    if (!gradLut || lutSize <= 0) {
        return fallbackArgb;
    }
    const int idx = std::clamp(lutHorizontal ? px : py, 0, lutSize - 1);
    return gradLut[idx];
}

} // namespace

ChartView::ChartView(QObject* parent) : Item(parent) {
    setItemFlag(ItemFlag::BoundedSelfPaint, true);
    setImplicitWidth(32);
    setImplicitHeight(12);

    m_legendModel = new detail::ChartLegendModel(this);

    m_defaultAxisX = new ValueAxis(this);
    m_defaultAxisY = new ValueAxis(this);
    m_axisX = m_defaultAxisX;
    m_axisY = m_defaultAxisY;
    connectAxis(m_defaultAxisX, true);
    connectAxis(m_defaultAxisY, true);

    connect(this, &Item::widthChanged, this, &ChartView::invalidateComputed);
    connect(this, &Item::heightChanged, this, &ChartView::invalidateComputed);
}

void ChartView::setTitle(const QString& title) {
    if (m_title == title) {
        return;
    }
    m_title = title;
    invalidateComputed();
    emit titleChanged();
}

void ChartView::setTitleColor(Color color) {
    if (m_titleColor == color) {
        return;
    }
    m_titleColor = color;
    emit titleColorChanged();
    markDirty();
}

void ChartView::setBackgroundColor(Color color) {
    if (m_backgroundColor == color) {
        return;
    }
    m_backgroundColor = color;
    emit backgroundColorChanged();
    markDirty();
}

void ChartView::connectAxis(ChartAxis* axis, bool isDefault) {
    if (!axis) {
        return;
    }
    connect(axis, &ChartAxis::changed, this, [this]() { invalidateComputed(); });
    if (!isDefault) {
        connect(axis, &QObject::destroyed, this, [this](QObject* obj) {
            if (m_axisX.data() == obj) {
                m_axisX = nullptr;
                emit axisXChanged();
                invalidateComputed();
            }
            if (m_axisY.data() == obj) {
                m_axisY = nullptr;
                emit axisYChanged();
                invalidateComputed();
            }
            if (m_axisYRight.data() == obj) {
                m_axisYRight = nullptr;
                emit axisYRightChanged();
                invalidateComputed();
            }
        });
    }
}

void ChartView::disconnectAxis(ChartAxis* axis) {
    if (!axis) {
        return;
    }
    disconnect(axis, nullptr, this, nullptr);
}

void ChartView::setAxisX(ChartAxis* axis) {
    if (m_axisX.data() == axis) {
        return;
    }
    disconnectAxis(m_axisX.data());
    m_axisX = axis;
    connectAxis(m_axisX.data(), axis == m_defaultAxisX);
    invalidateComputed();
    emit axisXChanged();
}

void ChartView::setAxisY(ChartAxis* axis) {
    if (m_axisY.data() == axis) {
        return;
    }
    disconnectAxis(m_axisY.data());
    m_axisY = axis;
    connectAxis(m_axisY.data(), axis == m_defaultAxisY);
    invalidateComputed();
    emit axisYChanged();
}

void ChartView::setAxisYRight(ValueAxis* axis) {
    if (m_axisYRight.data() == axis) {
        return;
    }
    disconnectAxis(m_axisYRight.data());
    m_axisYRight = axis;
    connectAxis(m_axisYRight.data(), false);
    invalidateComputed();
    emit axisYRightChanged();
}

QList<AbstractSeries*> ChartView::seriesList() const {
    const_cast<ChartView*>(this)->syncChildren(false);
    QList<AbstractSeries*> out;
    out.reserve(m_series.size());
    for (const auto& s : m_series) {
        if (s) {
            out.append(s.data());
        }
    }
    return out;
}

void ChartView::syncLegendModel() const {
    if (!m_legendModel) {
        return;
    }
    const_cast<ChartView*>(this)->syncChildren(false);
    std::vector<detail::LegendEntryData> entries;
    int colorIdx = 0;
    int seriesNum = 0;
    for (const auto& s : m_series) {
        if (!s) {
            continue;
        }
        ++seriesNum;
        if (s->kind() == AbstractSeries::Kind::Bar) {
            const auto* bar = static_cast<const BarSeries*>(s.data());
            const auto& sets = bar->rawBarSets();
            int validSets = 0;
            for (const auto& bs : sets) {
                if (!bs) {
                    continue;
                }
                ++validSets;
                detail::LegendEntryData e;
                e.name =
                    bs->label().isEmpty() ? QStringLiteral("Set %1").arg(validSets) : bs->label();
                e.color = Color::fromArgb32(detail::resolveSeriesArgb(bs->color(), colorIdx));
                e.visible = bs->visible();
                e.target = bs.data();
                entries.push_back(std::move(e));
                ++colorIdx;
            }
            if (validSets > 0) {
                continue;
            }
        }
        detail::LegendEntryData e;
        e.name = s->name().isEmpty() ? QStringLiteral("Series %1").arg(seriesNum) : s->name();
        e.color = Color::fromArgb32(detail::resolveSeriesArgb(s->color(), colorIdx));
        e.visible = s->visible();
        e.target = s.data();
        entries.push_back(std::move(e));
        ++colorIdx;
    }
    m_legendModel->sync(std::move(entries));
}

void ChartView::notifyLegendUpdated() {
    syncLegendModel();
    emit legendChanged();
}

QAbstractItemModel* ChartView::legendModel() const {
    syncLegendModel();
    return m_legendModel;
}

QVariantList ChartView::legendEntries() const {
    const_cast<ChartView*>(this)->syncChildren(false);
    QVariantList out;
    int colorIdx = 0;
    int seriesNum = 0;
    for (const auto& s : m_series) {
        if (!s) {
            continue;
        }
        ++seriesNum;
        if (s->kind() == AbstractSeries::Kind::Bar) {
            const auto* bar = static_cast<const BarSeries*>(s.data());
            const auto& sets = bar->rawBarSets();
            int validSets = 0;
            for (const auto& bs : sets) {
                if (!bs) {
                    continue;
                }
                ++validSets;
                QVariantMap entry;
                entry.insert(QStringLiteral("name"), bs->label().isEmpty()
                                                         ? QStringLiteral("Set %1").arg(validSets)
                                                         : bs->label());
                entry.insert(QStringLiteral("color"),
                             QVariant::fromValue(Color::fromArgb32(
                                 detail::resolveSeriesArgb(bs->color(), colorIdx))));
                entry.insert(QStringLiteral("visible"), bs->visible());
                entry.insert(QStringLiteral("target"), QVariant::fromValue<QObject*>(bs.data()));
                out.append(entry);
                ++colorIdx;
            }
            if (validSets > 0) {
                continue;
            }
        }
        QVariantMap entry;
        entry.insert(QStringLiteral("name"),
                     s->name().isEmpty() ? QStringLiteral("Series %1").arg(seriesNum) : s->name());
        entry.insert(QStringLiteral("color"),
                     QVariant::fromValue(
                         Color::fromArgb32(detail::resolveSeriesArgb(s->color(), colorIdx))));
        entry.insert(QStringLiteral("visible"), s->visible());
        entry.insert(QStringLiteral("target"), QVariant::fromValue<QObject*>(s.data()));
        out.append(entry);
        ++colorIdx;
    }
    return out;
}

void ChartView::addSeries(AbstractSeries* series) {
    if (!series) {
        return;
    }
    if (!series->parent()) {
        series->setParent(this);
    }
    registerChildObject(series, true);
}

void ChartView::removeSeries(AbstractSeries* series) {
    if (!series) {
        return;
    }
    disconnect(series, nullptr, this, nullptr);
    unregisterChildObject(series);
}

void ChartView::addReferenceLine(ReferenceLine* line) {
    if (!line) {
        return;
    }
    if (!line->parent()) {
        line->setParent(this);
    }
    registerChildObject(line, true);
}

void ChartView::removeReferenceLine(ReferenceLine* line) {
    if (!line) {
        return;
    }
    disconnect(line, nullptr, this, nullptr);
    unregisterChildObject(line);
}

QPointF ChartView::mapToData(int cellX, int cellY, ValueAxis* yAxis) const {
    ensureComputed(width(), height());
    const QRect& pr = m_layout.plotRect;
    if (pr.isEmpty()) {
        return {};
    }
    const double uX =
        pr.width() > 1 ? static_cast<double>(cellX - pr.x()) / static_cast<double>(pr.width() - 1)
                       : 0.0;
    const double uY = pr.height() > 1 ? 1.0 - static_cast<double>(cellY - pr.y()) /
                                                  static_cast<double>(pr.height() - 1)
                                      : 0.5;
    const auto& yt =
        (m_axisYRight && yAxis == m_axisYRight.data()) ? m_layout.yRightTicks : m_layout.yTicks;
    const double dataX = m_layout.xTicks.min + uX * (m_layout.xTicks.max - m_layout.xTicks.min);
    const double dataY = yt.min + uY * (yt.max - yt.min);
    return QPointF(dataX, dataY);
}

QPoint ChartView::mapToPlot(double x, double y, ValueAxis* yAxis) const {
    ensureComputed(width(), height());
    const QRect& pr = m_layout.plotRect;
    if (pr.isEmpty()) {
        return {};
    }
    const auto& yt =
        (m_axisYRight && yAxis == m_axisYRight.data()) ? m_layout.yRightTicks : m_layout.yTicks;
    return QPoint(mapXToCell(x, pr, m_layout.xTicks.min, m_layout.xTicks.max),
                  mapYToCell(y, pr, yt.min, yt.max));
}

Color ChartView::resolvedColorForSeries(const AbstractSeries* series,
                                        const ComputedLayout& layout) const {
    if (!series) {
        return Color::Default;
    }
    for (qsizetype i = 0; i < m_series.size(); ++i) {
        if (m_series[i].data() == series) {
            const int colorIdx = static_cast<size_t>(i) < layout.seriesColorBase.size()
                                     ? layout.seriesColorBase[static_cast<size_t>(i)]
                                     : static_cast<int>(i);
            if (series->kind() == AbstractSeries::Kind::Bar) {
                const auto* bar = static_cast<const BarSeries*>(series);
                int setIdx = colorIdx;
                for (const auto& bs : bar->rawBarSets()) {
                    if (!bs) {
                        continue;
                    }
                    if (bs->visible()) {
                        return Color::fromArgb32(detail::resolveSeriesArgb(bs->color(), setIdx));
                    }
                    ++setIdx;
                }
            }
            return Color::fromArgb32(detail::resolveSeriesArgb(series->color(), colorIdx));
        }
    }
    return Color::fromArgb32(detail::resolveSeriesArgb(series->color(), 0));
}

ChartView::SnapMode ChartView::resolveSnapMode(SnapMode requested,
                                               const ComputedLayout& layout) const {
    if (requested != SnapMode::SnapAuto) {
        return requested;
    }
    if (layout.xCategoryCount > 0 || layout.yCategoryCount > 0) {
        return SnapMode::NearestX;
    }
    bool hasContinuousMonotonic = false;
    bool hasScatter = false;
    for (const auto& s : m_series) {
        if (!s || !s->visible() || s->kind() == AbstractSeries::Kind::Bar) {
            continue;
        }
        if (!s->isMonotonicX()) {
            return SnapMode::NearestPoint;
        }
        if (s->kind() == AbstractSeries::Kind::Line &&
            static_cast<const LineSeries*>(s.data())->closed()) {
            return SnapMode::NearestPoint;
        }
        if (s->kind() == AbstractSeries::Kind::Scatter) {
            hasScatter = true;
        } else {
            hasContinuousMonotonic = true;
        }
    }
    if (hasScatter && !hasContinuousMonotonic) {
        return SnapMode::NearestPoint;
    }
    return SnapMode::NearestX;
}

ChartHit ChartView::pickIndex(int index, AbstractSeries* targetSeries) const {
    ChartHit res;
    ensureComputed(width(), height());
    const QRect& pr = m_layout.plotRect;
    if (index < 0 || pr.isEmpty()) {
        return res;
    }

    auto trySeries = [&](AbstractSeries* s) -> bool {
        if (!s || !s->visible()) {
            return false;
        }
        if (s->kind() == AbstractSeries::Kind::Bar) {
            const auto* bar = static_cast<const BarSeries*>(s);
            const int cats = bar->categoryCount();
            if (cats <= 0 || index >= cats) {
                return false;
            }
            double yVal = 0.0;
            QString setLabel;
            const auto& sets = bar->rawBarSets();
            if (!sets.isEmpty()) {
                for (const auto& bs : sets) {
                    if (bs && bs->visible() &&
                        index < static_cast<int>(bs->numericValues().size())) {
                        yVal = bs->numericValues()[static_cast<size_t>(index)];
                        setLabel = bs->label();
                        break;
                    }
                }
            } else if (index < bar->sampleCount()) {
                yVal = bar->sampleAt(index).y();
            }
            res.valid = true;
            res.series = s;
            res.seriesName = !setLabel.isEmpty() ? setLabel : s->name();
            res.index = index;
            res.x = static_cast<double>(index);
            res.y = yVal;
            res.color = resolvedColorForSeries(s, m_layout);
            res.isNearestX = true;
            if (bar->orientation() == Qt::Horizontal) {
                const int bandStart = pr.y() + (index * pr.height()) / std::max(1, cats);
                const int bandEnd = pr.y() + ((index + 1) * pr.height()) / std::max(1, cats);
                res.cellY = bandStart + std::max(0, (bandEnd - bandStart - 1) / 2);
                res.cellX =
                    std::clamp(mapXToCell(yVal, pr, m_layout.xTicks.min, m_layout.xTicks.max),
                               pr.x(), pr.x() + pr.width() - 1);
            } else {
                res.cellX = std::clamp(mapXToCell(static_cast<double>(index), pr,
                                                  m_layout.xTicks.min, m_layout.xTicks.max),
                                       pr.x(), pr.x() + pr.width() - 1);
                const auto& yt = (m_axisYRight && bar->axisY() == m_axisYRight)
                                     ? m_layout.yRightTicks
                                     : m_layout.yTicks;
                res.cellY = std::clamp(mapYToCell(yVal, pr, yt.min, yt.max), pr.y(),
                                       pr.y() + pr.height() - 1);
            }
            return true;
        }

        const int n = s->sampleCount();
        if (n <= 0 || index >= n) {
            return false;
        }
        const QPointF pt = s->sampleAt(index);
        if (!std::isfinite(pt.x()) || !std::isfinite(pt.y())) {
            return false;
        }
        const auto& yt =
            (m_axisYRight && s->axisY() == m_axisYRight) ? m_layout.yRightTicks : m_layout.yTicks;
        res.valid = true;
        res.series = s;
        res.seriesName = s->name();
        res.index = index;
        res.x = pt.x();
        res.y = pt.y();
        res.cellX = std::clamp(mapXToCell(pt.x(), pr, m_layout.xTicks.min, m_layout.xTicks.max),
                               pr.x(), pr.x() + pr.width() - 1);
        res.cellY =
            std::clamp(mapYToCell(pt.y(), pr, yt.min, yt.max), pr.y(), pr.y() + pr.height() - 1);
        res.color = resolvedColorForSeries(s, m_layout);
        res.isNearestX = (resolveSnapMode(SnapMode::SnapAuto, m_layout) == SnapMode::NearestX);
        return true;
    };

    if (targetSeries) {
        trySeries(targetSeries);
        return res;
    }

    for (const auto& s : m_series) {
        if (trySeries(s.data())) {
            return res;
        }
    }
    return res;
}

ChartHit ChartView::pick(int cellX, int cellY, SnapMode snapMode) const {
    ChartHit res;
    ensureComputed(width(), height());
    const QRect& pr = m_layout.plotRect;
    if (pr.isEmpty() || !pr.contains(cellX, cellY)) {
        return res;
    }

    const double uX =
        pr.width() > 1 ? static_cast<double>(cellX - pr.x()) / static_cast<double>(pr.width() - 1)
                       : 0.0;
    const double uY = pr.height() > 1 ? 1.0 - static_cast<double>(cellY - pr.y()) /
                                                  static_cast<double>(pr.height() - 1)
                                      : 0.5;
    const double dataX = m_layout.xTicks.min + uX * (m_layout.xTicks.max - m_layout.xTicks.min);
    const double dataY = m_layout.yTicks.min + uY * (m_layout.yTicks.max - m_layout.yTicks.min);

    const SnapMode mode = resolveSnapMode(snapMode, m_layout);

    if (m_layout.horizontalBars) {
        const int n = std::max(1, m_layout.yCategoryCount);
        const int catIdx = std::clamp(((cellY - pr.y()) * n) / std::max(1, pr.height()), 0, n - 1);
        return pickIndex(catIdx);
    }

    if (mode == SnapMode::NearestX) {
        double bestDist = std::numeric_limits<double>::infinity();
        for (const auto& s : m_series) {
            if (!s || !s->visible()) {
                continue;
            }
            if (s->kind() == AbstractSeries::Kind::Bar) {
                const int n = std::max(1, static_cast<const BarSeries*>(s.data())->categoryCount());
                const int catIdx =
                    std::clamp(((cellX - pr.x()) * n) / std::max(1, pr.width()), 0, n - 1);
                return pickIndex(catIdx, s.data());
            }
            const int bestI = s->nearestIndex(dataX);
            if (bestI >= 0) {
                const QPointF pt = s->sampleAt(bestI);
                const double dx = std::abs(pt.x() - dataX);
                if (dx < bestDist) {
                    bestDist = dx;
                    const auto& yt = (m_axisYRight && s->axisY() == m_axisYRight)
                                         ? m_layout.yRightTicks
                                         : m_layout.yTicks;
                    res.valid = true;
                    res.series = s.data();
                    res.seriesName = s->name();
                    res.index = bestI;
                    res.x = pt.x();
                    res.y = pt.y();
                    res.cellX =
                        std::clamp(mapXToCell(pt.x(), pr, m_layout.xTicks.min, m_layout.xTicks.max),
                                   pr.x(), pr.x() + pr.width() - 1);
                    res.cellY = std::clamp(mapYToCell(pt.y(), pr, yt.min, yt.max), pr.y(),
                                           pr.y() + pr.height() - 1);
                    res.color = resolvedColorForSeries(s.data(), m_layout);
                    res.isNearestX = true;
                }
            }
        }
        if (res.valid) {
            return res;
        }
    } else {
        double bestDistSq = std::numeric_limits<double>::infinity();
        for (const auto& s : m_series) {
            if (!s || !s->visible() || s->kind() == AbstractSeries::Kind::Bar) {
                continue;
            }
            const auto& yt = (m_axisYRight && s->axisY() == m_axisYRight) ? m_layout.yRightTicks
                                                                          : m_layout.yTicks;
            const int n = s->sampleCount();
            for (int i = 0; i < n; ++i) {
                const QPointF pt = s->sampleAt(i);
                if (!std::isfinite(pt.x()) || !std::isfinite(pt.y())) {
                    continue;
                }
                const int cx = mapXToCell(pt.x(), pr, m_layout.xTicks.min, m_layout.xTicks.max);
                const int cy = mapYToCell(pt.y(), pr, yt.min, yt.max);
                const double dx = static_cast<double>(cx - cellX);
                const double dy = static_cast<double>(cy - cellY) * 2.0; // aspect correction
                const double d2 = dx * dx + dy * dy;
                if (d2 < bestDistSq) {
                    bestDistSq = d2;
                    res.valid = true;
                    res.series = s.data();
                    res.seriesName = s->name();
                    res.index = i;
                    res.x = pt.x();
                    res.y = pt.y();
                    res.cellX = std::clamp(cx, pr.x(), pr.x() + pr.width() - 1);
                    res.cellY = std::clamp(cy, pr.y(), pr.y() + pr.height() - 1);
                    res.color = resolvedColorForSeries(s.data(), m_layout);
                    res.isNearestX = false;
                }
            }
        }
        if (res.valid) {
            return res;
        }
    }

    // Fallback: free cursor in data coordinates.
    res.valid = true;
    res.x = dataX;
    res.y = dataY;
    res.cellX = cellX;
    res.cellY = cellY;
    res.isNearestX = (mode == SnapMode::NearestX);
    return res;
}

void ChartView::setRenderMode(RenderMode mode) {
    if (m_renderMode == mode) {
        return;
    }
    m_renderMode = mode;
    emit renderModeChanged();
    markDirty();
}

void ChartView::setCellColorMode(CellColorMode mode) {
    if (m_cellColorMode == mode) {
        return;
    }
    m_cellColorMode = mode;
    emit cellColorModeChanged();
    markDirty();
}

void ChartView::setGridStyle(GridStyle style) {
    if (m_gridStyle == style) {
        return;
    }
    m_gridStyle = style;
    emit gridStyleChanged();
    markDirty();
}

void ChartView::invalidateComputed() {
    m_layoutDirty = true;
    markDirty(DirtyFlags(DirtyFlag::LayoutDirty) | DirtyFlag::SelfDirty);
}

void ChartView::registerChildObject(QObject* child, bool emitSignals) {
    if (!child) {
        return;
    }
    if (auto* series = qobject_cast<AbstractSeries*>(child)) {
        for (const auto& existing : m_series) {
            if (existing.data() == series) {
                return;
            }
        }
        m_series.append(series);
        auto onDataChanged = [this]() { invalidateComputed(); };
        auto onAppearanceChanged = [this]() { invalidateComputed(); };
        auto onLegendChanged = [this]() { notifyLegendUpdated(); };
        connect(series, &AbstractSeries::dataChanged, this, onDataChanged);
        connect(series, &AbstractSeries::appearanceChanged, this, onAppearanceChanged);
        connect(series, &AbstractSeries::legendChanged, this, onLegendChanged);
        if (auto* bar = qobject_cast<BarSeries*>(series)) {
            connect(bar, &BarSeries::barSetsChanged, this, [this]() {
                invalidateComputed();
                notifyLegendUpdated();
            });
        }
        connect(series, &QObject::destroyed, this,
                [this](QObject* obj) { unregisterChildObject(obj); });
        invalidateComputed();
        if (emitSignals) {
            emit seriesListChanged();
            notifyLegendUpdated();
        }
        return;
    }

    if (auto* refLine = qobject_cast<ReferenceLine*>(child)) {
        for (const auto& existing : m_referenceLines) {
            if (existing.data() == refLine) {
                return;
            }
        }
        m_referenceLines.append(refLine);
        auto onLayoutAffecting = [this]() { invalidateComputed(); };
        connect(refLine, &ReferenceLine::includeInRangeChanged, this, onLayoutAffecting);
        connect(refLine, &ReferenceLine::labelChanged, this, onLayoutAffecting);
        connect(refLine, &ReferenceLine::orientationChanged, this, onLayoutAffecting);
        connect(refLine, &ReferenceLine::axisChanged, this, onLayoutAffecting);
        auto onValueOrVis = [this, refPtr = QPointer<ReferenceLine>(refLine)]() {
            if (refPtr && refPtr->includeInRange()) {
                invalidateComputed();
            } else {
                markDirty();
            }
        };
        connect(refLine, &ReferenceLine::valueChanged, this, onValueOrVis);
        connect(refLine, &ReferenceLine::visibleChanged, this, onValueOrVis);
        auto onPaintOnly = [this]() { markDirty(); };
        connect(refLine, &ReferenceLine::colorChanged, this, onPaintOnly);
        connect(refLine, &ReferenceLine::dashedChanged, this, onPaintOnly);
        connect(refLine, &ReferenceLine::dimChanged, this, onPaintOnly);
        connect(refLine, &ReferenceLine::behindDataChanged, this, onPaintOnly);
        connect(refLine, &QObject::destroyed, this,
                [this](QObject* obj) { unregisterChildObject(obj); });
        invalidateComputed();
        if (emitSignals) {
            markDirty();
        }
    }
}

void ChartView::unregisterChildObject(QObject* child) {
    if (!child) {
        return;
    }
    const qsizetype beforeSeries = m_series.size();
    m_series.removeIf(
        [child](const QPointer<AbstractSeries>& p) { return !p || p.data() == child; });
    if (m_series.size() != beforeSeries) {
        invalidateComputed();
        emit seriesListChanged();
        notifyLegendUpdated();
    }

    const qsizetype beforeLines = m_referenceLines.size();
    m_referenceLines.removeIf(
        [child](const QPointer<ReferenceLine>& p) { return !p || p.data() == child; });
    if (m_referenceLines.size() != beforeLines) {
        invalidateComputed();
    }
}

void ChartView::componentComplete() {
    m_childrenDirty = true;
    syncChildren();
    invalidateComputed();
}

void ChartView::syncChildren(bool emitSignals) {
    if (!m_childrenDirty) {
        return;
    }
    m_childrenDirty = false;
    for (QObject* child : children()) {
        registerChildObject(child, emitSignals);
    }
}

void ChartView::childEvent(QChildEvent* event) {
    Item::childEvent(event);
    if (!event) {
        return;
    }
    if (event->type() == QEvent::ChildAdded || event->type() == QEvent::ChildPolished) {
        registerChildObject(event->child());
    } else if (event->type() == QEvent::ChildRemoved) {
        unregisterChildObject(event->child());
    }
}

void ChartView::updateLayout() {
    Item::updateLayout();
    syncChildren();
    const bool wasDirty = m_layoutDirty || m_layout.width != width() || m_layout.height != height();
    ensureComputed(width(), height());
    if (m_layout.plotRect != m_publishedPlotRect) {
        m_publishedPlotRect = m_layout.plotRect;
        emit plotRectChanged();
    }
    if (auto* xVal = qobject_cast<ValueAxis*>(m_axisX.data())) {
        xVal->setEffectiveRange(m_layout.xTicks.min, m_layout.xTicks.max);
    }
    if (auto* yVal = qobject_cast<ValueAxis*>(m_axisY.data())) {
        yVal->setEffectiveRange(m_layout.yTicks.min, m_layout.yTicks.max);
    }
    if (m_axisYRight) {
        m_axisYRight->setEffectiveRange(m_layout.yRightTicks.min, m_layout.yRightTicks.max);
    }
    if (wasDirty) {
        ++m_plotRevision;
        emit plotRevisionChanged();
    }
}

void ChartView::ensureComputed(int w, int h) const {
    if (!m_layoutDirty && m_layout.width == w && m_layout.height == h) {
        return;
    }
    m_layoutDirty = false;
    m_layout = ComputedLayout{};
    m_layout.width = w;
    m_layout.height = h;
    if (w <= 0 || h <= 0) {
        return;
    }

    // Precompute consistent default-palette color indices matching legendEntries()/legendModel().
    m_layout.seriesColorBase.resize(static_cast<size_t>(m_series.size()), 0);
    int runningColorIdx = 0;
    for (qsizetype i = 0; i < m_series.size(); ++i) {
        m_layout.seriesColorBase[static_cast<size_t>(i)] = runningColorIdx;
        if (m_series[i]) {
            runningColorIdx += seriesColorSlotCount(m_series[i].data());
        }
    }

    // Detect bar orientation and category axes.
    bool hasVerticalBars = false;
    bool hasHorizontalBars = false;
    int maxBarCats = 0;
    for (const auto& s : m_series) {
        if (!s || !s->visible() || s->kind() != AbstractSeries::Kind::Bar) {
            continue;
        }
        const auto* bar = static_cast<const BarSeries*>(s.data());
        maxBarCats = std::max(maxBarCats, bar->categoryCount());
        if (bar->orientation() == Qt::Horizontal) {
            hasHorizontalBars = true;
        } else {
            hasVerticalBars = true;
        }
    }
    m_layout.horizontalBars = hasHorizontalBars && !hasVerticalBars;

    const auto* xCatAxis = qobject_cast<const CategoryAxis*>(m_axisX.data());
    const auto* xValAxis = qobject_cast<const ValueAxis*>(m_axisX.data());
    const auto* yCatAxis = qobject_cast<const CategoryAxis*>(m_axisY.data());
    const auto* yValAxis = qobject_cast<const ValueAxis*>(m_axisY.data());
    const auto* yRightAxis = m_axisYRight.data();

    m_layout.xIsCategory = (xCatAxis != nullptr);
    m_layout.yIsCategory = (yCatAxis != nullptr) || m_layout.horizontalBars;

    if (m_layout.xIsCategory) {
        m_layout.xCategoryCount =
            std::max(static_cast<int>(xCatAxis->categories().size()), maxBarCats);
    } else if (hasVerticalBars) {
        m_layout.xCategoryCount = maxBarCats;
    }
    if (m_layout.yIsCategory) {
        const int axisCats = yCatAxis ? static_cast<int>(yCatAxis->categories().size()) : 0;
        m_layout.yCategoryCount = std::max(axisCats, maxBarCats);
    }

    // Aggregate data bounds for X, left Y, and right Y.
    double dataMinX = std::numeric_limits<double>::infinity();
    double dataMaxX = -std::numeric_limits<double>::infinity();
    bool hasDataX = false;

    double dataMinY = std::numeric_limits<double>::infinity();
    double dataMaxY = -std::numeric_limits<double>::infinity();
    bool hasDataY = false;

    double dataMinYR = std::numeric_limits<double>::infinity();
    double dataMaxYR = -std::numeric_limits<double>::infinity();
    bool hasDataYR = false;

    for (const auto& s : m_series) {
        if (!s || !s->visible()) {
            continue;
        }
        if (s->kind() == AbstractSeries::Kind::Bar) {
            const auto* bar = static_cast<const BarSeries*>(s.data());
            double bMin = 0.0;
            double bMax = 0.0;
            if (bar->valueRange(bMin, bMax)) {
                if (bar->orientation() == Qt::Horizontal) {
                    dataMinX = std::min(dataMinX, bMin);
                    dataMaxX = std::max(dataMaxX, bMax);
                    hasDataX = true;
                } else if (yRightAxis && bar->axisY() == yRightAxis) {
                    dataMinYR = std::min(dataMinYR, bMin);
                    dataMaxYR = std::max(dataMaxYR, bMax);
                    hasDataYR = true;
                } else {
                    dataMinY = std::min(dataMinY, bMin);
                    dataMaxY = std::max(dataMaxY, bMax);
                    hasDataY = true;
                }
            }
            continue;
        }

        double sMinX = 0.0;
        double sMaxX = 0.0;
        double sMinY = 0.0;
        double sMaxY = 0.0;
        if (s->finiteBounds(sMinX, sMaxX, sMinY, sMaxY)) {
            dataMinX = std::min(dataMinX, sMinX);
            dataMaxX = std::max(dataMaxX, sMaxX);
            hasDataX = true;

            if (yRightAxis && s->axisY() == yRightAxis) {
                dataMinYR = std::min(dataMinYR, sMinY);
                dataMaxYR = std::max(dataMaxYR, sMaxY);
                hasDataYR = true;
            } else {
                dataMinY = std::min(dataMinY, sMinY);
                dataMaxY = std::max(dataMaxY, sMaxY);
                hasDataY = true;
            }
        }
    }

    // Opt-in ReferenceLine range participation.
    for (const auto& refPtr : m_referenceLines) {
        if (!refPtr || !refPtr->visible() || !refPtr->includeInRange() ||
            !std::isfinite(refPtr->value())) {
            continue;
        }
        const double v = refPtr->value();
        if (refPtr->orientation() == Qt::Horizontal) {
            if (yRightAxis && refPtr->axis() == yRightAxis) {
                dataMinYR = std::min(dataMinYR, v);
                dataMaxYR = std::max(dataMaxYR, v);
                hasDataYR = true;
            } else {
                dataMinY = std::min(dataMinY, v);
                dataMaxY = std::max(dataMaxY, v);
                hasDataY = true;
            }
        } else {
            dataMinX = std::min(dataMinX, v);
            dataMaxX = std::max(dataMaxX, v);
            hasDataX = true;
        }
    }

    auto resolveValueAxis = [](const ValueAxis* axis, bool hasData, double dMin, double dMax) {
        if (!axis) {
            return detail::computeAxisTicks(hasData ? dMin : 0.0, hasData ? dMax : 1.0, 5, true,
                                            false, false);
        }
        if (!axis->autoRange()) {
            return detail::computeAxisTicks(axis->min(), axis->max(), axis->tickCount(),
                                            axis->niceBounds(), true, true);
        }
        if (axis->windowSpan() > 0.0 && !axis->hasExplicitMin() && !axis->hasExplicitMax()) {
            const double hi = hasData ? dMax : axis->windowSpan();
            const double lo = hi - axis->windowSpan();
            return detail::computeAxisTicks(lo, hi, axis->tickCount(), false, true, true);
        }
        const double rawMin = axis->hasExplicitMin() ? axis->min() : (hasData ? dMin : 0.0);
        const double rawMax = axis->hasExplicitMax() ? axis->max() : (hasData ? dMax : 1.0);
        return detail::computeAxisTicks(rawMin, rawMax, axis->tickCount(), axis->niceBounds(),
                                        axis->hasExplicitMin(), axis->hasExplicitMax());
    };

    if (m_layout.xIsCategory || hasVerticalBars) {
        const int n = std::max(1, m_layout.xCategoryCount);
        m_layout.xTicks.min = -0.5;
        m_layout.xTicks.max = static_cast<double>(n) - 0.5;
        m_layout.xTicks.step = 1.0;
        m_layout.xTicks.values.reserve(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) {
            m_layout.xTicks.values.push_back(static_cast<double>(i));
        }
    } else {
        m_layout.xTicks = resolveValueAxis(xValAxis, hasDataX, dataMinX, dataMaxX);
    }

    if (m_layout.yIsCategory) {
        const int n = std::max(1, m_layout.yCategoryCount);
        m_layout.yTicks.min = -0.5;
        m_layout.yTicks.max = static_cast<double>(n) - 0.5;
        m_layout.yTicks.step = 1.0;
        m_layout.yTicks.values.reserve(static_cast<size_t>(n));
        for (int i = 0; i < n; ++i) {
            m_layout.yTicks.values.push_back(static_cast<double>(i));
        }
    } else {
        m_layout.yTicks = resolveValueAxis(yValAxis, hasDataY, dataMinY, dataMaxY);
    }

    if (yRightAxis) {
        m_layout.yRightTicks = resolveValueAxis(yRightAxis, hasDataYR, dataMinYR, dataMaxYR);
    }

    // Measure axis chrome margins with graceful tiny-viewport fallback.
    m_layout.showLeftY = m_axisY && m_axisY->visible();
    m_layout.showRightY = m_axisYRight && m_axisYRight->visible();
    m_layout.showBottomX = m_axisX && m_axisX->visible();

    const bool hasLeftYTitle = m_layout.showLeftY && !m_axisY->title().isEmpty();
    const bool hasRightYTitle = m_layout.showRightY && !m_axisYRight->title().isEmpty();
    m_layout.hasTopRow = (!m_title.isEmpty() || hasLeftYTitle || hasRightYTitle) && h >= 4;
    const int topMargin = m_layout.hasTopRow ? 1 : 0;

    // Pre-format Y labels once and retain them for paintAxes().
    std::vector<QString> formattedLeftLabels;
    std::vector<int> formattedLeftWidths;
    int leftCols = 0;
    if (m_layout.showLeftY && w >= 8) {
        m_layout.showLeftSpine = m_axisY->showAxisLine();
        if (m_axisY->showLabels() && w >= 14) {
            int maxW = 0;
            if (yCatAxis) {
                formattedLeftLabels.reserve(static_cast<size_t>(m_layout.yCategoryCount));
                formattedLeftWidths.reserve(static_cast<size_t>(m_layout.yCategoryCount));
                for (int i = 0; i < m_layout.yCategoryCount; ++i) {
                    QString lbl = categoryLabelAt(yCatAxis, i);
                    const int lw = UnicodeText::displayWidth(lbl);
                    maxW = std::max(maxW, lw);
                    formattedLeftLabels.push_back(std::move(lbl));
                    formattedLeftWidths.push_back(lw);
                }
                if (yCatAxis->maxLabelWidth() > 0) {
                    maxW = std::min(maxW, yCatAxis->maxLabelWidth());
                }
                maxW = std::min(maxW, std::max(4, w / 3));
            } else if (yValAxis) {
                formattedLeftLabels.reserve(m_layout.yTicks.values.size());
                formattedLeftWidths.reserve(m_layout.yTicks.values.size());
                for (double v : m_layout.yTicks.values) {
                    QString lbl = detail::formatNumber(v, yValAxis->labelFormat(),
                                                       yValAxis->suffix(), m_layout.yTicks.step);
                    const int lw = UnicodeText::displayWidth(lbl);
                    maxW = std::max(maxW, lw);
                    formattedLeftLabels.push_back(std::move(lbl));
                    formattedLeftWidths.push_back(lw);
                }
                if (yValAxis->labelWidth() > 0) {
                    maxW = yValAxis->labelWidth();
                } else {
                    maxW = std::min(maxW, std::max(4, w / 3));
                }
            }
            if (maxW > 0) {
                m_layout.showLeftLabels = true;
                m_layout.leftLabelWidth = maxW;
                leftCols += maxW + 1;
            }
        }
        if (m_layout.showLeftSpine) {
            leftCols += 1;
        }
    }

    std::vector<QString> formattedRightLabels;
    std::vector<int> formattedRightWidths;
    int rightCols = 0;
    if (m_layout.showRightY && w - leftCols >= 12) {
        m_layout.showRightSpine = m_axisYRight->showAxisLine();
        if (m_axisYRight->showLabels() && w - leftCols >= 18) {
            int maxW = 0;
            formattedRightLabels.reserve(m_layout.yRightTicks.values.size());
            formattedRightWidths.reserve(m_layout.yRightTicks.values.size());
            for (double v : m_layout.yRightTicks.values) {
                QString lbl =
                    detail::formatNumber(v, m_axisYRight->labelFormat(), m_axisYRight->suffix(),
                                         m_layout.yRightTicks.step);
                const int lw = UnicodeText::displayWidth(lbl);
                maxW = std::max(maxW, lw);
                formattedRightLabels.push_back(std::move(lbl));
                formattedRightWidths.push_back(lw);
            }
            if (m_axisYRight->labelWidth() > 0) {
                maxW = m_axisYRight->labelWidth();
            } else {
                maxW = std::min(maxW, std::max(4, (w - leftCols) / 3));
            }
            if (maxW > 0) {
                m_layout.showRightLabels = true;
                m_layout.rightLabelWidth = maxW;
                rightCols += maxW + 1;
            }
        }
        if (m_layout.showRightSpine) {
            rightCols += 1;
        }
    }

    int bottomRows = 0;
    if (m_layout.showBottomX && h - topMargin >= 4) {
        m_layout.showBottomSpine = m_axisX->showAxisLine();
        if (m_layout.showBottomSpine) {
            bottomRows += 1;
        }
        if (m_axisX->showLabels() && h - topMargin - bottomRows >= 3) {
            m_layout.showBottomLabels = true;
            bottomRows += 1;
        }
        if (!m_axisX->title().isEmpty() && h - topMargin - bottomRows >= 4) {
            m_layout.showBottomTitle = true;
            bottomRows += 1;
        }
    }

    const int plotW = std::max(0, w - leftCols - rightCols);
    const int plotH = std::max(0, h - topMargin - bottomRows);
    m_layout.plotRect = QRect(leftCols, topMargin, plotW, plotH);
    const QRect& pr = m_layout.plotRect;
    if (pr.isEmpty()) {
        return;
    }

    // Precompute header row texts (chart title + optional left/right Y axis titles).
    if (m_layout.hasTopRow) {
        int titleMinX = 0;
        int titleMaxX = w;
        if (!m_title.isEmpty()) {
            int tw = 0;
            m_layout.elidedTitle = detail::elideLabel(m_title, w, &tw);
            m_layout.titleX = std::max(0, (w - tw) / 2);
            titleMinX = m_layout.titleX;
            titleMaxX = m_layout.titleX + tw;
        }
        if (hasLeftYTitle) {
            const int avail = !m_title.isEmpty() ? std::max(0, titleMinX - 1) : (w / 2);
            if (avail > 0) {
                int lw = 0;
                m_layout.elidedLeftYTitle = detail::elideLabel(m_axisY->title(), avail, &lw);
                m_layout.leftYTitleX = 0;
            }
        }
        if (hasRightYTitle) {
            const int avail = !m_title.isEmpty() ? std::max(0, w - titleMaxX - 1) : (w / 2);
            if (avail > 0) {
                int rw = 0;
                m_layout.elidedRightYTitle = detail::elideLabel(m_axisYRight->title(), avail, &rw);
                m_layout.rightYTitleX = std::max(0, w - rw);
            }
        }
    }

    // Precompute final positioned & elided left Y labels.
    if (m_layout.showLeftLabels && m_layout.leftLabelWidth > 0) {
        if (m_layout.yIsCategory) {
            const int n = std::max(1, m_layout.yCategoryCount);
            m_layout.leftLabels.reserve(static_cast<size_t>(n));
            for (int c = 0; c < n; ++c) {
                const int bandStart = pr.y() + (c * pr.height()) / n;
                const int bandEnd = pr.y() + ((c + 1) * pr.height()) / n;
                const int ly = bandStart + std::max(0, (bandEnd - bandStart - 1) / 2);
                const QString raw = c < static_cast<int>(formattedLeftLabels.size())
                                        ? formattedLeftLabels[static_cast<size_t>(c)]
                                        : categoryLabelAt(yCatAxis, c);
                int lw = 0;
                QString elided = detail::elideLabel(raw, m_layout.leftLabelWidth, &lw);
                m_layout.leftLabels.push_back(
                    {ly, std::max(0, m_layout.leftLabelWidth - lw), std::move(elided)});
            }
        } else if (yValAxis) {
            int lastPaintedRow = -100;
            const size_t n = m_layout.yTicks.values.size();
            m_layout.leftLabels.reserve(n);
            for (size_t ri = n; ri-- > 0;) {
                const int ly = mapYToCell(m_layout.yTicks.values[ri], pr, m_layout.yTicks.min,
                                          m_layout.yTicks.max);
                if (ly < pr.y() || ly >= pr.y() + pr.height() ||
                    std::abs(ly - lastPaintedRow) < 1) {
                    continue;
                }
                if (lastPaintedRow >= 0 && std::abs(ly - lastPaintedRow) < 2 && pr.height() > 2 &&
                    ri != 0) {
                    continue;
                }
                lastPaintedRow = ly;
                int lw = formattedLeftWidths[ri];
                QString lbl = formattedLeftLabels[ri];
                if (lw > m_layout.leftLabelWidth) {
                    lbl = detail::elideLabel(lbl, m_layout.leftLabelWidth, &lw);
                }
                m_layout.leftLabels.push_back(
                    {ly, std::max(0, m_layout.leftLabelWidth - lw), std::move(lbl)});
            }
        }
    }

    // Precompute final positioned & elided right Y labels.
    if (m_layout.showRightLabels && m_layout.rightLabelWidth > 0 && m_axisYRight) {
        const int spineX = pr.x() + pr.width();
        const int labelStartX = spineX + (m_layout.showRightSpine ? 2 : 1);
        int lastPaintedRow = -100;
        const size_t n = m_layout.yRightTicks.values.size();
        m_layout.rightLabels.reserve(n);
        for (size_t ri = n; ri-- > 0;) {
            const int ly = mapYToCell(m_layout.yRightTicks.values[ri], pr, m_layout.yRightTicks.min,
                                      m_layout.yRightTicks.max);
            if (ly < pr.y() || ly >= pr.y() + pr.height()) {
                continue;
            }
            if (lastPaintedRow >= 0 && std::abs(ly - lastPaintedRow) < 2 && pr.height() > 2 &&
                ri != 0) {
                continue;
            }
            lastPaintedRow = ly;
            QString lbl = formattedRightLabels[ri];
            if (formattedRightWidths[ri] > m_layout.rightLabelWidth) {
                lbl = detail::elideLabel(lbl, m_layout.rightLabelWidth);
            }
            m_layout.rightLabels.push_back({ly, labelStartX, std::move(lbl)});
        }
    }

    // Precompute final positioned & elided bottom X labels + X title.
    if (m_layout.showBottomLabels) {
        if (m_layout.xIsCategory || m_layout.xCategoryCount > 0) {
            const int n = std::max(1, m_layout.xCategoryCount);
            m_layout.bottomLabels.reserve(static_cast<size_t>(n));
            int lastRight = -1;
            for (int c = 0; c < n; ++c) {
                const int bandStart = pr.x() + (c * pr.width()) / n;
                const int bandEnd = pr.x() + ((c + 1) * pr.width()) / n;
                const int bandW = std::max(1, bandEnd - bandStart);
                const int maxCol = (xCatAxis && xCatAxis->maxLabelWidth() > 0)
                                       ? std::min(bandW, xCatAxis->maxLabelWidth())
                                       : bandW;
                int lw = 0;
                QString lbl = detail::elideLabel(categoryLabelAt(xCatAxis, c), maxCol, &lw);
                const int lx = bandStart + std::max(0, (bandW - lw) / 2);
                if (lx <= lastRight) {
                    continue;
                }
                m_layout.bottomLabels.push_back({-1, lx, std::move(lbl)});
                lastRight = lx + lw;
            }
        } else if (xValAxis) {
            const size_t n = m_layout.xTicks.values.size();
            m_layout.bottomLabels.reserve(n);
            int lastRight = -2;
            for (size_t i = 0; i < n; ++i) {
                const double v = m_layout.xTicks.values[i];
                const int tickX = mapXToCell(v, pr, m_layout.xTicks.min, m_layout.xTicks.max);
                QString lbl = detail::formatNumber(v, xValAxis->labelFormat(), xValAxis->suffix(),
                                                   m_layout.xTicks.step);
                const int lw = UnicodeText::displayWidth(lbl);
                int lx = tickX - lw / 2;
                if (i == 0) {
                    lx = std::max(pr.x(), lx);
                } else if (i + 1 == n) {
                    lx = std::min(pr.x() + pr.width() - lw, lx);
                }
                lx = std::clamp(lx, pr.x(), std::max(pr.x(), pr.x() + pr.width() - lw));
                if (lx <= lastRight) {
                    continue;
                }
                m_layout.bottomLabels.push_back({tickX, lx, std::move(lbl)});
                lastRight = lx + lw;
            }
        }
    }

    if (m_layout.showBottomTitle && m_axisX) {
        int tw = 0;
        m_layout.elidedXTitle = detail::elideLabel(m_axisX->title(), pr.width(), &tw);
        m_layout.xTitleX = pr.x() + std::max(0, (pr.width() - tw) / 2);
    }

    // Precompute ReferenceLine label widths to keep paintReferenceLines() allocation-free.
    m_layout.refLineLabels.resize(static_cast<size_t>(m_referenceLines.size()));
    for (qsizetype i = 0; i < m_referenceLines.size(); ++i) {
        const auto& refPtr = m_referenceLines[i];
        if (!refPtr || refPtr->label().isEmpty()) {
            continue;
        }
        CachedRefLineLabel& cached = m_layout.refLineLabels[static_cast<size_t>(i)];
        cached.tag = (refPtr->orientation() == Qt::Horizontal)
                         ? (QLatin1Char(' ') + refPtr->label() + QLatin1Char(' '))
                         : refPtr->label();
        cached.width = UnicodeText::displayWidth(cached.tag);
    }
}

void ChartView::ensureScratchCapacity(int plotW, int plotH) const {
    const size_t cells =
        static_cast<size_t>(std::max(0, plotW)) * static_cast<size_t>(std::max(0, plotH));
    if (m_renderMode == RenderMode::Braille) {
        if (m_brailleBits.size() < cells) {
            m_brailleBits.resize(cells);
            m_brailleColors.resize(cells);
            m_brailleDim.resize(cells);
        }
        std::fill_n(m_brailleBits.begin(), cells, 0);
        if (m_cellColorMode == CellColorMode::Average && m_brailleAccum.size() < cells) {
            m_brailleAccum.resize(cells);
        }
    } else {
        const size_t subs = cells * 2;
        if (m_halfSet.size() < subs) {
            m_halfSet.resize(subs);
            m_halfColors.resize(subs);
            m_halfDim.resize(subs);
        }
        std::fill_n(m_halfSet.begin(), subs, 0);
    }
}

void ChartView::plotSubpixel(int px, int py, int plotW, int plotH, uint32_t argb, bool dim) const {
    if (plotW <= 0 || plotH <= 0) {
        return;
    }
    if (m_renderMode == RenderMode::Braille) {
        const int pixW = plotW * braille::DotsX;
        const int pixH = plotH * braille::DotsY;
        if (px < 0 || px >= pixW || py < 0 || py >= pixH) {
            return;
        }
        const int cx = px / braille::DotsX;
        const int cy = py / braille::DotsY;
        const size_t idx =
            static_cast<size_t>(cy) * static_cast<size_t>(plotW) + static_cast<size_t>(cx);
        const uint8_t prevBits = m_brailleBits[idx];
        m_brailleBits[idx] = prevBits | braille::dotMask(px % braille::DotsX, py % braille::DotsY);
        if (m_cellColorMode == CellColorMode::Average) {
            auto& acc = m_brailleAccum[idx];
            if (prevBits == 0) {
                acc = CellAccumulator{};
                m_brailleColors[idx] = Color::DefaultTag;
            }
            if (!Color::isDefault(argb) && !Color::isTransparent(argb)) {
                const uint32_t rgb = Color::toArgb(argb);
                if ((rgb >> 24) != 0) {
                    acc.r += (rgb >> 16) & 0xFFU;
                    acc.g += (rgb >> 8) & 0xFFU;
                    acc.b += rgb & 0xFFU;
                    ++acc.count;
                }
            }
            m_brailleColors[idx] = argb;
        } else {
            m_brailleColors[idx] = argb;
        }
        m_brailleDim[idx] = dim ? 1 : 0;
    } else {
        const int pixW = plotW * half_block::SubpixelsX;
        const int pixH = plotH * half_block::SubpixelsY;
        if (px < 0 || px >= pixW || py < 0 || py >= pixH) {
            return;
        }
        const int cx = px;
        const int cy = py / 2;
        const int sub = py % 2;
        const size_t idx =
            (static_cast<size_t>(cy) * static_cast<size_t>(plotW) + static_cast<size_t>(cx)) * 2 +
            static_cast<size_t>(sub);
        m_halfSet[idx] = 1;
        m_halfColors[idx] = argb;
        m_halfDim[idx] = dim ? 1 : 0;
    }
}

void ChartView::drawSubpixelLine(int x0, int y0, int x1, int y1, int plotW, int plotH,
                                 uint32_t argb, bool dim, const uint32_t* gradLut, int lutSize,
                                 bool lutHorizontal) const {
    int dx = std::abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;

    while (true) {
        const uint32_t c = lutColorAt(gradLut, lutSize, lutHorizontal, x0, y0, argb);
        plotSubpixel(x0, y0, plotW, plotH, c, dim);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void ChartView::paintGrid(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                          const ComputedLayout& layout) const {
    if (m_gridStyle == GridStyle::NoGrid || layout.plotRect.isEmpty()) {
        return;
    }
    const QRect& pr = layout.plotRect;
    const bool drawHGrid =
        m_axisY && m_axisY->visible() && m_axisY->showGrid() && !layout.yIsCategory;
    const bool drawVGrid =
        m_axisX && m_axisX->visible() && m_axisX->showGrid() && !layout.xIsCategory;

    const uint32_t hColor =
        m_axisY ? Color::resolve(m_axisY->gridColor(), Color::DefaultTag) : Color::DefaultTag;
    const TextAttribute hAttr =
        (m_axisY && m_axisY->dimGrid()) ? TextAttribute::Dim : TextAttribute::None;

    const uint32_t vColor =
        m_axisX ? Color::resolve(m_axisX->gridColor(), Color::DefaultTag) : Color::DefaultTag;
    const TextAttribute vAttr =
        (m_axisX && m_axisX->dimGrid()) ? TextAttribute::Dim : TextAttribute::None;

    if (m_gridStyle == GridStyle::Dots) {
        if (drawHGrid) {
            for (double v : layout.yTicks.values) {
                const int ly = mapYToCell(v, pr, layout.yTicks.min, layout.yTicks.max);
                if (ly < pr.y() || ly >= pr.y() + pr.height()) {
                    continue;
                }
                for (int lx = pr.x(); lx < pr.x() + pr.width(); lx += 2) {
                    detail::putClippedCell(buffer, absX + lx, absY + ly, detail::glyphs::MiddleDot,
                                           clip, hColor, Color::DefaultTag, hAttr);
                }
            }
        }
        if (drawVGrid) {
            for (double v : layout.xTicks.values) {
                const int lx = mapXToCell(v, pr, layout.xTicks.min, layout.xTicks.max);
                if (lx < pr.x() || lx >= pr.x() + pr.width()) {
                    continue;
                }
                for (int ly = pr.y(); ly < pr.y() + pr.height(); ly += 2) {
                    detail::putClippedCell(buffer, absX + lx, absY + ly, detail::glyphs::MiddleDot,
                                           clip, vColor, Color::DefaultTag, vAttr);
                }
            }
        }
    } else if (m_gridStyle == GridStyle::Lines) {
        if (drawHGrid) {
            for (double v : layout.yTicks.values) {
                const int ly = mapYToCell(v, pr, layout.yTicks.min, layout.yTicks.max);
                if (ly < pr.y() || ly >= pr.y() + pr.height()) {
                    continue;
                }
                detail::fillClippedRect(buffer, absX + pr.x(), absY + ly, pr.width(), 1,
                                        detail::glyphs::DashH, clip, hColor, Color::DefaultTag,
                                        hAttr);
            }
        }
        if (drawVGrid) {
            for (double v : layout.xTicks.values) {
                const int lx = mapXToCell(v, pr, layout.xTicks.min, layout.xTicks.max);
                if (lx < pr.x() || lx >= pr.x() + pr.width()) {
                    continue;
                }
                detail::fillClippedRect(buffer, absX + lx, absY + pr.y(), 1, pr.height(),
                                        detail::glyphs::DashV, clip, vColor, Color::DefaultTag,
                                        vAttr);
            }
        }
    }
}

void ChartView::paintBarSeries(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                               const ComputedLayout& layout) const {
    const QRect& pr = layout.plotRect;
    if (pr.isEmpty()) {
        return;
    }

    struct BarSetView {
        uint32_t color = Color::DefaultTag;
        Gradient* gradient = nullptr;
        const BarSet* barSet = nullptr;
    };

    std::vector<BarSetView> sets;
    const auto* yValAxis = qobject_cast<const ValueAxis*>(m_axisY.data());
    const auto* xValAxis = qobject_cast<const ValueAxis*>(m_axisX.data());

    for (qsizetype sIdx = 0; sIdx < m_series.size(); ++sIdx) {
        const auto& s = m_series[sIdx];
        if (!s || !s->visible() || s->kind() != AbstractSeries::Kind::Bar) {
            continue;
        }
        const int baseColorIdx = static_cast<size_t>(sIdx) < layout.seriesColorBase.size()
                                     ? layout.seriesColorBase[static_cast<size_t>(sIdx)]
                                     : static_cast<int>(sIdx);
        const auto* bar = static_cast<const BarSeries*>(s.data());
        const auto& rawSets = bar->rawBarSets();

        sets.clear();
        if (!rawSets.isEmpty()) {
            int setColorIdx = baseColorIdx;
            for (const auto& bsPtr : rawSets) {
                if (!bsPtr) {
                    continue;
                }
                if (bsPtr->visible()) {
                    sets.push_back({detail::resolveSeriesArgb(bsPtr->color(), setColorIdx),
                                    bsPtr->gradient(), bsPtr.data()});
                }
                ++setColorIdx;
            }
        } else {
            sets.push_back(
                {detail::resolveSeriesArgb(bar->color(), baseColorIdx), bar->gradient(), nullptr});
        }

        if (sets.empty()) {
            continue;
        }

        auto valueFor = [&](const BarSetView& es, int c, double& outVal) -> bool {
            if (es.barSet) {
                const auto& vals = es.barSet->numericValues();
                if (c >= 0 && c < static_cast<int>(vals.size()) &&
                    std::isfinite(vals[static_cast<size_t>(c)])) {
                    outVal = vals[static_cast<size_t>(c)];
                    return true;
                }
                return false;
            }
            if (c >= 0 && c < bar->sampleCount()) {
                const double v = bar->sampleAt(c).y();
                if (std::isfinite(v)) {
                    outVal = v;
                    return true;
                }
            }
            return false;
        };

        const int catCount =
            std::max(1, bar->orientation() == Qt::Horizontal ? layout.yCategoryCount
                                                             : layout.xCategoryCount);
        const TextAttribute barAttr = bar->dim() ? TextAttribute::Dim : TextAttribute::None;

        if (bar->orientation() == Qt::Vertical) {
            const bool rightAxis = (m_axisYRight && bar->axisY() == m_axisYRight);
            const auto& yTicks = rightAxis ? layout.yRightTicks : layout.yTicks;
            const ValueAxis* valAxis = rightAxis ? m_axisYRight.data() : yValAxis;
            const QString valFmt = !bar->valueFormat().isEmpty()
                                       ? bar->valueFormat()
                                       : (valAxis ? valAxis->labelFormat() : QString());
            const QString valSfx = !bar->valueSuffix().isEmpty()
                                       ? bar->valueSuffix()
                                       : (valAxis ? valAxis->suffix() : QString());

            const double yMin = yTicks.min;
            const double yMax = yTicks.max;
            const double ySpan = std::max(1e-12, yMax - yMin);
            const double zeroVal = std::clamp(0.0, yMin, yMax);
            const int numSets = static_cast<int>(sets.size());

            auto paintVertSpan = [&](int bx, int bw, double loVal, double hiVal,
                                     const BarSetView& es) {
                const double f0 =
                    std::clamp((loVal - yMin) / ySpan, 0.0, 1.0) * static_cast<double>(pr.height());
                const double f1 =
                    std::clamp((hiVal - yMin) / ySpan, 0.0, 1.0) * static_cast<double>(pr.height());
                const int rowStart = static_cast<int>(std::floor(f0));
                const int fullTop = static_cast<int>(std::floor(f1));
                const int fracEighths = static_cast<int>(std::lround((f1 - fullTop) * 8.0));

                const int rEnd = std::min(fullTop, pr.height());
                if (rEnd > rowStart) {
                    if (!es.gradient || es.gradient->stopsList().isEmpty()) {
                        const int topCellY = pr.y() + pr.height() - rEnd;
                        detail::fillClippedRect(buffer, absX + bx, absY + topCellY, bw,
                                                rEnd - rowStart, detail::VerticalBlocks[8], clip,
                                                es.color, Color::DefaultTag, barAttr);
                    } else {
                        for (int r = rowStart; r < rEnd; ++r) {
                            const int cellY = pr.y() + pr.height() - 1 - r;
                            const double t = pr.height() > 1
                                                 ? 1.0 - static_cast<double>(r) /
                                                             static_cast<double>(pr.height() - 1)
                                                 : 0.0;
                            const uint32_t cellColor = es.gradient->colorArgbAt(t);
                            detail::fillClippedRect(buffer, absX + bx, absY + cellY, bw, 1,
                                                    detail::VerticalBlocks[8], clip, cellColor,
                                                    Color::DefaultTag, barAttr);
                        }
                    }
                }
                if (fracEighths > 0 && fullTop < pr.height()) {
                    const int cellY = pr.y() + pr.height() - 1 - fullTop;
                    const uint32_t cellColor =
                        (es.gradient && !es.gradient->stopsList().isEmpty())
                            ? es.gradient->colorArgbAt(
                                  pr.height() > 1 ? 1.0 - static_cast<double>(fullTop) /
                                                              static_cast<double>(pr.height() - 1)
                                                  : 0.0)
                            : es.color;
                    detail::fillClippedRect(
                        buffer, absX + bx, absY + cellY, bw, 1,
                        detail::VerticalBlocks[static_cast<size_t>(std::clamp(fracEighths, 1, 8))],
                        clip, cellColor, Color::DefaultTag, barAttr);
                }
            };

            for (int c = 0; c < catCount; ++c) {
                const int bandStart = pr.x() + (c * pr.width()) / catCount;
                const int bandEnd = pr.x() + ((c + 1) * pr.width()) / catCount;
                const int bandW = std::max(1, bandEnd - bandStart);
                const int usableW = std::max(1, bandW - (bandW > 2 ? bar->groupSpacing() : 0));

                if (bar->mode() == BarSeries::Mode::Stacked) {
                    const int bw =
                        bar->barWidth() > 0 ? std::min(bar->barWidth(), usableW) : usableW;
                    const int bx = bandStart + (bandW - bw) / 2;
                    double accPos = zeroVal;
                    double accNeg = zeroVal;
                    bool hasPos = false;
                    bool hasNeg = false;
                    for (int si = 0; si < numSets; ++si) {
                        const auto& es = sets[static_cast<size_t>(si)];
                        double v = 0.0;
                        if (!valueFor(es, c, v) || v == 0.0) {
                            continue;
                        }
                        if (v > 0.0) {
                            const double v0 = accPos;
                            const double v1 = accPos + v;
                            accPos = v1;
                            hasPos = true;
                            paintVertSpan(bx, bw, v0, v1, es);
                        } else {
                            const double v1 = accNeg;
                            const double v0 = accNeg + v;
                            accNeg = v0;
                            hasNeg = true;
                            paintVertSpan(bx, bw, v0, v1, es);
                        }
                    }

                    if (bar->showValues() && (hasPos || hasNeg)) {
                        const double totalVal = (accPos - zeroVal) + (accNeg - zeroVal);
                        const double fTop = std::clamp((accPos - yMin) / ySpan, 0.0, 1.0) *
                                            static_cast<double>(pr.height());
                        const int labelY = std::max(pr.y(), pr.y() + pr.height() - 1 -
                                                                static_cast<int>(std::ceil(fTop)));
                        const QString lbl = detail::formatNumber(totalVal, valFmt, valSfx);
                        const int lw = UnicodeText::displayWidth(lbl);
                        const int lx = std::clamp(bx + (bw - lw) / 2, pr.x(),
                                                  std::max(pr.x(), pr.x() + pr.width() - lw));
                        detail::writeClippedText(buffer, absX + lx, absY + labelY, lbl, clip,
                                                 Color::DefaultTag, Color::DefaultTag,
                                                 TextAttribute::Bold);
                    }
                } else {
                    const int spacing = (usableW >= numSets * 2) ? bar->barSpacing() : 0;
                    const int totalSpacing = spacing * std::max(0, numSets - 1);
                    const int autoW = std::max(1, (usableW - totalSpacing) / numSets);
                    const int bw = bar->barWidth() > 0 ? std::min(bar->barWidth(), autoW) : autoW;
                    const int groupW = bw * numSets + totalSpacing;
                    const int startX = bandStart + std::max(0, (bandW - groupW) / 2);

                    for (int si = 0; si < numSets; ++si) {
                        const auto& es = sets[static_cast<size_t>(si)];
                        double v = 0.0;
                        if (!valueFor(es, c, v)) {
                            continue;
                        }
                        const double loVal = std::min(zeroVal, v);
                        const double hiVal = std::max(zeroVal, v);
                        const int bx = startX + si * (bw + spacing);
                        paintVertSpan(bx, bw, loVal, hiVal, es);

                        if (bar->showValues()) {
                            const double f1 = std::clamp((hiVal - yMin) / ySpan, 0.0, 1.0) *
                                              static_cast<double>(pr.height());
                            const int labelY = std::max(
                                pr.y(), pr.y() + pr.height() - 1 - static_cast<int>(std::ceil(f1)));
                            const QString lbl = detail::formatNumber(v, valFmt, valSfx);
                            const int lw = UnicodeText::displayWidth(lbl);
                            const int lx = std::clamp(bx + (bw - lw) / 2, pr.x(),
                                                      std::max(pr.x(), pr.x() + pr.width() - lw));
                            detail::writeClippedText(buffer, absX + lx, absY + labelY, lbl, clip,
                                                     es.color, Color::DefaultTag,
                                                     TextAttribute::None);
                        }
                    }
                }
            }
        } else {
            const QString valFmt = !bar->valueFormat().isEmpty()
                                       ? bar->valueFormat()
                                       : (xValAxis ? xValAxis->labelFormat() : QString());
            const QString valSfx = !bar->valueSuffix().isEmpty()
                                       ? bar->valueSuffix()
                                       : (xValAxis ? xValAxis->suffix() : QString());
            const double xMin = layout.xTicks.min;
            const double xMax = layout.xTicks.max;
            const double xSpan = std::max(1e-12, xMax - xMin);
            const double zeroVal = std::clamp(0.0, xMin, xMax);
            const int numSets = static_cast<int>(sets.size());

            auto paintHorizSpan = [&](int by, int bh, double loVal, double hiVal,
                                      const BarSetView& es) {
                const int maxBh = std::min(bh, pr.y() + pr.height() - by);
                if (maxBh <= 0) {
                    return;
                }
                const double f0 =
                    std::clamp((loVal - xMin) / xSpan, 0.0, 1.0) * static_cast<double>(pr.width());
                const double f1 =
                    std::clamp((hiVal - xMin) / xSpan, 0.0, 1.0) * static_cast<double>(pr.width());
                const int colStart = static_cast<int>(std::floor(f0));
                const int fullRight = static_cast<int>(std::floor(f1));
                const int fracEighths = static_cast<int>(std::lround((f1 - fullRight) * 8.0));
                const int cEnd = std::min(fullRight, pr.width());

                if (cEnd > colStart) {
                    if (!es.gradient || es.gradient->stopsList().isEmpty()) {
                        detail::fillClippedRect(buffer, absX + pr.x() + colStart, absY + by,
                                                cEnd - colStart, maxBh, detail::HorizontalBlocks[8],
                                                clip, es.color, Color::DefaultTag, barAttr);
                    } else {
                        for (int col = colStart; col < cEnd; ++col) {
                            const double t =
                                pr.width() > 1
                                    ? static_cast<double>(col) / static_cast<double>(pr.width() - 1)
                                    : 0.0;
                            const uint32_t cellColor = es.gradient->colorArgbAt(t);
                            detail::fillClippedRect(buffer, absX + pr.x() + col, absY + by, 1,
                                                    maxBh, detail::HorizontalBlocks[8], clip,
                                                    cellColor, Color::DefaultTag, barAttr);
                        }
                    }
                }
                if (fracEighths > 0 && fullRight < pr.width()) {
                    const uint32_t cellColor =
                        (es.gradient && !es.gradient->stopsList().isEmpty())
                            ? es.gradient->colorArgbAt(pr.width() > 1
                                                           ? static_cast<double>(fullRight) /
                                                                 static_cast<double>(pr.width() - 1)
                                                           : 0.0)
                            : es.color;
                    detail::fillClippedRect(buffer, absX + pr.x() + fullRight, absY + by, 1, maxBh,
                                            detail::HorizontalBlocks[static_cast<size_t>(
                                                std::clamp(fracEighths, 1, 8))],
                                            clip, cellColor, Color::DefaultTag, barAttr);
                }
            };

            for (int c = 0; c < catCount; ++c) {
                const int bandStart = pr.y() + (c * pr.height()) / catCount;
                const int bandEnd = pr.y() + ((c + 1) * pr.height()) / catCount;
                const int bandH = std::max(1, bandEnd - bandStart);

                if (bar->mode() == BarSeries::Mode::Stacked) {
                    const int bh = bar->barWidth() > 0 ? std::min(bar->barWidth(), bandH)
                                                       : std::max(1, bandH - (bandH > 1 ? 1 : 0));
                    const int by = bandStart + (bandH - bh) / 2;
                    double accPos = zeroVal;
                    double accNeg = zeroVal;
                    bool hasPos = false;
                    bool hasNeg = false;
                    for (int si = 0; si < numSets; ++si) {
                        const auto& es = sets[static_cast<size_t>(si)];
                        double v = 0.0;
                        if (!valueFor(es, c, v) || v == 0.0) {
                            continue;
                        }
                        if (v > 0.0) {
                            const double v0 = accPos;
                            const double v1 = accPos + v;
                            accPos = v1;
                            hasPos = true;
                            paintHorizSpan(by, bh, v0, v1, es);
                        } else {
                            const double v1 = accNeg;
                            const double v0 = accNeg + v;
                            accNeg = v0;
                            hasNeg = true;
                            paintHorizSpan(by, bh, v0, v1, es);
                        }
                    }

                    if (bar->showValues() && (hasPos || hasNeg)) {
                        const double totalVal = (accPos - zeroVal) + (accNeg - zeroVal);
                        const double fEnd = std::clamp((accPos - xMin) / xSpan, 0.0, 1.0) *
                                            static_cast<double>(pr.width());
                        const QString lbl =
                            QLatin1Char(' ') + detail::formatNumber(totalVal, valFmt, valSfx);
                        const int lw = UnicodeText::displayWidth(lbl);
                        const int lx = std::min(pr.x() + static_cast<int>(std::ceil(fEnd)),
                                                std::max(pr.x(), pr.x() + pr.width() - lw));
                        detail::writeClippedText(buffer, absX + lx, absY + by + bh / 2, lbl, clip,
                                                 Color::DefaultTag, Color::DefaultTag,
                                                 TextAttribute::Bold);
                    }
                } else {
                    const int usableH =
                        std::max(1, bandH - (bandH > numSets ? bar->groupSpacing() : 0));
                    const int spacing = (usableH >= numSets * 2) ? bar->barSpacing() : 0;
                    const int totalSpacing = spacing * std::max(0, numSets - 1);
                    const int autoH = std::max(1, (usableH - totalSpacing) / numSets);
                    const int bh = bar->barWidth() > 0 ? std::min(bar->barWidth(), autoH) : autoH;
                    const int groupH = bh * numSets + totalSpacing;
                    const int startY = bandStart + std::max(0, (bandH - groupH) / 2);

                    for (int si = 0; si < numSets; ++si) {
                        const auto& es = sets[static_cast<size_t>(si)];
                        double v = 0.0;
                        if (!valueFor(es, c, v)) {
                            continue;
                        }
                        const int by = startY + si * (bh + spacing);
                        if (by >= pr.y() + pr.height()) {
                            break;
                        }
                        const double loVal = std::min(zeroVal, v);
                        const double hiVal = std::max(zeroVal, v);
                        paintHorizSpan(by, bh, loVal, hiVal, es);

                        if (bar->showValues()) {
                            const double fEnd = std::clamp((hiVal - xMin) / xSpan, 0.0, 1.0) *
                                                static_cast<double>(pr.width());
                            const QString lbl =
                                QLatin1Char(' ') + detail::formatNumber(v, valFmt, valSfx);
                            const int lw = UnicodeText::displayWidth(lbl);
                            const int lx = std::min(pr.x() + static_cast<int>(std::ceil(fEnd)),
                                                    std::max(pr.x(), pr.x() + pr.width() - lw));
                            detail::writeClippedText(buffer, absX + lx, absY + by + bh / 2, lbl,
                                                     clip, es.color, Color::DefaultTag,
                                                     TextAttribute::None);
                        }
                    }
                }
            }
        }
    }
}

void ChartView::paintSubpixelSeries(TextGridBuffer& buffer, int absX, int absY,
                                    const ClipRect& clip, const ComputedLayout& layout) const {
    const QRect& pr = layout.plotRect;
    if (pr.isEmpty()) {
        return;
    }

    bool anySubpixel = false;
    for (const auto& s : m_series) {
        if (!s || !s->visible() || s->kind() == AbstractSeries::Kind::Bar) {
            continue;
        }
        if (s->kind() == AbstractSeries::Kind::Scatter &&
            static_cast<const ScatterSeries*>(s.data())->markerStyle() ==
                ScatterSeries::MarkerStyle::Glyph) {
            continue;
        }
        if (s->sampleCount() > 0) {
            anySubpixel = true;
            break;
        }
    }
    if (!anySubpixel) {
        return;
    }

    const int plotW = pr.width();
    const int plotH = pr.height();
    ensureScratchCapacity(plotW, plotH);

    const int pixW = m_renderMode == RenderMode::Braille ? plotW * braille::DotsX
                                                         : plotW * half_block::SubpixelsX;
    const int pixH = m_renderMode == RenderMode::Braille ? plotH * braille::DotsY
                                                         : plotH * half_block::SubpixelsY;
    const double maxPxD = static_cast<double>(std::max(0, pixW - 1));
    const double maxPyD = static_cast<double>(std::max(0, pixH - 1));

    auto toSubXD = [&](double x) -> double {
        const double t = mapToUnit(x, layout.xTicks.min, layout.xTicks.max);
        return t * static_cast<double>(std::max(1, pixW - 1));
    };
    auto toSubYD = [&](double y, const detail::AxisTicks& yt) -> double {
        const double t = mapToUnit(y, yt.min, yt.max);
        return maxPyD - t * static_cast<double>(std::max(1, pixH - 1));
    };

    auto drawClippedSegment = [&](double fx0, double fy0, double fx1, double fy1, uint32_t argb,
                                  bool dim, const uint32_t* lut, int lutSize, bool lutHorizontal) {
        if (!detail::clipLineSegment(fx0, fy0, fx1, fy1, 0.0, 0.0, maxPxD, maxPyD)) {
            return;
        }
        const int ix0 = std::clamp(static_cast<int>(std::lround(fx0)), 0, pixW - 1);
        const int iy0 = std::clamp(static_cast<int>(std::lround(fy0)), 0, pixH - 1);
        const int ix1 = std::clamp(static_cast<int>(std::lround(fx1)), 0, pixW - 1);
        const int iy1 = std::clamp(static_cast<int>(std::lround(fy1)), 0, pixH - 1);
        drawSubpixelLine(ix0, iy0, ix1, iy1, plotW, plotH, argb, dim, lut, lutSize, lutHorizontal);
    };

    // Pass 1: Area fills beneath curves, Pass 2: Line/Area outlines & Scatter subpixels.
    for (int pass = 0; pass < 2; ++pass) {
        for (qsizetype sIdx = 0; sIdx < m_series.size(); ++sIdx) {
            const auto& s = m_series[sIdx];
            if (!s || !s->visible()) {
                continue;
            }
            const auto kind = s->kind();
            if (kind == AbstractSeries::Kind::Bar) {
                continue;
            }
            if (pass == 0 && kind != AbstractSeries::Kind::Area) {
                continue;
            }

            const int baseColorIdx = static_cast<size_t>(sIdx) < layout.seriesColorBase.size()
                                         ? layout.seriesColorBase[static_cast<size_t>(sIdx)]
                                         : static_cast<int>(sIdx);
            const auto& yTicks =
                (m_axisYRight && s->axisY() == m_axisYRight) ? layout.yRightTicks : layout.yTicks;
            const uint32_t seriesArgb = detail::resolveSeriesArgb(s->color(), baseColorIdx);
            const int n = s->sampleCount();
            if (n <= 0) {
                continue;
            }

            Gradient* grad = s->gradient();
            const bool lutHoriz = grad && grad->orientation() == Gradient::Horizontal;
            const bool hasLut = detail::buildGradientLut(grad, lutHoriz ? pixW : pixH, m_gradLut);
            const uint32_t* lutPtr = hasLut ? m_gradLut.data() : nullptr;
            const int lutSize = hasLut ? static_cast<int>(m_gradLut.size()) : 0;

            const bool isClosedLine = (kind == AbstractSeries::Kind::Line) &&
                                      static_cast<const LineSeries*>(s.data())->closed();
            int startIdx = 0;
            int endIdx = n;
            if (!isClosedLine && s->isMonotonicX() && n > 2) {
                startIdx = std::max(0, s->lowerBoundX(layout.xTicks.min) - 1);
                endIdx = std::min(n, s->lowerBoundX(layout.xTicks.max) + 1);
            }

            if (pass == 0 && kind == AbstractSeries::Kind::Area) {
                const auto* area = static_cast<const AreaSeries*>(s.data());
                const uint32_t fillArgb =
                    (area->fillColor().isValid() && !area->fillColor().isDefault() &&
                     !area->fillColor().isTransparent())
                        ? area->fillColor().argb32()
                        : seriesArgb;
                const double basePyD = std::clamp(toSubYD(area->baseline(), yTicks), 0.0, maxPyD);
                const int basePy = static_cast<int>(std::lround(basePyD));
                const bool dither = area->fillStyle() == AreaSeries::FillStyle::Dithered;
                const bool fillDim = area->fillDim();

                auto fillColumn = [&](int px, int py) {
                    if (px < 0 || px >= pixW) {
                        return;
                    }
                    const int lo = std::clamp(std::min(py, basePy), 0, pixH - 1);
                    const int hi = std::clamp(std::max(py, basePy), 0, pixH - 1);
                    for (int y = lo; y <= hi; ++y) {
                        if (dither && ((px + y) & 1) != 0) {
                            continue;
                        }
                        const uint32_t c = lutColorAt(lutPtr, lutSize, lutHoriz, px, y, fillArgb);
                        plotSubpixel(px, y, plotW, plotH, c, fillDim);
                    }
                };

                bool hasPrev = false;
                double prevFx = 0.0;
                double prevFy = 0.0;
                int lastFilledPx = std::numeric_limits<int>::min();
                for (int i = startIdx; i < endIdx; ++i) {
                    const QPointF pt = s->sampleAt(i);
                    if (!std::isfinite(pt.x()) || !std::isfinite(pt.y())) {
                        hasPrev = false;
                        lastFilledPx = std::numeric_limits<int>::min();
                        continue;
                    }
                    const double fx = toSubXD(pt.x());
                    const double fy = std::clamp(toSubYD(pt.y(), yTicks), -1.0, maxPyD + 1.0);
                    if (!hasPrev) {
                        if (fx >= 0.0 && fx <= maxPxD) {
                            const int px = static_cast<int>(std::lround(fx));
                            const int py =
                                std::clamp(static_cast<int>(std::lround(fy)), 0, pixH - 1);
                            fillColumn(px, py);
                            lastFilledPx = px;
                        }
                        hasPrev = true;
                    } else if (area->stepped()) {
                        const double spanMin = std::min(prevFx, fx);
                        const double spanMax = std::max(prevFx, fx);
                        if (spanMax >= 0.0 && spanMin <= maxPxD) {
                            const int xLo = std::max(0, static_cast<int>(std::floor(spanMin)));
                            const int xHi =
                                std::min(pixW - 1, static_cast<int>(std::ceil(spanMax)));
                            const int prevPy =
                                std::clamp(static_cast<int>(std::lround(prevFy)), 0, pixH - 1);
                            const int curPx = (fx >= 0.0 && fx <= maxPxD)
                                                  ? static_cast<int>(std::lround(fx))
                                                  : -1;
                            for (int x = xLo; x <= xHi; ++x) {
                                if (x == lastFilledPx || x == curPx) {
                                    continue;
                                }
                                fillColumn(x, prevPy);
                            }
                            if (curPx >= 0 && curPx < pixW) {
                                const int py =
                                    std::clamp(static_cast<int>(std::lround(fy)), 0, pixH - 1);
                                fillColumn(curPx, py);
                                lastFilledPx = curPx;
                            }
                        }
                    } else {
                        const double spanMin = std::min(prevFx, fx);
                        const double spanMax = std::max(prevFx, fx);
                        if (spanMax >= 0.0 && spanMin <= maxPxD) {
                            const double dx = fx - prevFx;
                            if (std::abs(dx) < 0.5) {
                                const int px =
                                    std::clamp(static_cast<int>(std::lround(fx)), 0, pixW - 1);
                                if (px != lastFilledPx) {
                                    const int py =
                                        std::clamp(static_cast<int>(std::lround(fy)), 0, pixH - 1);
                                    fillColumn(px, py);
                                    lastFilledPx = px;
                                }
                            } else {
                                const int xLo = std::max(0, static_cast<int>(std::ceil(spanMin)));
                                const int xHi =
                                    std::min(pixW - 1, static_cast<int>(std::floor(spanMax)));
                                const double invDx = 1.0 / dx;
                                for (int x = xLo; x <= xHi; ++x) {
                                    if (x == lastFilledPx) {
                                        continue;
                                    }
                                    const double frac = std::clamp(
                                        (static_cast<double>(x) - prevFx) * invDx, 0.0, 1.0);
                                    const int interpY =
                                        std::clamp(static_cast<int>(
                                                       std::lround(prevFy + (fy - prevFy) * frac)),
                                                   0, pixH - 1);
                                    fillColumn(x, interpY);
                                    lastFilledPx = x;
                                }
                            }
                        }
                    }
                    prevFx = fx;
                    prevFy = fy;
                }
            } else if (pass == 1) {
                if (kind == AbstractSeries::Kind::Line || kind == AbstractSeries::Kind::Area) {
                    const bool isArea = (kind == AbstractSeries::Kind::Area);
                    const bool drawLine =
                        !isArea || static_cast<const AreaSeries*>(s.data())->drawOutline();
                    const bool stepped = isArea
                                             ? static_cast<const AreaSeries*>(s.data())->stepped()
                                             : static_cast<const LineSeries*>(s.data())->stepped();
                    const bool showMarkers =
                        isArea ? static_cast<const AreaSeries*>(s.data())->showMarkers()
                               : static_cast<const LineSeries*>(s.data())->showMarkers();
                    const bool closed = isClosedLine;
                    const bool dim = s->dim();

                    if (drawLine) {
                        const bool useMinMaxDecimation = !closed && !stepped && !showMarkers &&
                                                         s->isMonotonicX() &&
                                                         (endIdx - startIdx) > pixW * 2;

                        if (useMinMaxDecimation) {
                            bool hasPrevCol = false;
                            int prevColX = 0;
                            int prevColExitY = 0;
                            bool hasBucket = false;
                            int bucketX = 0;
                            int bucketEntryY = 0;
                            int bucketMinY = 0;
                            int bucketMaxY = 0;
                            int bucketExitY = 0;

                            auto flushBucket = [&]() {
                                if (!hasBucket) {
                                    return;
                                }
                                if (hasPrevCol) {
                                    drawClippedSegment(static_cast<double>(prevColX),
                                                       static_cast<double>(prevColExitY),
                                                       static_cast<double>(bucketX),
                                                       static_cast<double>(bucketEntryY),
                                                       seriesArgb, dim, lutPtr, lutSize, lutHoriz);
                                }
                                drawClippedSegment(
                                    static_cast<double>(bucketX), static_cast<double>(bucketMinY),
                                    static_cast<double>(bucketX), static_cast<double>(bucketMaxY),
                                    seriesArgb, dim, lutPtr, lutSize, lutHoriz);
                                hasPrevCol = true;
                                prevColX = bucketX;
                                prevColExitY = bucketExitY;
                                hasBucket = false;
                            };

                            for (int i = startIdx; i < endIdx; ++i) {
                                const QPointF pt = s->sampleAt(i);
                                if (!std::isfinite(pt.x()) || !std::isfinite(pt.y())) {
                                    flushBucket();
                                    hasPrevCol = false;
                                    continue;
                                }
                                const double fx = toSubXD(pt.x());
                                const double fy = toSubYD(pt.y(), yTicks);
                                if (fx < 0.0 || fx > maxPxD) {
                                    flushBucket();
                                    if (i + 1 < endIdx) {
                                        const QPointF nxt = s->sampleAt(i + 1);
                                        if (std::isfinite(nxt.x()) && std::isfinite(nxt.y())) {
                                            drawClippedSegment(fx, fy, toSubXD(nxt.x()),
                                                               toSubYD(nxt.y(), yTicks), seriesArgb,
                                                               dim, lutPtr, lutSize, lutHoriz);
                                        }
                                    }
                                    if (hasPrevCol) {
                                        drawClippedSegment(static_cast<double>(prevColX),
                                                           static_cast<double>(prevColExitY), fx,
                                                           fy, seriesArgb, dim, lutPtr, lutSize,
                                                           lutHoriz);
                                        hasPrevCol = false;
                                    }
                                    continue;
                                }
                                const int px =
                                    std::clamp(static_cast<int>(std::lround(fx)), 0, pixW - 1);
                                const int py =
                                    static_cast<int>(std::lround(std::clamp(fy, -1e6, 1e6)));
                                if (!hasBucket) {
                                    hasBucket = true;
                                    bucketX = px;
                                    bucketEntryY = py;
                                    bucketMinY = py;
                                    bucketMaxY = py;
                                    bucketExitY = py;
                                } else if (px == bucketX) {
                                    bucketMinY = std::min(bucketMinY, py);
                                    bucketMaxY = std::max(bucketMaxY, py);
                                    bucketExitY = py;
                                } else {
                                    flushBucket();
                                    hasBucket = true;
                                    bucketX = px;
                                    bucketEntryY = py;
                                    bucketMinY = py;
                                    bucketMaxY = py;
                                    bucketExitY = py;
                                }
                            }
                            flushBucket();
                        } else {
                            bool hasPrev = false;
                            bool hasFirst = false;
                            double firstFx = 0.0;
                            double firstFy = 0.0;
                            double prevFx = 0.0;
                            double prevFy = 0.0;

                            for (int i = startIdx; i < endIdx; ++i) {
                                const QPointF pt = s->sampleAt(i);
                                if (!std::isfinite(pt.x()) || !std::isfinite(pt.y())) {
                                    hasPrev = false;
                                    continue;
                                }
                                const double fx = toSubXD(pt.x());
                                const double fy = toSubYD(pt.y(), yTicks);
                                if (!hasFirst) {
                                    firstFx = fx;
                                    firstFy = fy;
                                    hasFirst = true;
                                }
                                if (!hasPrev) {
                                    if (fx >= 0.0 && fx <= maxPxD && fy >= 0.0 && fy <= maxPyD) {
                                        const int px = static_cast<int>(std::lround(fx));
                                        const int py = static_cast<int>(std::lround(fy));
                                        const uint32_t c = lutColorAt(lutPtr, lutSize, lutHoriz, px,
                                                                      py, seriesArgb);
                                        plotSubpixel(px, py, plotW, plotH, c, dim);
                                    }
                                    hasPrev = true;
                                } else if (stepped) {
                                    drawClippedSegment(prevFx, prevFy, fx, prevFy, seriesArgb, dim,
                                                       lutPtr, lutSize, lutHoriz);
                                    drawClippedSegment(fx, prevFy, fx, fy, seriesArgb, dim, lutPtr,
                                                       lutSize, lutHoriz);
                                } else {
                                    drawClippedSegment(prevFx, prevFy, fx, fy, seriesArgb, dim,
                                                       lutPtr, lutSize, lutHoriz);
                                }
                                if (showMarkers && fx >= -1.0 && fx <= maxPxD + 1.0 && fy >= -1.0 &&
                                    fy <= maxPyD + 1.0) {
                                    const int px = static_cast<int>(std::lround(fx));
                                    const int py = static_cast<int>(std::lround(fy));
                                    for (int ox = 0; ox <= 1; ++ox) {
                                        for (int oy = 0; oy <= 1; ++oy) {
                                            const uint32_t c =
                                                lutColorAt(lutPtr, lutSize, lutHoriz, px + ox,
                                                           py + oy, seriesArgb);
                                            plotSubpixel(px + ox, py + oy, plotW, plotH, c, dim);
                                        }
                                    }
                                }
                                prevFx = fx;
                                prevFy = fy;
                            }
                            if (closed && hasFirst && hasPrev && n >= 3) {
                                drawClippedSegment(prevFx, prevFy, firstFx, firstFy, seriesArgb,
                                                   dim, lutPtr, lutSize, lutHoriz);
                            }
                        }
                    }
                } else if (kind == AbstractSeries::Kind::Scatter) {
                    const auto* scatter = static_cast<const ScatterSeries*>(s.data());
                    if (scatter->markerStyle() != ScatterSeries::MarkerStyle::Glyph) {
                        const bool isCross =
                            scatter->markerStyle() == ScatterSeries::MarkerStyle::Cross;
                        const bool dim = scatter->dim();
                        for (int i = startIdx; i < endIdx; ++i) {
                            const QPointF pt = s->sampleAt(i);
                            if (!std::isfinite(pt.x()) || !std::isfinite(pt.y())) {
                                continue;
                            }
                            const double fx = toSubXD(pt.x());
                            const double fy = toSubYD(pt.y(), yTicks);
                            if (fx < -1.0 || fx > maxPxD + 1.0 || fy < -1.0 || fy > maxPyD + 1.0) {
                                continue;
                            }
                            const int px = static_cast<int>(std::lround(fx));
                            const int py = static_cast<int>(std::lround(fy));
                            const uint32_t c =
                                lutColorAt(lutPtr, lutSize, lutHoriz, px, py, seriesArgb);
                            if (isCross) {
                                plotSubpixel(px, py, plotW, plotH, c, dim);
                                plotSubpixel(px - 1, py, plotW, plotH, c, dim);
                                plotSubpixel(px + 1, py, plotW, plotH, c, dim);
                                plotSubpixel(px, py - 1, plotW, plotH, c, dim);
                                plotSubpixel(px, py + 1, plotW, plotH, c, dim);
                            } else {
                                plotSubpixel(px, py, plotW, plotH, c, dim);
                                if (m_renderMode == RenderMode::Braille) {
                                    plotSubpixel(px + 1, py, plotW, plotH, c, dim);
                                    plotSubpixel(px, py + 1, plotW, plotH, c, dim);
                                    plotSubpixel(px + 1, py + 1, plotW, plotH, c, dim);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // Composite subpixel raster onto TextGridBuffer.
    if (m_renderMode == RenderMode::Braille) {
        const bool avgMode = (m_cellColorMode == CellColorMode::Average);
        for (int cy = 0; cy < plotH; ++cy) {
            const size_t rowBase = static_cast<size_t>(cy) * static_cast<size_t>(plotW);
            for (int cx = 0; cx < plotW; ++cx) {
                const size_t idx = rowBase + static_cast<size_t>(cx);
                const uint8_t bits = m_brailleBits[idx];
                if (bits == 0) {
                    continue;
                }
                uint32_t fg = m_brailleColors[idx];
                if (avgMode) {
                    const CellAccumulator& acc = m_brailleAccum[idx];
                    if (acc.count > 0) {
                        fg = 0xFF000000U | ((acc.r / acc.count) << 16) |
                             ((acc.g / acc.count) << 8) | (acc.b / acc.count);
                    }
                }
                const TextAttribute attr =
                    m_brailleDim[idx] ? TextAttribute::Dim : TextAttribute::None;
                detail::putClippedCell(buffer, absX + pr.x() + cx, absY + pr.y() + cy,
                                       braille::utf8(bits), clip, fg, Color::DefaultTag, attr);
            }
        }
    } else {
        for (int cy = 0; cy < plotH; ++cy) {
            const size_t rowBase = static_cast<size_t>(cy) * static_cast<size_t>(plotW);
            for (int cx = 0; cx < plotW; ++cx) {
                const size_t base = (rowBase + static_cast<size_t>(cx)) * 2;
                const bool topOn = m_halfSet[base] != 0;
                const bool botOn = m_halfSet[base + 1] != 0;
                if (!topOn && !botOn) {
                    continue;
                }
                if (topOn && botOn) {
                    if (m_halfColors[base] == m_halfColors[base + 1]) {
                        const TextAttribute attr = (m_halfDim[base] && m_halfDim[base + 1])
                                                       ? TextAttribute::Dim
                                                       : TextAttribute::None;
                        detail::putClippedCell(buffer, absX + pr.x() + cx, absY + pr.y() + cy,
                                               detail::glyphs::FullBlock, clip, m_halfColors[base],
                                               Color::DefaultTag, attr);
                    } else {
                        detail::putClippedCell(buffer, absX + pr.x() + cx, absY + pr.y() + cy,
                                               detail::glyphs::UpperHalf, clip, m_halfColors[base],
                                               m_halfColors[base + 1], TextAttribute::None);
                    }
                } else if (topOn) {
                    const TextAttribute attr =
                        m_halfDim[base] ? TextAttribute::Dim : TextAttribute::None;
                    detail::putClippedCell(buffer, absX + pr.x() + cx, absY + pr.y() + cy,
                                           detail::glyphs::UpperHalf, clip, m_halfColors[base],
                                           Color::DefaultTag, attr);
                } else {
                    const TextAttribute attr =
                        m_halfDim[base + 1] ? TextAttribute::Dim : TextAttribute::None;
                    detail::putClippedCell(buffer, absX + pr.x() + cx, absY + pr.y() + cy,
                                           detail::glyphs::LowerHalf, clip, m_halfColors[base + 1],
                                           Color::DefaultTag, attr);
                }
            }
        }
    }
}

void ChartView::paintGlyphScatters(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                                   const ComputedLayout& layout) const {
    const QRect& pr = layout.plotRect;
    if (pr.isEmpty()) {
        return;
    }

    for (qsizetype sIdx = 0; sIdx < m_series.size(); ++sIdx) {
        const auto& s = m_series[sIdx];
        if (!s || !s->visible() || s->kind() != AbstractSeries::Kind::Scatter) {
            continue;
        }
        const auto* scatter = static_cast<const ScatterSeries*>(s.data());
        if (scatter->markerStyle() != ScatterSeries::MarkerStyle::Glyph) {
            continue;
        }
        const int baseColorIdx = static_cast<size_t>(sIdx) < layout.seriesColorBase.size()
                                     ? layout.seriesColorBase[static_cast<size_t>(sIdx)]
                                     : static_cast<int>(sIdx);
        const auto& yTicks =
            (m_axisYRight && scatter->axisY() == m_axisYRight) ? layout.yRightTicks : layout.yTicks;
        const uint32_t argb = detail::resolveSeriesArgb(scatter->color(), baseColorIdx);
        const TextAttribute attr = scatter->dim() ? TextAttribute::Dim : TextAttribute::None;
        const QString glyph =
            scatter->markerGlyph().isEmpty() ? QStringLiteral("\u25CF") : scatter->markerGlyph();
        const int n = scatter->sampleCount();
        int startIdx = 0;
        int endIdx = n;
        if (scatter->isMonotonicX() && n > 2) {
            startIdx = std::max(0, scatter->lowerBoundX(layout.xTicks.min));
            endIdx = std::min(n, scatter->lowerBoundX(layout.xTicks.max) + 1);
        }
        for (int i = startIdx; i < endIdx; ++i) {
            const QPointF pt = scatter->sampleAt(i);
            if (!std::isfinite(pt.x()) || !std::isfinite(pt.y())) {
                continue;
            }
            const int cx = mapXToCell(pt.x(), pr, layout.xTicks.min, layout.xTicks.max);
            const int cy = mapYToCell(pt.y(), pr, yTicks.min, yTicks.max);
            if (pr.contains(cx, cy)) {
                detail::writeClippedText(buffer, absX + cx, absY + cy, glyph, clip, argb,
                                         Color::DefaultTag, attr);
            }
        }
    }
}

void ChartView::paintReferenceLines(TextGridBuffer& buffer, int absX, int absY,
                                    const ClipRect& clip, const ComputedLayout& layout,
                                    bool behindData) const {
    const QRect& pr = layout.plotRect;
    if (pr.isEmpty()) {
        return;
    }

    for (qsizetype i = 0; i < m_referenceLines.size(); ++i) {
        const auto& refPtr = m_referenceLines[i];
        if (!refPtr || !refPtr->visible() || refPtr->behindData() != behindData ||
            !std::isfinite(refPtr->value())) {
            continue;
        }
        const ReferenceLine* ref = refPtr.data();
        const uint32_t fg = Color::resolve(ref->color(), Color::fromAnsiIndex(3).argb32());
        const TextAttribute attr = ref->dim() ? TextAttribute::Dim : TextAttribute::None;
        const bool hasCachedTag = static_cast<size_t>(i) < layout.refLineLabels.size() &&
                                  !layout.refLineLabels[static_cast<size_t>(i)].tag.isEmpty();

        if (ref->orientation() == Qt::Horizontal) {
            const auto& yTicks =
                (m_axisYRight && ref->axis() == m_axisYRight) ? layout.yRightTicks : layout.yTicks;
            if (ref->value() < yTicks.min - 1e-9 || ref->value() > yTicks.max + 1e-9) {
                continue;
            }
            const int ly = mapYToCell(ref->value(), pr, yTicks.min, yTicks.max);
            if (ly < pr.y() || ly >= pr.y() + pr.height()) {
                continue;
            }
            const QByteArrayView glyph =
                ref->dashed() ? detail::glyphs::DashH : detail::glyphs::SolidH;
            detail::fillClippedRect(buffer, absX + pr.x(), absY + ly, pr.width(), 1, glyph, clip,
                                    fg, Color::DefaultTag, attr);
            if (hasCachedTag) {
                const auto& cached = layout.refLineLabels[static_cast<size_t>(i)];
                if (cached.width < pr.width()) {
                    const int lx = pr.x() + pr.width() - cached.width;
                    detail::writeClippedText(buffer, absX + lx, absY + ly, cached.tag, clip, fg,
                                             Color::DefaultTag, TextAttribute::Bold);
                }
            }
        } else {
            if (ref->value() < layout.xTicks.min - 1e-9 ||
                ref->value() > layout.xTicks.max + 1e-9) {
                continue;
            }
            const int lx = mapXToCell(ref->value(), pr, layout.xTicks.min, layout.xTicks.max);
            if (lx < pr.x() || lx >= pr.x() + pr.width()) {
                continue;
            }
            const QByteArrayView glyph =
                ref->dashed() ? detail::glyphs::DashV : detail::glyphs::SolidV;
            detail::fillClippedRect(buffer, absX + lx, absY + pr.y(), 1, pr.height(), glyph, clip,
                                    fg, Color::DefaultTag, attr);
            if (hasCachedTag && pr.width() >= 4) {
                const auto& cached = layout.refLineLabels[static_cast<size_t>(i)];
                const int tx = std::clamp(lx + 1, pr.x(),
                                          std::max(pr.x(), pr.x() + pr.width() - cached.width));
                detail::writeClippedText(buffer, absX + tx, absY + pr.y(), cached.tag, clip, fg,
                                         Color::DefaultTag, TextAttribute::Bold);
            }
        }
    }
}

void ChartView::paintAxes(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip,
                          const ComputedLayout& layout) const {
    const QRect& pr = layout.plotRect;
    if (pr.isEmpty()) {
        return;
    }

    if (layout.hasTopRow) {
        if (!layout.elidedLeftYTitle.isEmpty() && m_axisY) {
            detail::writeClippedText(buffer, absX + layout.leftYTitleX, absY,
                                     layout.elidedLeftYTitle, clip,
                                     Color::resolve(m_axisY->labelColor(), Color::DefaultTag),
                                     Color::DefaultTag, TextAttribute::Dim);
        }
        if (!layout.elidedTitle.isEmpty()) {
            detail::writeClippedText(buffer, absX + layout.titleX, absY, layout.elidedTitle, clip,
                                     Color::resolve(m_titleColor, Color::DefaultTag),
                                     Color::DefaultTag, TextAttribute::Bold);
        }
        if (!layout.elidedRightYTitle.isEmpty() && m_axisYRight) {
            detail::writeClippedText(buffer, absX + layout.rightYTitleX, absY,
                                     layout.elidedRightYTitle, clip,
                                     Color::resolve(m_axisYRight->labelColor(), Color::DefaultTag),
                                     Color::DefaultTag, TextAttribute::Dim);
        }
    }

    if (layout.showLeftY && m_axisY) {
        const uint32_t spineColor = Color::resolve(m_axisY->color(), Color::DefaultTag);
        const uint32_t labelColor = Color::resolve(m_axisY->labelColor(), Color::DefaultTag);
        const int spineX = pr.x() - 1;
        if (layout.showLeftSpine && spineX >= 0) {
            detail::fillClippedRect(buffer, absX + spineX, absY + pr.y(), 1, pr.height(),
                                    detail::glyphs::SolidV, clip, spineColor, Color::DefaultTag,
                                    TextAttribute::Dim);
        }
        if (layout.showLeftLabels) {
            const bool drawTicks = !layout.yIsCategory && layout.showLeftSpine && spineX >= 0;
            for (const auto& lbl : layout.leftLabels) {
                detail::writeClippedText(buffer, absX + lbl.drawX, absY + lbl.pos, lbl.text, clip,
                                         labelColor);
                if (drawTicks) {
                    detail::putClippedCell(buffer, absX + spineX, absY + lbl.pos,
                                           detail::glyphs::TickLeft, clip, spineColor,
                                           Color::DefaultTag, TextAttribute::Dim);
                }
            }
        }
    }

    if (layout.showRightY && m_axisYRight) {
        const uint32_t spineColor = Color::resolve(m_axisYRight->color(), Color::DefaultTag);
        const uint32_t labelColor = Color::resolve(m_axisYRight->labelColor(), Color::DefaultTag);
        const int spineX = pr.x() + pr.width();
        if (layout.showRightSpine && spineX < layout.width) {
            detail::fillClippedRect(buffer, absX + spineX, absY + pr.y(), 1, pr.height(),
                                    detail::glyphs::SolidV, clip, spineColor, Color::DefaultTag,
                                    TextAttribute::Dim);
        }
        if (layout.showRightLabels) {
            const bool drawTicks = layout.showRightSpine && spineX < layout.width;
            for (const auto& lbl : layout.rightLabels) {
                detail::writeClippedText(buffer, absX + lbl.drawX, absY + lbl.pos, lbl.text, clip,
                                         labelColor);
                if (drawTicks) {
                    detail::putClippedCell(buffer, absX + spineX, absY + lbl.pos,
                                           detail::glyphs::TickRight, clip, spineColor,
                                           Color::DefaultTag, TextAttribute::Dim);
                }
            }
        }
    }

    if (layout.showBottomX && m_axisX) {
        const uint32_t spineColor = Color::resolve(m_axisX->color(), Color::DefaultTag);
        const uint32_t labelColor = Color::resolve(m_axisX->labelColor(), Color::DefaultTag);
        const int spineY = pr.y() + pr.height();
        if (layout.showBottomSpine && spineY < layout.height) {
            if (layout.showLeftSpine && pr.x() > 0) {
                detail::putClippedCell(buffer, absX + pr.x() - 1, absY + spineY,
                                       detail::glyphs::CornerBL, clip, spineColor,
                                       Color::DefaultTag, TextAttribute::Dim);
            }
            detail::fillClippedRect(buffer, absX + pr.x(), absY + spineY, pr.width(), 1,
                                    detail::glyphs::SolidH, clip, spineColor, Color::DefaultTag,
                                    TextAttribute::Dim);
            if (layout.showRightSpine && pr.x() + pr.width() < layout.width) {
                detail::putClippedCell(buffer, absX + pr.x() + pr.width(), absY + spineY,
                                       detail::glyphs::CornerBR, clip, spineColor,
                                       Color::DefaultTag, TextAttribute::Dim);
            }
        }

        const int labelY = spineY + (layout.showBottomSpine ? 1 : 0);
        if (layout.showBottomLabels && labelY < layout.height) {
            const bool drawTicks = layout.showBottomSpine && spineY < layout.height;
            for (const auto& lbl : layout.bottomLabels) {
                detail::writeClippedText(buffer, absX + lbl.drawX, absY + labelY, lbl.text, clip,
                                         labelColor);
                if (drawTicks && lbl.pos >= 0) {
                    detail::putClippedCell(buffer, absX + lbl.pos, absY + spineY,
                                           detail::glyphs::TickDown, clip, spineColor,
                                           Color::DefaultTag, TextAttribute::Dim);
                }
            }
        }

        if (layout.showBottomTitle && !layout.elidedXTitle.isEmpty()) {
            const int titleY = labelY + (layout.showBottomLabels ? 1 : 0);
            if (titleY < layout.height) {
                detail::writeClippedText(buffer, absX + layout.xTitleX, absY + titleY,
                                         layout.elidedXTitle, clip, labelColor, Color::DefaultTag,
                                         TextAttribute::Dim);
            }
        }
    }
}

void ChartView::paint(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clipRect) const {
    const int w = width();
    const int h = height();
    if (w <= 0 || h <= 0) {
        return;
    }

    const ClipRect bounds{absX, absY, w, h};
    const ClipRect clip = clipRect.intersected(bounds);
    if (clip.isEmpty()) {
        return;
    }

    if (m_backgroundColor.isValid() && !m_backgroundColor.isTransparent()) {
        const uint32_t bg = m_backgroundColor.paintedArgb32();
        buffer.fillRect(clip.x, clip.y, clip.width, clip.height, " ", Color::DefaultTag, bg);
    }

    ensureComputed(w, h);
    if (m_layout.plotRect.isEmpty()) {
        return;
    }

    paintGrid(buffer, absX, absY, clip, m_layout);
    paintReferenceLines(buffer, absX, absY, clip, m_layout, /*behindData=*/true);
    paintBarSeries(buffer, absX, absY, clip, m_layout);
    paintSubpixelSeries(buffer, absX, absY, clip, m_layout);
    paintGlyphScatters(buffer, absX, absY, clip, m_layout);
    paintReferenceLines(buffer, absX, absY, clip, m_layout, /*behindData=*/false);
    paintAxes(buffer, absX, absY, clip, m_layout);
}

} // namespace qmltui::charts

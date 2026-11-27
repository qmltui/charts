#include "BarSeries.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace qmltui::charts {

BarSet::BarSet(QObject* parent) : QObject(parent) {}

void BarSet::setLabel(const QString& label) {
    if (m_label == label) {
        return;
    }
    m_label = label;
    emit labelChanged();
    emit legendChanged();
    emit appearanceChanged();
    emit changed();
}

void BarSet::setColor(Color color) {
    if (m_color == color) {
        return;
    }
    m_color = color;
    emit colorChanged();
    emit legendChanged();
    emit appearanceChanged();
    emit changed();
}

void BarSet::setGradient(Gradient* gradient) {
    if (m_gradient.data() == gradient) {
        return;
    }
    if (m_gradient) {
        disconnect(m_gradient, nullptr, this, nullptr);
    }
    m_gradient = gradient;
    if (m_gradient) {
        connect(m_gradient, &Gradient::updated, this, [this]() {
            emit appearanceChanged();
            emit changed();
        });
        connect(m_gradient, &QObject::destroyed, this, [this]() {
            m_gradient = nullptr;
            emit gradientChanged();
            emit appearanceChanged();
            emit changed();
        });
    }
    emit gradientChanged();
    emit appearanceChanged();
    emit changed();
}

void BarSet::setValues(const QVariantList& values) {
    const int oldCount = static_cast<int>(m_numeric.size());
    m_values = values;
    m_numeric.clear();
    m_numeric.reserve(static_cast<size_t>(values.size()));
    for (const QVariant& item : values) {
        bool ok = false;
        const double v = item.toDouble(&ok);
        m_numeric.push_back(ok ? v : std::numeric_limits<double>::quiet_NaN());
    }
    emit valuesChanged();
    if (static_cast<int>(m_numeric.size()) != oldCount) {
        emit countChanged();
    }
    emit dataChanged();
    emit changed();
}

void BarSet::setNumericValues(const QList<double>& values) {
    const int oldCount = static_cast<int>(m_numeric.size());
    m_values.clear();
    m_numeric.assign(values.cbegin(), values.cend());
    emit valuesChanged();
    if (static_cast<int>(m_numeric.size()) != oldCount) {
        emit countChanged();
    }
    emit dataChanged();
    emit changed();
}

void BarSet::setVisible(bool visible) {
    if (m_visible == visible) {
        return;
    }
    m_visible = visible;
    emit visibleChanged();
    emit legendChanged();
    emit appearanceChanged();
    emit dataChanged();
    emit changed();
}

BarSeries::BarSeries(QObject* parent) : AbstractSeries(parent) {}

QQmlListProperty<BarSet> BarSeries::barSets() {
    return QQmlListProperty<BarSet>(this, nullptr, &BarSeries::appendBarSetProp,
                                    &BarSeries::countBarSetsProp, &BarSeries::barSetAtProp,
                                    &BarSeries::clearBarSetsProp);
}

QList<BarSet*> BarSeries::barSetList() const {
    QList<BarSet*> out;
    out.reserve(m_sets.size());
    for (const auto& set : m_sets) {
        if (set) {
            out.append(set.data());
        }
    }
    return out;
}

void BarSeries::appendBarSet(BarSet* set) {
    if (!set) {
        return;
    }
    for (const auto& existing : m_sets) {
        if (existing.data() == set) {
            return;
        }
    }
    if (!set->parent()) {
        set->setParent(this);
    }
    m_sets.append(set);
    connect(set, &BarSet::dataChanged, this, [this]() {
        emit countChanged();
        emit dataChanged();
    });
    connect(set, &BarSet::appearanceChanged, this, &AbstractSeries::appearanceChanged);
    connect(set, &BarSet::legendChanged, this, &AbstractSeries::legendChanged);
    connect(set, &QObject::destroyed, this, [this](QObject* obj) {
        m_sets.removeIf([obj](const QPointer<BarSet>& p) { return !p || p.data() == obj; });
        emit barSetsChanged();
        emit countChanged();
        emit legendChanged();
        emit dataChanged();
    });
    emit barSetsChanged();
    emit countChanged();
    emit legendChanged();
    emit dataChanged();
}

void BarSeries::clearBarSets() {
    if (m_sets.isEmpty()) {
        return;
    }
    for (const auto& set : m_sets) {
        if (set) {
            disconnect(set, nullptr, this, nullptr);
        }
    }
    m_sets.clear();
    emit barSetsChanged();
    emit countChanged();
    emit legendChanged();
    emit dataChanged();
}

void BarSeries::appendBarSetProp(QQmlListProperty<BarSet>* list, BarSet* set) {
    static_cast<BarSeries*>(list->object)->appendBarSet(set);
}

qsizetype BarSeries::countBarSetsProp(QQmlListProperty<BarSet>* list) {
    return static_cast<BarSeries*>(list->object)->m_sets.size();
}

BarSet* BarSeries::barSetAtProp(QQmlListProperty<BarSet>* list, qsizetype index) {
    auto* self = static_cast<BarSeries*>(list->object);
    if (index < 0 || index >= self->m_sets.size()) {
        return nullptr;
    }
    return self->m_sets[index].data();
}

void BarSeries::clearBarSetsProp(QQmlListProperty<BarSet>* list) {
    static_cast<BarSeries*>(list->object)->clearBarSets();
}

void BarSeries::setOrientation(Qt::Orientation orientation) {
    if (m_orientation == orientation) {
        return;
    }
    m_orientation = orientation;
    emit orientationChanged();
    emit appearanceChanged();
}

void BarSeries::setMode(Mode mode) {
    if (m_mode == mode) {
        return;
    }
    m_mode = mode;
    emit modeChanged();
    emit appearanceChanged();
}

void BarSeries::setBarWidth(int width) {
    const int clamped = std::max(0, width);
    if (m_barWidth == clamped) {
        return;
    }
    m_barWidth = clamped;
    emit barWidthChanged();
    emit appearanceChanged();
}

void BarSeries::setBarSpacing(int spacing) {
    const int clamped = std::max(0, spacing);
    if (m_barSpacing == clamped) {
        return;
    }
    m_barSpacing = clamped;
    emit barSpacingChanged();
    emit appearanceChanged();
}

void BarSeries::setGroupSpacing(int spacing) {
    const int clamped = std::max(0, spacing);
    if (m_groupSpacing == clamped) {
        return;
    }
    m_groupSpacing = clamped;
    emit groupSpacingChanged();
    emit appearanceChanged();
}

void BarSeries::setShowValues(bool show) {
    if (m_showValues == show) {
        return;
    }
    m_showValues = show;
    emit showValuesChanged();
    emit appearanceChanged();
}

void BarSeries::setValueSuffix(const QString& suffix) {
    if (m_valueSuffix == suffix) {
        return;
    }
    m_valueSuffix = suffix;
    emit valueSuffixChanged();
    emit appearanceChanged();
}

void BarSeries::setValueFormat(const QString& format) {
    if (m_valueFormat == format) {
        return;
    }
    m_valueFormat = format;
    emit valueFormatChanged();
    emit appearanceChanged();
}

int BarSeries::categoryCount() const {
    if (!m_sets.isEmpty()) {
        int maxLen = 0;
        for (const auto& set : m_sets) {
            if (set && set->visible()) {
                maxLen = std::max(maxLen, static_cast<int>(set->numericValues().size()));
            }
        }
        return maxLen;
    }
    return sampleCount();
}

bool BarSeries::valueRange(double& outMin, double& outMax) const {
    const int cats = categoryCount();
    if (cats <= 0) {
        return false;
    }

    double minV = 0.0;
    double maxV = 0.0;
    bool hasAny = false;

    if (!m_sets.isEmpty()) {
        if (m_mode == Mode::Stacked) {
            for (int c = 0; c < cats; ++c) {
                double posSum = 0.0;
                double negSum = 0.0;
                for (const auto& set : m_sets) {
                    if (!set || !set->visible()) {
                        continue;
                    }
                    const auto& vals = set->numericValues();
                    if (c < static_cast<int>(vals.size()) &&
                        std::isfinite(vals[static_cast<size_t>(c)])) {
                        const double v = vals[static_cast<size_t>(c)];
                        if (v >= 0.0) {
                            posSum += v;
                        } else {
                            negSum += v;
                        }
                        hasAny = true;
                    }
                }
                minV = std::min(minV, negSum);
                maxV = std::max(maxV, posSum);
            }
        } else {
            for (const auto& set : m_sets) {
                if (!set || !set->visible()) {
                    continue;
                }
                for (double v : set->numericValues()) {
                    if (std::isfinite(v)) {
                        minV = std::min(minV, v);
                        maxV = std::max(maxV, v);
                        hasAny = true;
                    }
                }
            }
        }
    } else {
        const int n = sampleCount();
        for (int i = 0; i < n; ++i) {
            const double v = sampleAt(i).y();
            if (std::isfinite(v)) {
                minV = std::min(minV, v);
                maxV = std::max(maxV, v);
                hasAny = true;
            }
        }
    }

    if (!hasAny) {
        return false;
    }
    outMin = minV;
    outMax = maxV;
    return true;
}

} // namespace qmltui::charts

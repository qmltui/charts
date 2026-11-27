#include "ChartAxis.h"

#include "ChartHelpers.h"

#include <algorithm>
#include <cmath>

namespace qmltui::charts {

ChartAxis::ChartAxis(QObject* parent) : QObject(parent) {}

void ChartAxis::setTitle(const QString& title) {
    if (m_title == title) {
        return;
    }
    m_title = title;
    emit titleChanged();
    emit changed();
}

void ChartAxis::setVisible(bool visible) {
    if (m_visible == visible) {
        return;
    }
    m_visible = visible;
    emit visibleChanged();
    emit changed();
}

void ChartAxis::setShowLabels(bool show) {
    if (m_showLabels == show) {
        return;
    }
    m_showLabels = show;
    emit showLabelsChanged();
    emit changed();
}

void ChartAxis::setShowGrid(bool show) {
    if (m_showGrid == show) {
        return;
    }
    m_showGrid = show;
    emit showGridChanged();
    emit changed();
}

void ChartAxis::setShowAxisLine(bool show) {
    if (m_showAxisLine == show) {
        return;
    }
    m_showAxisLine = show;
    emit showAxisLineChanged();
    emit changed();
}

void ChartAxis::setColor(Color color) {
    if (m_color == color) {
        return;
    }
    m_color = color;
    emit colorChanged();
    emit changed();
}

void ChartAxis::setLabelColor(Color color) {
    if (m_labelColor == color) {
        return;
    }
    m_labelColor = color;
    emit labelColorChanged();
    emit changed();
}

void ChartAxis::setGridColor(Color color) {
    if (m_gridColor == color) {
        return;
    }
    m_gridColor = color;
    emit gridColorChanged();
    emit changed();
}

void ChartAxis::setDimGrid(bool dim) {
    if (m_dimGrid == dim) {
        return;
    }
    m_dimGrid = dim;
    emit dimGridChanged();
    emit changed();
}

ValueAxis::ValueAxis(QObject* parent) : ChartAxis(parent) {}

void ValueAxis::setMin(double min) {
    if (std::isnan(min)) {
        if (!m_hasExplicitMin) {
            return;
        }
        m_hasExplicitMin = false;
        emit minChanged();
        emit changed();
        return;
    }
    if (!std::isfinite(min)) {
        return;
    }
    if (m_hasExplicitMin && m_min == min) {
        return;
    }
    m_min = min;
    m_hasExplicitMin = true;
    emit minChanged();
    emit changed();
}

void ValueAxis::setMax(double max) {
    if (std::isnan(max)) {
        if (!m_hasExplicitMax) {
            return;
        }
        m_hasExplicitMax = false;
        emit maxChanged();
        emit changed();
        return;
    }
    if (!std::isfinite(max)) {
        return;
    }
    if (m_hasExplicitMax && m_max == max) {
        return;
    }
    m_max = max;
    m_hasExplicitMax = true;
    emit maxChanged();
    emit changed();
}

void ValueAxis::setEffectiveRange(double lo, double hi) {
    if (!std::isfinite(lo) || !std::isfinite(hi)) {
        return;
    }
    if (m_effectiveMin == lo && m_effectiveMax == hi) {
        return;
    }
    m_effectiveMin = lo;
    m_effectiveMax = hi;
    emit effectiveRangeChanged();
}

void ValueAxis::setAutoRange(bool autoRange) {
    if (m_autoRange == autoRange) {
        return;
    }
    m_autoRange = autoRange;
    if (autoRange) {
        const bool hadMin = m_hasExplicitMin;
        const bool hadMax = m_hasExplicitMax;
        m_hasExplicitMin = false;
        m_hasExplicitMax = false;
        if (hadMin) {
            emit minChanged();
        }
        if (hadMax) {
            emit maxChanged();
        }
    }
    emit autoRangeChanged();
    emit changed();
}

void ValueAxis::setNiceBounds(bool nice) {
    if (m_niceBounds == nice) {
        return;
    }
    m_niceBounds = nice;
    emit niceBoundsChanged();
    emit changed();
}

void ValueAxis::setWindowSpan(double span) {
    const double clamped = (std::isfinite(span) && span > 0.0) ? span : 0.0;
    if (m_windowSpan == clamped) {
        return;
    }
    m_windowSpan = clamped;
    emit windowSpanChanged();
    emit changed();
}

void ValueAxis::setTickCount(int count) {
    const int clamped = std::clamp(count, 2, 16);
    if (m_tickCount == clamped) {
        return;
    }
    m_tickCount = clamped;
    emit tickCountChanged();
    emit changed();
}

void ValueAxis::setLabelFormat(const QString& format) {
    if (m_labelFormat == format) {
        return;
    }
    m_labelFormat = format;
    emit labelFormatChanged();
    emit changed();
}

void ValueAxis::setSuffix(const QString& suffix) {
    if (m_suffix == suffix) {
        return;
    }
    m_suffix = suffix;
    emit suffixChanged();
    emit changed();
}

void ValueAxis::setLabelWidth(int width) {
    const int clamped = std::max(0, width);
    if (m_labelWidth == clamped) {
        return;
    }
    m_labelWidth = clamped;
    emit labelWidthChanged();
    emit changed();
}

void ValueAxis::resetRange() {
    if (!m_hasExplicitMin && !m_hasExplicitMax && m_autoRange) {
        return;
    }
    const bool hadMin = m_hasExplicitMin;
    const bool hadMax = m_hasExplicitMax;
    const bool wasAuto = m_autoRange;
    m_hasExplicitMin = false;
    m_hasExplicitMax = false;
    m_autoRange = true;
    if (hadMin) {
        emit minChanged();
    }
    if (hadMax) {
        emit maxChanged();
    }
    if (!wasAuto) {
        emit autoRangeChanged();
    }
    emit changed();
}

QString ValueAxis::formatValue(double value) const {
    return detail::formatNumber(value, m_labelFormat, m_suffix);
}

CategoryAxis::CategoryAxis(QObject* parent) : ChartAxis(parent) {}

void CategoryAxis::setCategories(const QStringList& categories) {
    if (m_categories == categories) {
        return;
    }
    m_categories = categories;
    emit categoriesChanged();
    emit changed();
}

void CategoryAxis::setMaxLabelWidth(int width) {
    const int clamped = std::max(0, width);
    if (m_maxLabelWidth == clamped) {
        return;
    }
    m_maxLabelWidth = clamped;
    emit maxLabelWidthChanged();
    emit changed();
}

QString CategoryAxis::labelAt(int index) const {
    if (index < 0) {
        return {};
    }
    if (index < m_categories.size()) {
        return m_categories[index];
    }
    return QString::number(index + 1);
}

} // namespace qmltui::charts

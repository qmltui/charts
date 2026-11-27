#include "Heatmap.h"

#include "ChartHelpers.h"

#include <QmlTui/Core/Primitives/Subpixel.h>
#include <QmlTui/Core/Primitives/UnicodeText.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace qmltui::charts {

Heatmap::Heatmap(QObject* parent) : Item(parent) {
    setItemFlag(ItemFlag::BoundedSelfPaint, true);
    setImplicitWidth(28);
    setImplicitHeight(10);

    connect(this, &Item::widthChanged, this, &Heatmap::invalidateLayout);
    connect(this, &Item::heightChanged, this, &Heatmap::invalidateLayout);
}

void Heatmap::invalidateLayout() {
    m_layoutDirty = true;
    markDirty(DirtyFlags(DirtyFlag::LayoutDirty) | DirtyFlag::SelfDirty);
}

void Heatmap::invalidateColors() {
    m_colorsDirty = true;
    m_layoutDirty = true;
    markDirty(DirtyFlags(DirtyFlag::LayoutDirty) | DirtyFlag::SelfDirty);
}

void Heatmap::setTitle(const QString& title) {
    if (m_title == title) {
        return;
    }
    m_title = title;
    invalidateLayout();
    emit titleChanged();
    emit appearanceChanged();
}

void Heatmap::setTitleColor(Color color) {
    if (m_titleColor == color) {
        return;
    }
    m_titleColor = color;
    emit titleColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Heatmap::setLabelColor(Color color) {
    if (m_labelColor == color) {
        return;
    }
    m_labelColor = color;
    emit labelColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Heatmap::setBackgroundColor(Color color) {
    if (m_backgroundColor == color) {
        return;
    }
    m_backgroundColor = color;
    emit backgroundColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Heatmap::setRows(int rows) {
    const int clamped = std::max(0, rows);
    if (m_rows == clamped) {
        return;
    }
    m_rows = clamped;
    m_matrix.resize(static_cast<size_t>(m_rows) * static_cast<size_t>(m_columns),
                    std::numeric_limits<double>::quiet_NaN());
    m_rawValuesDirty = true;
    m_boundsDirty = true;
    invalidateColors();
    emit rowsChanged();
    emit dataChanged();
}

void Heatmap::setColumns(int columns) {
    const int clamped = std::max(0, columns);
    if (m_columns == clamped) {
        return;
    }
    m_columns = clamped;
    m_matrix.resize(static_cast<size_t>(m_rows) * static_cast<size_t>(m_columns),
                    std::numeric_limits<double>::quiet_NaN());
    m_rawValuesDirty = true;
    m_boundsDirty = true;
    invalidateColors();
    emit columnsChanged();
    emit dataChanged();
}

QVariantList Heatmap::values() const {
    if (m_rawValuesDirty) {
        m_rawValuesDirty = false;
        m_rawValues.clear();
        m_rawValues.reserve(static_cast<qsizetype>(m_matrix.size()));
        for (double v : m_matrix) {
            m_rawValues.append(v);
        }
    }
    return m_rawValues;
}

void Heatmap::setValues(const QVariantList& values) {
    const int oldRows = m_rows;
    const int oldCols = m_columns;
    m_rawValues = values;
    m_rawValuesDirty = false;
    if (values.isEmpty()) {
        m_matrix.clear();
        m_boundsDirty = true;
        invalidateColors();
        emit valuesChanged();
        emit dataChanged();
        return;
    }

    // Detect 2D nested array [[...], [...]] without converting rows twice.
    if (values.first().metaType().id() == QMetaType::QVariantList) {
        const int rCount = static_cast<int>(values.size());
        std::vector<QVariantList> rowsCache;
        rowsCache.reserve(static_cast<size_t>(rCount));
        int cCount = 0;
        for (const QVariant& rowVar : values) {
            QVariantList rowList = rowVar.toList();
            cCount = std::max(cCount, static_cast<int>(rowList.size()));
            rowsCache.push_back(std::move(rowList));
        }
        m_rows = rCount;
        m_columns = cCount;
        m_matrix.assign(static_cast<size_t>(m_rows) * static_cast<size_t>(m_columns),
                        std::numeric_limits<double>::quiet_NaN());
        for (int r = 0; r < rCount; ++r) {
            const QVariantList& rowList = rowsCache[static_cast<size_t>(r)];
            const size_t rowOffset = static_cast<size_t>(r) * static_cast<size_t>(m_columns);
            for (int c = 0; c < static_cast<int>(rowList.size()); ++c) {
                bool ok = false;
                const double v = rowList[c].toDouble(&ok);
                if (ok) {
                    m_matrix[rowOffset + static_cast<size_t>(c)] = v;
                }
            }
        }
    } else {
        if (m_rows <= 0 && m_columns > 0) {
            m_rows = static_cast<int>((values.size() + m_columns - 1) / m_columns);
        } else if (m_columns <= 0 && m_rows > 0) {
            m_columns = static_cast<int>((values.size() + m_rows - 1) / m_rows);
        } else if (m_rows <= 0 && m_columns <= 0) {
            m_rows = 1;
            m_columns = static_cast<int>(values.size());
        }
        const size_t total = static_cast<size_t>(m_rows) * static_cast<size_t>(m_columns);
        m_matrix.assign(total, std::numeric_limits<double>::quiet_NaN());
        const size_t limit = std::min(total, static_cast<size_t>(values.size()));
        for (size_t i = 0; i < limit; ++i) {
            bool ok = false;
            const double v = values[static_cast<qsizetype>(i)].toDouble(&ok);
            if (ok) {
                m_matrix[i] = v;
            }
        }
    }

    m_boundsDirty = true;
    invalidateColors();
    if (m_rows != oldRows) {
        emit rowsChanged();
    }
    if (m_columns != oldCols) {
        emit columnsChanged();
    }
    emit valuesChanged();
    emit dataChanged();
}

void Heatmap::syncFromModel() {
    if (!m_model) {
        return;
    }
    const int oldRows = m_rows;
    const int oldCols = m_columns;
    m_rows = std::max(0, m_model->rowCount());
    m_columns = std::max(0, m_model->columnCount());
    const size_t total = static_cast<size_t>(m_rows) * static_cast<size_t>(m_columns);
    m_matrix.assign(total, std::numeric_limits<double>::quiet_NaN());
    for (int r = 0; r < m_rows; ++r) {
        const size_t rowOffset = static_cast<size_t>(r) * static_cast<size_t>(m_columns);
        for (int c = 0; c < m_columns; ++c) {
            bool ok = false;
            const double v = m_model->data(m_model->index(r, c), Qt::DisplayRole).toDouble(&ok);
            if (ok) {
                m_matrix[rowOffset + static_cast<size_t>(c)] = v;
            }
        }
    }
    m_rawValuesDirty = true;
    m_boundsDirty = true;
    invalidateColors();
    if (m_rows != oldRows) {
        emit rowsChanged();
    }
    if (m_columns != oldCols) {
        emit columnsChanged();
    }
    emit valuesChanged();
    emit dataChanged();
}

void Heatmap::setModel(QAbstractItemModel* model) {
    if (m_model.data() == model) {
        return;
    }
    if (m_model) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_model = model;
    if (m_model) {
        auto onChanged = [this]() { syncFromModel(); };
        connect(m_model, &QAbstractItemModel::modelReset, this, onChanged);
        connect(m_model, &QAbstractItemModel::dataChanged, this, onChanged);
        connect(m_model, &QAbstractItemModel::rowsInserted, this, onChanged);
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, onChanged);
        connect(m_model, &QAbstractItemModel::columnsInserted, this, onChanged);
        connect(m_model, &QAbstractItemModel::columnsRemoved, this, onChanged);
        connect(m_model, &QAbstractItemModel::layoutChanged, this, onChanged);
        connect(m_model, &QObject::destroyed, this, [this]() {
            m_model = nullptr;
            emit modelChanged();
        });
        syncFromModel();
    }
    emit modelChanged();
}

void Heatmap::setCell(int row, int col, double value) {
    if (row < 0 || col < 0 || row >= m_rows || col >= m_columns) {
        return;
    }
    const size_t idx =
        static_cast<size_t>(row) * static_cast<size_t>(m_columns) + static_cast<size_t>(col);
    if (idx >= m_matrix.size()) {
        return;
    }
    const double oldVal = m_matrix[idx];
    if ((std::isnan(oldVal) && std::isnan(value)) || oldVal == value) {
        return;
    }
    m_matrix[idx] = value;
    m_rawValuesDirty = true;
    if (!m_boundsDirty) {
        const bool oldExtremum = std::isfinite(oldVal) && m_hasFiniteData &&
                                 (oldVal <= m_dataMin || oldVal >= m_dataMax);
        if (oldExtremum || !std::isfinite(value)) {
            m_boundsDirty = true;
        } else if (!m_hasFiniteData) {
            m_hasFiniteData = true;
            m_dataMin = value;
            m_dataMax = value;
        } else {
            m_dataMin = std::min(m_dataMin, value);
            m_dataMax = std::max(m_dataMax, value);
        }
    }
    invalidateColors();
    emit valuesChanged();
    emit dataChanged();
}

void Heatmap::setMatrix(int rows, int cols, const QVariantList& flatValues) {
    const int oldRows = m_rows;
    const int oldCols = m_columns;
    m_rows = std::max(0, rows);
    m_columns = std::max(0, cols);
    setValues(flatValues);
    if (m_rows != oldRows) {
        emit rowsChanged();
    }
    if (m_columns != oldCols) {
        emit columnsChanged();
    }
}

void Heatmap::setMatrixValues(int rows, int cols, const QList<double>& flatValues) {
    const int oldRows = m_rows;
    const int oldCols = m_columns;
    m_rows = std::max(0, rows);
    m_columns = std::max(0, cols);
    const size_t total = static_cast<size_t>(m_rows) * static_cast<size_t>(m_columns);
    m_matrix.assign(total, std::numeric_limits<double>::quiet_NaN());
    const size_t limit = std::min(total, static_cast<size_t>(flatValues.size()));
    for (size_t i = 0; i < limit; ++i) {
        m_matrix[i] = flatValues[static_cast<qsizetype>(i)];
    }
    m_rawValues.clear();
    m_rawValuesDirty = true;
    m_boundsDirty = true;
    invalidateColors();
    if (m_rows != oldRows) {
        emit rowsChanged();
    }
    if (m_columns != oldCols) {
        emit columnsChanged();
    }
    emit valuesChanged();
    emit dataChanged();
}

void Heatmap::setMin(double min) {
    if (std::isnan(min)) {
        if (!m_hasExplicitMin) {
            return;
        }
        m_hasExplicitMin = false;
        invalidateColors();
        emit minChanged();
        emit appearanceChanged();
        return;
    }
    if (!std::isfinite(min) || (m_hasExplicitMin && m_min == min)) {
        return;
    }
    m_min = min;
    m_hasExplicitMin = true;
    invalidateColors();
    emit minChanged();
    emit appearanceChanged();
}

void Heatmap::setMax(double max) {
    if (std::isnan(max)) {
        if (!m_hasExplicitMax) {
            return;
        }
        m_hasExplicitMax = false;
        invalidateColors();
        emit maxChanged();
        emit appearanceChanged();
        return;
    }
    if (!std::isfinite(max) || (m_hasExplicitMax && m_max == max)) {
        return;
    }
    m_max = max;
    m_hasExplicitMax = true;
    invalidateColors();
    emit maxChanged();
    emit appearanceChanged();
}

void Heatmap::setAutoRange(bool autoRange) {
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
    invalidateColors();
    emit autoRangeChanged();
    emit appearanceChanged();
}

void Heatmap::resetRange() {
    if (!m_hasExplicitMin && !m_hasExplicitMax && m_autoRange) {
        return;
    }
    const bool hadMin = m_hasExplicitMin;
    const bool hadMax = m_hasExplicitMax;
    const bool wasAuto = m_autoRange;
    m_hasExplicitMin = false;
    m_hasExplicitMax = false;
    m_autoRange = true;
    invalidateColors();
    if (hadMin) {
        emit minChanged();
    }
    if (hadMax) {
        emit maxChanged();
    }
    if (!wasAuto) {
        emit autoRangeChanged();
    }
    emit appearanceChanged();
}

void Heatmap::setRenderMode(RenderMode mode) {
    if (m_renderMode == mode) {
        return;
    }
    m_renderMode = mode;
    invalidateColors();
    emit renderModeChanged();
    emit appearanceChanged();
}

void Heatmap::setColorScale(ColorScale scale) {
    if (m_colorScale == scale) {
        return;
    }
    m_colorScale = scale;
    invalidateColors();
    emit colorScaleChanged();
    emit appearanceChanged();
}

void Heatmap::setGradient(Gradient* gradient) {
    if (m_gradient.data() == gradient) {
        return;
    }
    if (m_gradient) {
        disconnect(m_gradient, nullptr, this, nullptr);
    }
    m_gradient = gradient;
    if (m_gradient) {
        connect(m_gradient, &Gradient::updated, this, [this]() { invalidateColors(); });
        connect(m_gradient, &QObject::destroyed, this, [this]() {
            m_gradient = nullptr;
            invalidateColors();
            emit gradientChanged();
            emit appearanceChanged();
        });
    }
    invalidateColors();
    emit gradientChanged();
    emit appearanceChanged();
}

void Heatmap::setXLabels(const QStringList& labels) {
    if (m_xLabels == labels) {
        return;
    }
    m_xLabels = labels;
    invalidateLayout();
    emit xLabelsChanged();
    emit appearanceChanged();
}

void Heatmap::setYLabels(const QStringList& labels) {
    if (m_yLabels == labels) {
        return;
    }
    m_yLabels = labels;
    invalidateLayout();
    emit yLabelsChanged();
    emit appearanceChanged();
}

void Heatmap::setShowColorBar(bool show) {
    if (m_showColorBar == show) {
        return;
    }
    m_showColorBar = show;
    invalidateLayout();
    emit showColorBarChanged();
    emit appearanceChanged();
}

void Heatmap::setShowValues(bool show) {
    if (m_showValues == show) {
        return;
    }
    m_showValues = show;
    m_colorsDirty = true;
    emit showValuesChanged();
    emit appearanceChanged();
    markDirty();
}

void Heatmap::setValueFormat(const QString& format) {
    if (m_valueFormat == format) {
        return;
    }
    m_valueFormat = format;
    invalidateLayout();
    emit valueFormatChanged();
    emit appearanceChanged();
}

void Heatmap::setSuffix(const QString& suffix) {
    if (m_suffix == suffix) {
        return;
    }
    m_suffix = suffix;
    invalidateLayout();
    emit suffixChanged();
    emit appearanceChanged();
}

QString Heatmap::formatValue(double value) const {
    return detail::formatNumber(value, m_valueFormat, m_suffix);
}

double Heatmap::valueAt(int row, int col) const {
    if (row < 0 || col < 0 || row >= m_rows || col >= m_columns) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    const size_t idx =
        static_cast<size_t>(row) * static_cast<size_t>(m_columns) + static_cast<size_t>(col);
    return idx < m_matrix.size() ? m_matrix[idx] : std::numeric_limits<double>::quiet_NaN();
}

uint32_t Heatmap::colorForValue(double value, double effMin, double effMax) const {
    if (!std::isfinite(value)) {
        return Color::DefaultTag;
    }
    const double span = effMax - effMin;
    const double t = (span > 1e-12) ? std::clamp((value - effMin) / span, 0.0, 1.0) : 0.5;
    if (m_gradient && !m_gradient->stopsList().isEmpty()) {
        return m_gradient->colorArgbAt(t);
    }
    return detail::sampleColorScale(static_cast<int>(m_colorScale), t);
}

void Heatmap::ensureBounds() const {
    if (!m_boundsDirty) {
        return;
    }
    m_boundsDirty = false;
    double dMin = std::numeric_limits<double>::infinity();
    double dMax = -std::numeric_limits<double>::infinity();
    bool hasFinite = false;
    for (double v : m_matrix) {
        if (std::isfinite(v)) {
            dMin = std::min(dMin, v);
            dMax = std::max(dMax, v);
            hasFinite = true;
        }
    }
    m_hasFiniteData = hasFinite;
    m_dataMin = hasFinite ? dMin : 0.0;
    m_dataMax = hasFinite ? dMax : 1.0;
}

void Heatmap::ensureColorCache(double effMin, double effMax) const {
    const size_t total = static_cast<size_t>(m_rows) * static_cast<size_t>(m_columns);
    const bool needContrast = (m_renderMode == RenderMode::FullBlock) && m_showValues;
    if (!m_colorsDirty && m_cellColors.size() == total && m_cachedColorMin == effMin &&
        m_cachedColorMax == effMax && (!needContrast || m_cellContrastFg.size() == total)) {
        return;
    }
    m_colorsDirty = false;
    m_cachedColorMin = effMin;
    m_cachedColorMax = effMax;
    m_cellColors.resize(total);
    if (needContrast) {
        m_cellContrastFg.resize(total);
    } else {
        m_cellContrastFg.clear();
    }

    const size_t limit = std::min(total, m_matrix.size());
    for (size_t i = 0; i < limit; ++i) {
        const uint32_t c = colorForValue(m_matrix[i], effMin, effMax);
        m_cellColors[i] = c;
        if (needContrast) {
            m_cellContrastFg[i] = detail::contrastForegroundFor(c);
        }
    }
    for (size_t i = limit; i < total; ++i) {
        m_cellColors[i] = Color::DefaultTag;
        if (needContrast) {
            m_cellContrastFg[i] = Color::DefaultTag;
        }
    }
}

void Heatmap::ensureLayout(int w, int h) const {
    if (!m_layoutDirty && m_layout.width == w && m_layout.height == h) {
        return;
    }
    m_layoutDirty = false;
    m_layout = LayoutInfo{};
    m_layout.width = w;
    m_layout.height = h;
    if (w <= 0 || h <= 0) {
        return;
    }

    if (!m_autoRange) {
        m_layout.effMin = m_min;
        m_layout.effMax = m_max;
    } else {
        if (!m_hasExplicitMin || !m_hasExplicitMax) {
            ensureBounds();
        }
        m_layout.effMin = m_hasExplicitMin ? m_min : (m_hasFiniteData ? m_dataMin : 0.0);
        m_layout.effMax = m_hasExplicitMax ? m_max : (m_hasFiniteData ? m_dataMax : 1.0);
    }
    if (m_layout.effMax <= m_layout.effMin) {
        m_layout.effMax = m_layout.effMin + 1.0;
    }

    m_layout.hasTitle = !m_title.isEmpty() && h >= 4;
    const int topY = m_layout.hasTitle ? 1 : 0;
    if (m_layout.hasTitle) {
        int tw = 0;
        m_layout.elidedTitle = detail::elideLabel(m_title, w, &tw);
        m_layout.titleX = std::max(0, (w - tw) / 2);
    }

    int leftCols = 0;
    if (!m_yLabels.isEmpty() && w >= 12) {
        int maxW = 0;
        for (const QString& lbl : m_yLabels) {
            maxW = std::max(maxW, UnicodeText::displayWidth(lbl));
        }
        maxW = std::min(maxW, std::max(3, w / 4));
        if (maxW > 0) {
            m_layout.leftLabelWidth = maxW;
            leftCols = maxW + 1;
        }
    }

    int rightCols = 0;
    QString rawMinStr;
    QString rawMaxStr;
    if (m_showColorBar && w - leftCols >= 12 && h - topY >= 2) {
        rawMinStr = detail::formatNumber(m_layout.effMin, m_valueFormat, m_suffix);
        rawMaxStr = detail::formatNumber(m_layout.effMax, m_valueFormat, m_suffix);
        const int lblW = std::min(8, std::max(UnicodeText::displayWidth(rawMinStr),
                                              UnicodeText::displayWidth(rawMaxStr)));
        m_layout.hasColorBar = true;
        rightCols = 1 + 1 + 1 + lblW; // gap + bar + gap + labels
    }

    int bottomRows = 0;
    if (!m_xLabels.isEmpty() && h - topY >= 3) {
        m_layout.hasXLabels = true;
        bottomRows = 1;
    }

    const int gridW = std::max(0, w - leftCols - rightCols);
    const int gridH = std::max(0, h - topY - bottomRows);
    m_layout.gridRect = QRect(leftCols, topY, gridW, gridH);
    const QRect& gr = m_layout.gridRect;
    if (gr.isEmpty()) {
        return;
    }

    if (m_layout.hasColorBar) {
        m_layout.colorBarRect = QRect(leftCols + gridW + 1, topY, rightCols - 1, gridH);
        const QRect& cb = m_layout.colorBarRect;
        const int maxLblW = std::max(0, cb.width() - 2);
        if (maxLblW > 0) {
            m_layout.maxBarLabel = detail::elideLabel(rawMaxStr, maxLblW);
            m_layout.minBarLabel = detail::elideLabel(rawMinStr, maxLblW);
        }
        if (cb.height() >= 2) {
            const int subH = cb.height() * 2;
            m_layout.colorBarTop.resize(static_cast<size_t>(cb.height()));
            m_layout.colorBarBot.resize(static_cast<size_t>(cb.height()));
            for (int cy = 0; cy < cb.height(); ++cy) {
                const double tTop =
                    1.0 - static_cast<double>(cy * 2) / static_cast<double>(std::max(1, subH - 1));
                const double tBot = 1.0 - static_cast<double>(cy * 2 + 1) /
                                              static_cast<double>(std::max(1, subH - 1));
                const double vTop = m_layout.effMin + tTop * (m_layout.effMax - m_layout.effMin);
                const double vBot = m_layout.effMin + tBot * (m_layout.effMax - m_layout.effMin);
                m_layout.colorBarTop[static_cast<size_t>(cy)] =
                    colorForValue(vTop, m_layout.effMin, m_layout.effMax);
                m_layout.colorBarBot[static_cast<size_t>(cy)] =
                    colorForValue(vBot, m_layout.effMin, m_layout.effMax);
            }
        }
    }

    if (m_layout.leftLabelWidth > 0 && !m_yLabels.isEmpty()) {
        const int n = std::min(static_cast<int>(m_yLabels.size()), std::max(1, m_rows));
        m_layout.yRenderedLabels.reserve(static_cast<size_t>(n));
        int lastY = -1;
        for (int r = 0; r < n; ++r) {
            const int y0 = gr.y() + (r * gr.height()) / std::max(1, n);
            const int y1 = gr.y() + ((r + 1) * gr.height()) / std::max(1, n);
            const int ly = y0 + std::max(0, (y1 - y0 - 1) / 2);
            if (ly == lastY || ly >= gr.y() + gr.height()) {
                continue;
            }
            lastY = ly;
            int lw = 0;
            QString lbl = detail::elideLabel(m_yLabels[r], m_layout.leftLabelWidth, &lw);
            m_layout.yRenderedLabels.push_back(
                {std::max(0, m_layout.leftLabelWidth - lw), ly, std::move(lbl)});
        }
    }

    if (m_layout.hasXLabels && !m_xLabels.isEmpty()) {
        const int n = std::min(static_cast<int>(m_xLabels.size()), std::max(1, m_columns));
        m_layout.xRenderedLabels.reserve(static_cast<size_t>(n));
        const int labelY = gr.y() + gr.height();
        int lastRight = -1;
        for (int c = 0; c < n; ++c) {
            const int x0 = gr.x() + (c * gr.width()) / std::max(1, n);
            const int x1 = gr.x() + ((c + 1) * gr.width()) / std::max(1, n);
            const int bandW = std::max(1, x1 - x0);
            int lw = 0;
            QString lbl = detail::elideLabel(m_xLabels[c], bandW, &lw);
            const int lx = x0 + std::max(0, (bandW - lw) / 2);
            if (lx <= lastRight) {
                continue;
            }
            m_layout.xRenderedLabels.push_back({lx, labelY, std::move(lbl)});
            lastRight = lx + lw;
        }
    }
}

void Heatmap::updateLayout() {
    Item::updateLayout();
    const bool wasDirty = m_layoutDirty || m_layout.width != width() || m_layout.height != height();
    ensureLayout(width(), height());
    ensureColorCache(m_layout.effMin, m_layout.effMax);
    if (m_layout.gridRect != m_publishedGridRect) {
        m_publishedGridRect = m_layout.gridRect;
        emit gridRectChanged();
    }
    if (m_layout.effMin != m_publishedMin || m_layout.effMax != m_publishedMax) {
        m_publishedMin = m_layout.effMin;
        m_publishedMax = m_layout.effMax;
        emit effectiveRangeChanged();
    }
    if (wasDirty) {
        ++m_gridRevision;
        emit gridRevisionChanged();
    }
}

QRect Heatmap::computeCellRect(int row, int col, const LayoutInfo& layout) const {
    const QRect& gr = layout.gridRect;
    if (gr.isEmpty() || row < 0 || col < 0 || row >= m_rows || col >= m_columns) {
        return {};
    }
    const int x0 = gr.x() + (col * gr.width()) / m_columns;
    const int x1 = std::max(x0 + 1, gr.x() + ((col + 1) * gr.width()) / m_columns);
    if (m_renderMode == RenderMode::FullBlock) {
        const int y0 = gr.y() + (row * gr.height()) / m_rows;
        const int y1 = std::max(y0 + 1, gr.y() + ((row + 1) * gr.height()) / m_rows);
        return QRect(x0, y0, x1 - x0, y1 - y0);
    }
    const int subRows = gr.height() * 2;
    const int subY0 = (row * subRows) / m_rows;
    const int subY1 = std::max(subY0 + 1, ((row + 1) * subRows) / m_rows);
    const int y0 = gr.y() + subY0 / 2;
    const int y1 = std::min(gr.y() + gr.height(), gr.y() + (subY1 + 1) / 2);
    return QRect(x0, y0, x1 - x0, std::max(1, y1 - y0));
}

HeatmapHit Heatmap::pickCell(int row, int column) const {
    HeatmapHit hit;
    ensureLayout(width(), height());
    if (m_layout.gridRect.isEmpty() || row < 0 || column < 0 || row >= m_rows ||
        column >= m_columns) {
        return hit;
    }
    hit.valid = true;
    hit.row = row;
    hit.column = column;
    hit.value = valueAt(row, column);
    hit.rowLabel = (row < m_yLabels.size()) ? m_yLabels[row] : QString::number(row);
    hit.columnLabel = (column < m_xLabels.size()) ? m_xLabels[column] : QString::number(column);
    hit.cellRect = computeCellRect(row, column, m_layout);
    return hit;
}

HeatmapHit Heatmap::pick(int cellX, int cellY) const {
    ensureLayout(width(), height());
    const QRect& gr = m_layout.gridRect;
    if (m_rows <= 0 || m_columns <= 0 || !gr.contains(cellX, cellY)) {
        return {};
    }
    const int col =
        std::clamp(((cellX - gr.x()) * m_columns) / std::max(1, gr.width()), 0, m_columns - 1);
    const int row =
        std::clamp(((cellY - gr.y()) * m_rows) / std::max(1, gr.height()), 0, m_rows - 1);
    return pickCell(row, col);
}

void Heatmap::paint(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clipRect) const {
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
        buffer.fillRect(clip.x, clip.y, clip.width, clip.height, " ", Color::DefaultTag,
                        m_backgroundColor.paintedArgb32());
    }

    ensureLayout(w, h);
    const LayoutInfo& layout = m_layout;
    const QRect& gr = layout.gridRect;
    if (gr.isEmpty()) {
        return;
    }

    if (layout.hasTitle) {
        detail::writeClippedText(buffer, absX + layout.titleX, absY, layout.elidedTitle, clip,
                                 Color::resolve(m_titleColor, Color::DefaultTag), Color::DefaultTag,
                                 TextAttribute::Bold);
    }

    // Paint matrix cells from pre-resolved color cache.
    if (m_rows > 0 && m_columns > 0) {
        ensureColorCache(layout.effMin, layout.effMax);
        const size_t colsU = static_cast<size_t>(m_columns);

        if (m_renderMode == RenderMode::HalfBlock) {
            const int subRows = gr.height() * 2;
            for (int cy = 0; cy < gr.height(); ++cy) {
                const int rTop =
                    std::clamp(((cy * 2) * m_rows) / std::max(1, subRows), 0, m_rows - 1);
                const int rBot =
                    std::clamp(((cy * 2 + 1) * m_rows) / std::max(1, subRows), 0, m_rows - 1);
                const size_t topOff = static_cast<size_t>(rTop) * colsU;
                const size_t botOff = static_cast<size_t>(rBot) * colsU;
                for (int cx = 0; cx < gr.width(); ++cx) {
                    const int col =
                        std::clamp((cx * m_columns) / std::max(1, gr.width()), 0, m_columns - 1);
                    const uint32_t topColor = m_cellColors[topOff + static_cast<size_t>(col)];
                    const uint32_t botColor = m_cellColors[botOff + static_cast<size_t>(col)];
                    detail::putClippedCell(buffer, absX + gr.x() + cx, absY + gr.y() + cy,
                                           detail::glyphs::UpperHalf, clip, topColor, botColor,
                                           TextAttribute::None);
                }
            }
        } else {
            for (int r = 0; r < m_rows; ++r) {
                const int y0 = gr.y() + (r * gr.height()) / m_rows;
                const int y1 = gr.y() + ((r + 1) * gr.height()) / m_rows;
                if (y1 <= y0) {
                    continue;
                }
                const size_t rowOff = static_cast<size_t>(r) * colsU;
                for (int c = 0; c < m_columns; ++c) {
                    const int x0 = gr.x() + (c * gr.width()) / m_columns;
                    const int x1 = gr.x() + ((c + 1) * gr.width()) / m_columns;
                    if (x1 <= x0) {
                        continue;
                    }
                    const size_t idx = rowOff + static_cast<size_t>(c);
                    const uint32_t bg = m_cellColors[idx];
                    const uint32_t fg = (m_showValues && idx < m_cellContrastFg.size())
                                            ? m_cellContrastFg[idx]
                                            : Color::DefaultTag;

                    detail::fillClippedRect(buffer, absX + x0, absY + y0, x1 - x0, y1 - y0,
                                            detail::glyphs::Space, clip, fg, bg,
                                            TextAttribute::None);

                    if (m_showValues && (x1 - x0) >= 2) {
                        const double v = valueAt(r, c);
                        int tw = 0;
                        const QString txt = detail::elideLabel(
                            detail::formatNumber(v, m_valueFormat, m_suffix), x1 - x0, &tw);
                        const int tx = x0 + std::max(0, ((x1 - x0) - tw) / 2);
                        const int ty = y0 + (y1 - y0) / 2;
                        detail::writeClippedText(buffer, absX + tx, absY + ty, txt, clip, fg, bg,
                                                 TextAttribute::None);
                    }
                }
            }
        }
    }

    const uint32_t labelFg = Color::resolve(m_labelColor, Color::DefaultTag);

    for (const auto& lbl : layout.yRenderedLabels) {
        detail::writeClippedText(buffer, absX + lbl.x, absY + lbl.y, lbl.text, clip, labelFg);
    }

    for (const auto& lbl : layout.xRenderedLabels) {
        detail::writeClippedText(buffer, absX + lbl.x, absY + lbl.y, lbl.text, clip, labelFg);
    }

    if (layout.hasColorBar && layout.colorBarRect.height() >= 2) {
        const QRect& cb = layout.colorBarRect;
        for (int cy = 0; cy < cb.height() && static_cast<size_t>(cy) < layout.colorBarTop.size();
             ++cy) {
            detail::putClippedCell(buffer, absX + cb.x(), absY + cb.y() + cy,
                                   detail::glyphs::UpperHalf, clip,
                                   layout.colorBarTop[static_cast<size_t>(cy)],
                                   layout.colorBarBot[static_cast<size_t>(cy)]);
        }
        const int lblX = cb.x() + 2;
        if (cb.width() > 2) {
            detail::writeClippedText(buffer, absX + lblX, absY + cb.y(), layout.maxBarLabel, clip,
                                     labelFg, Color::DefaultTag, TextAttribute::Dim);
            detail::writeClippedText(buffer, absX + lblX, absY + cb.y() + cb.height() - 1,
                                     layout.minBarLabel, clip, labelFg, Color::DefaultTag,
                                     TextAttribute::Dim);
        }
    }
}

} // namespace qmltui::charts

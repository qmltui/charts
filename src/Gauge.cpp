#include "Gauge.h"

#include "ChartHelpers.h"

#include <QmlTui/Core/Primitives/UnicodeText.h>
#include <algorithm>
#include <cmath>

namespace qmltui::charts {

namespace {

double normalizeInRange(double value, double lo, double hi) {
    const double span = hi - lo;
    if (!(span > 0.0) || !std::isfinite(span) || !std::isfinite(value)) {
        return 0.0;
    }
    return std::clamp((value - lo) / span, 0.0, 1.0);
}

int indexForValue(double v, double lo, double hi, int length) {
    if (!std::isfinite(v) || length <= 0) {
        return -1;
    }
    const double frac = normalizeInRange(v, lo, hi);
    if (frac <= 0.0) {
        return 0;
    }
    const int idx = static_cast<int>(std::lround(frac * static_cast<double>(length))) - 1;
    return std::clamp(idx, 0, length - 1);
}

} // namespace

Gauge::Gauge(QObject* parent) : Item(parent) {
    setItemFlag(ItemFlag::BoundedSelfPaint, true);
    refreshImplicitSize();
}

void Gauge::refreshImplicitSize() {
    if (m_orientation == Qt::Vertical) {
        setImplicitWidth(m_showScale ? 12 : 8);
        setImplicitHeight(10);
    } else {
        const bool hasHeader = !m_label.isEmpty() || m_showValue;
        const int rows = 1 + (hasHeader ? 1 : 0) + (m_showScale ? 1 : 0);
        setImplicitWidth(20);
        setImplicitHeight(rows);
    }
}

void Gauge::setValue(double value) {
    if (!std::isfinite(value) || m_value == value) {
        return;
    }
    m_value = value;
    emit valueChanged();
    markDirty();
}

void Gauge::setMin(double min) {
    if (!std::isfinite(min) || m_min == min) {
        return;
    }
    m_min = min;
    emit minChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setMax(double max) {
    if (!std::isfinite(max) || m_max == max) {
        return;
    }
    m_max = max;
    emit maxChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setLabel(const QString& label) {
    if (m_label == label) {
        return;
    }
    m_label = label;
    refreshImplicitSize();
    emit labelChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setUnit(const QString& unit) {
    if (m_unit == unit) {
        return;
    }
    m_unit = unit;
    emit unitChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setDecimals(int decimals) {
    const int clamped = std::clamp(decimals, 0, 6);
    if (m_decimals == clamped) {
        return;
    }
    m_decimals = clamped;
    emit decimalsChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setValueFormat(const QString& format) {
    if (m_valueFormat == format) {
        return;
    }
    m_valueFormat = format;
    emit valueFormatChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setShowValue(bool show) {
    if (m_showValue == show) {
        return;
    }
    m_showValue = show;
    refreshImplicitSize();
    emit showValueChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setShowScale(bool show) {
    if (m_showScale == show) {
        return;
    }
    m_showScale = show;
    refreshImplicitSize();
    emit showScaleChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setOrientation(Qt::Orientation orientation) {
    if (m_orientation == orientation) {
        return;
    }
    m_orientation = orientation;
    refreshImplicitSize();
    emit orientationChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setThresholdMode(ThresholdMode mode) {
    if (m_thresholdMode == mode) {
        return;
    }
    m_thresholdMode = mode;
    emit thresholdModeChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setShowThresholdMarkers(bool show) {
    if (m_showThresholdMarkers == show) {
        return;
    }
    m_showThresholdMarkers = show;
    emit showThresholdMarkersChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setInvertThresholds(bool invert) {
    if (m_invertThresholds == invert) {
        return;
    }
    m_invertThresholds = invert;
    emit invertThresholdsChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setWarningThreshold(double threshold) {
    const bool bothNaN = std::isnan(m_warningThreshold) && std::isnan(threshold);
    if (bothNaN || m_warningThreshold == threshold) {
        return;
    }
    m_warningThreshold = threshold;
    emit warningThresholdChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setDangerThreshold(double threshold) {
    const bool bothNaN = std::isnan(m_dangerThreshold) && std::isnan(threshold);
    if (bothNaN || m_dangerThreshold == threshold) {
        return;
    }
    m_dangerThreshold = threshold;
    emit dangerThresholdChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setTargetValue(double target) {
    const bool bothNaN = std::isnan(m_targetValue) && std::isnan(target);
    if (bothNaN || m_targetValue == target) {
        return;
    }
    m_targetValue = target;
    emit targetValueChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setColor(Color color) {
    if (m_color == color) {
        return;
    }
    m_color = color;
    emit colorChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setWarningColor(Color color) {
    if (m_warningColor == color) {
        return;
    }
    m_warningColor = color;
    emit warningColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setDangerColor(Color color) {
    if (m_dangerColor == color) {
        return;
    }
    m_dangerColor = color;
    emit dangerColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setTargetColor(Color color) {
    if (m_targetColor == color) {
        return;
    }
    m_targetColor = color;
    emit targetColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setTrackColor(Color color) {
    if (m_trackColor == color) {
        return;
    }
    m_trackColor = color;
    emit trackColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setLabelColor(Color color) {
    if (m_labelColor == color) {
        return;
    }
    m_labelColor = color;
    emit labelColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setValueColor(Color color) {
    if (m_valueColor == color) {
        return;
    }
    m_valueColor = color;
    emit valueColorChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setGradient(Gradient* gradient) {
    if (m_gradient.data() == gradient) {
        return;
    }
    if (m_gradient) {
        disconnect(m_gradient, nullptr, this, nullptr);
    }
    m_gradient = gradient;
    if (m_gradient) {
        connect(m_gradient, &Gradient::updated, this, [this]() { markDirty(); });
        connect(m_gradient, &QObject::destroyed, this, [this]() {
            m_gradient = nullptr;
            emit gradientChanged();
            emit appearanceChanged();
            markDirty();
        });
    }
    emit gradientChanged();
    emit appearanceChanged();
    markDirty();
}

void Gauge::setBackgroundColor(Color color) {
    if (m_backgroundColor == color) {
        return;
    }
    m_backgroundColor = color;
    emit backgroundColorChanged();
    emit appearanceChanged();
    markDirty();
}

uint32_t Gauge::thresholdColorForValue(double sampleVal) const {
    if (m_invertThresholds) {
        if (std::isfinite(m_dangerThreshold) && sampleVal <= m_dangerThreshold) {
            return Color::resolve(m_dangerColor, Color::fromAnsiIndex(1).argb32());
        }
        if (std::isfinite(m_warningThreshold) && sampleVal <= m_warningThreshold) {
            return Color::resolve(m_warningColor, Color::fromAnsiIndex(3).argb32());
        }
    } else {
        if (std::isfinite(m_dangerThreshold) && sampleVal >= m_dangerThreshold) {
            return Color::resolve(m_dangerColor, Color::fromAnsiIndex(1).argb32());
        }
        if (std::isfinite(m_warningThreshold) && sampleVal >= m_warningThreshold) {
            return Color::resolve(m_warningColor, Color::fromAnsiIndex(3).argb32());
        }
    }
    return Color::resolve(m_color, Color::fromAnsiIndex(2).argb32());
}

uint32_t Gauge::activeFillColor(double normalizedPos, double sampleVal, uint32_t solidColor) const {
    if (m_gradient && !m_gradient->stopsList().isEmpty()) {
        return m_gradient->colorArgbAt(std::clamp(normalizedPos, 0.0, 1.0));
    }
    if (m_thresholdMode == ThresholdMode::Zoned) {
        return thresholdColorForValue(sampleVal);
    }
    return solidColor;
}

QString Gauge::formattedValue() const {
    const double v = std::isfinite(m_value) ? m_value : 0.0;
    if (!m_valueFormat.isEmpty()) {
        return detail::formatNumber(v, m_valueFormat, m_unit);
    }
    QString text = QString::number(v, 'f', m_decimals);
    if (!m_unit.isEmpty()) {
        text += m_unit;
    }
    return text;
}

void Gauge::paintHorizontal(TextGridBuffer& buffer, int absX, int absY,
                            const ClipRect& clip) const {
    const int w = width();
    const int h = height();
    const bool inlineCompact = (h == 1) && (!m_label.isEmpty() || m_showValue) && w >= 12;
    const bool hasHeader = (!m_label.isEmpty() || m_showValue) && h >= 2;
    const bool hasScale = m_showScale && h >= (hasHeader ? 3 : 2);
    const uint32_t solidFillColor = thresholdColorForValue(m_value);
    const uint32_t currentValColor = m_valueColor.isValid() && !m_valueColor.isTransparent()
                                         ? m_valueColor.argb32()
                                         : solidFillColor;

    int barX = 0;
    int barW = w;
    if (inlineCompact) {
        const QString valStr = m_showValue ? formattedValue() : QString();
        const int valW = UnicodeText::displayWidth(valStr);
        int lblW = 0;
        if (!m_label.isEmpty()) {
            const int maxLbl = std::max(0, w - (valW > 0 ? valW + 1 : 0) - 6);
            if (maxLbl > 0) {
                const QString elided = detail::elideLabel(m_label, maxLbl, &lblW);
                detail::writeClippedText(buffer, absX, absY, elided, clip,
                                         Color::resolve(m_labelColor, Color::DefaultTag));
                barX = lblW + 1;
            }
        }
        if (m_showValue && valW > 0) {
            const int vx = std::max(barX + 1, w - valW);
            detail::writeClippedText(buffer, absX + vx, absY, valStr, clip, currentValColor,
                                     Color::DefaultTag, TextAttribute::Bold);
            barW = std::max(1, vx - 1 - barX);
        } else {
            barW = std::max(1, w - barX);
        }
    } else if (hasHeader) {
        const QString valStr = m_showValue ? formattedValue() : QString();
        const int valW = UnicodeText::displayWidth(valStr);
        if (!m_label.isEmpty()) {
            const int availLabel = std::max(0, w - (valW > 0 ? valW + 1 : 0));
            const QString elided = detail::elideLabel(m_label, availLabel);
            detail::writeClippedText(buffer, absX, absY, elided, clip,
                                     Color::resolve(m_labelColor, Color::DefaultTag));
        }
        if (m_showValue && valW > 0) {
            const int vx = std::max(0, w - valW);
            detail::writeClippedText(buffer, absX + vx, absY, valStr, clip, currentValColor,
                                     Color::DefaultTag, TextAttribute::Bold);
        }
    }

    const int barTop = hasHeader ? 1 : 0;
    const int barHeight = std::max(1, h - barTop - (hasScale ? 1 : 0));
    const double frac = normalizeInRange(m_value, m_min, m_max);
    const double fillCols = frac * static_cast<double>(barW);
    const int fullCols = static_cast<int>(std::floor(fillCols));
    const int fracEighths = static_cast<int>(std::lround((fillCols - fullCols) * 8.0));
    const uint32_t trackFg = Color::resolve(m_trackColor, Color::DefaultTag);
    const uint32_t targetFg = Color::resolve(m_targetColor, Color::DefaultTag);
    const uint32_t dangerColRgb = Color::resolve(m_dangerColor, Color::fromAnsiIndex(1).argb32());
    const uint32_t warnColRgb = Color::resolve(m_warningColor, Color::fromAnsiIndex(3).argb32());

    const int warnCol = indexForValue(m_warningThreshold, m_min, m_max, barW);
    const int dangerCol = indexForValue(m_dangerThreshold, m_min, m_max, barW);
    const int targetCol = indexForValue(m_targetValue, m_min, m_max, barW);

    const bool hasGrad = m_gradient && !m_gradient->stopsList().isEmpty();
    const bool constantFill = !hasGrad && (m_thresholdMode == ThresholdMode::Solid);

    for (int col = 0; col < barW; ++col) {
        const bool isTarget = (col == targetCol);
        const bool isFilled = (col < fullCols) || (col == fullCols && fracEighths > 0);
        const bool isMarker = m_showThresholdMarkers && (col == warnCol || col == dangerCol);

        uint32_t colFill = solidFillColor;
        if ((isFilled || isTarget) && !constantFill) {
            const double colT =
                barW > 1 ? static_cast<double>(col) / static_cast<double>(barW - 1) : 1.0;
            const double colVal = m_min + colT * (m_max - m_min);
            colFill = activeFillColor(colT, colVal, solidFillColor);
        }

        const int cellX = absX + barX + col;
        if (isTarget) {
            const uint32_t bg = (col < fullCols) ? colFill : Color::DefaultTag;
            const uint32_t fg = (col < fullCols && m_targetColor.isDefault())
                                    ? detail::contrastForegroundFor(bg)
                                    : targetFg;
            detail::fillClippedRect(buffer, cellX, absY + barTop, 1, barHeight,
                                    detail::glyphs::HeavyV, clip, fg, bg, TextAttribute::Bold);
        } else if (col < fullCols) {
            detail::fillClippedRect(buffer, cellX, absY + barTop, 1, barHeight,
                                    detail::HorizontalBlocks[8], clip, colFill);
        } else if (col == fullCols && fracEighths > 0) {
            detail::fillClippedRect(
                buffer, cellX, absY + barTop, 1, barHeight,
                detail::HorizontalBlocks[static_cast<size_t>(std::clamp(fracEighths, 1, 8))], clip,
                colFill);
        } else if (isMarker) {
            const uint32_t markerColor = (col == dangerCol) ? dangerColRgb : warnColRgb;
            detail::fillClippedRect(buffer, cellX, absY + barTop, 1, barHeight,
                                    detail::glyphs::SolidV, clip, markerColor, Color::DefaultTag,
                                    TextAttribute::Bold);
        } else {
            detail::fillClippedRect(buffer, cellX, absY + barTop, 1, barHeight,
                                    detail::glyphs::LightShade, clip, trackFg, Color::DefaultTag,
                                    TextAttribute::Dim);
        }
    }

    if (hasScale) {
        const int scaleY = absY + h - 1;
        const uint32_t dimFg = Color::resolve(m_labelColor, Color::DefaultTag);
        const QString minStr = detail::formatNumber(m_min, m_valueFormat, m_unit);
        const QString maxStr = detail::formatNumber(m_max, m_valueFormat, m_unit);
        detail::writeClippedText(buffer, absX, scaleY, minStr, clip, dimFg, Color::DefaultTag,
                                 TextAttribute::Dim);
        const int maxW = UnicodeText::displayWidth(maxStr);
        if (w >= UnicodeText::displayWidth(minStr) + maxW + 2) {
            detail::writeClippedText(buffer, absX + w - maxW, scaleY, maxStr, clip, dimFg,
                                     Color::DefaultTag, TextAttribute::Dim);
        }
    }
}

void Gauge::paintVertical(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip) const {
    const int w = width();
    const int h = height();
    const bool hasTopValue = m_showValue && h >= 3;
    const bool hasBottomLabel = !m_label.isEmpty() && h >= (hasTopValue ? 4 : 2);
    const int barTop = hasTopValue ? 1 : 0;
    const int barBottom = h - (hasBottomLabel ? 1 : 0);
    const int barHeight = std::max(1, barBottom - barTop);

    const uint32_t solidFillColor = thresholdColorForValue(m_value);
    const uint32_t currentValColor = m_valueColor.isValid() && !m_valueColor.isTransparent()
                                         ? m_valueColor.argb32()
                                         : solidFillColor;

    if (hasTopValue) {
        int vw = 0;
        const QString valStr = detail::elideLabel(formattedValue(), w, &vw);
        const int vx = std::max(0, (w - vw) / 2);
        detail::writeClippedText(buffer, absX + vx, absY, valStr, clip, currentValColor,
                                 Color::DefaultTag, TextAttribute::Bold);
    }

    // Reserve space for optional vertical scale labels on the right.
    QString minScaleStr;
    QString maxScaleStr;
    int scaleCols = 0;
    const bool hasVertScale = m_showScale && barHeight >= 2 && w >= 6;
    if (hasVertScale) {
        minScaleStr = detail::formatNumber(m_min, m_valueFormat, m_unit);
        maxScaleStr = detail::formatNumber(m_max, m_valueFormat, m_unit);
        const int needed = std::max(UnicodeText::displayWidth(minScaleStr),
                                    UnicodeText::displayWidth(maxScaleStr));
        scaleCols = std::min(needed, std::max(2, w / 2));
    }

    const int availBarArea = hasVertScale ? std::max(1, w - scaleCols - 1) : w;
    const int barW = hasVertScale ? std::max(1, std::min(availBarArea, std::max(2, availBarArea)))
                                  : std::max(1, std::min(w, std::max(2, w / 2)));
    const int totalGroupW = hasVertScale ? (barW + 1 + scaleCols) : barW;
    const int barX = std::max(0, (w - totalGroupW) / 2);

    const double frac = normalizeInRange(m_value, m_min, m_max);
    const double fillRows = frac * static_cast<double>(barHeight);
    const int fullRows = static_cast<int>(std::floor(fillRows));
    const int fracEighths = static_cast<int>(std::lround((fillRows - fullRows) * 8.0));
    const uint32_t trackFg = Color::resolve(m_trackColor, Color::DefaultTag);
    const uint32_t targetFg = Color::resolve(m_targetColor, Color::DefaultTag);
    const uint32_t dangerColRgb = Color::resolve(m_dangerColor, Color::fromAnsiIndex(1).argb32());
    const uint32_t warnColRgb = Color::resolve(m_warningColor, Color::fromAnsiIndex(3).argb32());

    const int warnRow = indexForValue(m_warningThreshold, m_min, m_max, barHeight);
    const int dangerRow = indexForValue(m_dangerThreshold, m_min, m_max, barHeight);
    const int targetRow = indexForValue(m_targetValue, m_min, m_max, barHeight);

    const bool hasGrad = m_gradient && !m_gradient->stopsList().isEmpty();
    const bool constantFill = !hasGrad && (m_thresholdMode == ThresholdMode::Solid);

    for (int r = 0; r < barHeight; ++r) {
        const int y = absY + barBottom - 1 - r;
        const bool isTarget = (r == targetRow);
        const bool isFilled = (r < fullRows) || (r == fullRows && fracEighths > 0);
        const bool isMarker = m_showThresholdMarkers && (r == warnRow || r == dangerRow);

        uint32_t rowFill = solidFillColor;
        if ((isFilled || isTarget) && !constantFill) {
            const double rowT =
                barHeight > 1 ? static_cast<double>(r) / static_cast<double>(barHeight - 1) : 1.0;
            const double rowVal = m_min + rowT * (m_max - m_min);
            rowFill = activeFillColor(rowT, rowVal, solidFillColor);
        }

        if (isTarget) {
            const uint32_t bg = (r < fullRows) ? rowFill : Color::DefaultTag;
            const uint32_t fg = (r < fullRows && m_targetColor.isDefault())
                                    ? detail::contrastForegroundFor(bg)
                                    : targetFg;
            detail::fillClippedRect(buffer, absX + barX, y, barW, 1, detail::glyphs::HeavyH, clip,
                                    fg, bg, TextAttribute::Bold);
        } else if (r < fullRows) {
            detail::fillClippedRect(buffer, absX + barX, y, barW, 1, detail::VerticalBlocks[8],
                                    clip, rowFill);
        } else if (r == fullRows && fracEighths > 0) {
            detail::fillClippedRect(
                buffer, absX + barX, y, barW, 1,
                detail::VerticalBlocks[static_cast<size_t>(std::clamp(fracEighths, 1, 8))], clip,
                rowFill);
        } else if (isMarker) {
            const uint32_t markerColor = (r == dangerRow) ? dangerColRgb : warnColRgb;
            detail::fillClippedRect(buffer, absX + barX, y, barW, 1, detail::glyphs::SolidH, clip,
                                    markerColor, Color::DefaultTag, TextAttribute::Bold);
        } else {
            detail::fillClippedRect(buffer, absX + barX, y, barW, 1, detail::glyphs::LightShade,
                                    clip, trackFg, Color::DefaultTag, TextAttribute::Dim);
        }
    }

    if (hasVertScale && scaleCols > 0) {
        const int sx = absX + barX + barW + 1;
        const uint32_t dimFg = Color::resolve(m_labelColor, Color::DefaultTag);
        detail::writeClippedText(buffer, sx, absY + barTop,
                                 detail::elideLabel(maxScaleStr, scaleCols), clip, dimFg,
                                 Color::DefaultTag, TextAttribute::Dim);
        detail::writeClippedText(buffer, sx, absY + barBottom - 1,
                                 detail::elideLabel(minScaleStr, scaleCols), clip, dimFg,
                                 Color::DefaultTag, TextAttribute::Dim);
    }

    if (hasBottomLabel) {
        int lw = 0;
        const QString lbl = detail::elideLabel(m_label, w, &lw);
        const int lx = std::max(0, (w - lw) / 2);
        detail::writeClippedText(buffer, absX + lx, absY + h - 1, lbl, clip,
                                 Color::resolve(m_labelColor, Color::DefaultTag));
    }
}

void Gauge::paint(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clipRect) const {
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

    if (m_orientation == Qt::Vertical) {
        paintVertical(buffer, absX, absY, clip);
    } else {
        paintHorizontal(buffer, absX, absY, clip);
    }
}

} // namespace qmltui::charts

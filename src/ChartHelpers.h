// Internal: shared math, palette, color-scale, clipping, and fast cell helpers for QmlTui.Charts.
#pragma once

#include <QmlTui/Core/Items/Gradient.h>
#include <QmlTui/Core/Items/Item.h>
#include <QmlTui/Core/Primitives/Color.h>
#include <QmlTui/Core/Primitives/TextGridBuffer.h>
#include <QmlTui/Core/Primitives/UnicodeText.h>
#include <QByteArrayView>
#include <QString>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace qmltui::charts::detail {

inline constexpr std::array<QByteArrayView, 9> VerticalBlocks = {
    QByteArrayView(" ", 1),
    QByteArrayView("\xE2\x96\x81", 3), // ▁
    QByteArrayView("\xE2\x96\x82", 3), // ▂
    QByteArrayView("\xE2\x96\x83", 3), // ▃
    QByteArrayView("\xE2\x96\x84", 3), // ▄
    QByteArrayView("\xE2\x96\x85", 3), // ▅
    QByteArrayView("\xE2\x96\x86", 3), // ▆
    QByteArrayView("\xE2\x96\x87", 3), // ▇
    QByteArrayView("\xE2\x96\x88", 3), // █
};

inline constexpr std::array<QByteArrayView, 9> HorizontalBlocks = {
    QByteArrayView(" ", 1),
    QByteArrayView("\xE2\x96\x8F", 3), // ▏
    QByteArrayView("\xE2\x96\x8E", 3), // ▎
    QByteArrayView("\xE2\x96\x8D", 3), // ▍
    QByteArrayView("\xE2\x96\x8C", 3), // ▌
    QByteArrayView("\xE2\x96\x8B", 3), // ▋
    QByteArrayView("\xE2\x96\x8A", 3), // ▊
    QByteArrayView("\xE2\x96\x89", 3), // ▉
    QByteArrayView("\xE2\x96\x88", 3), // █
};

namespace glyphs {
inline constexpr QByteArrayView Space(" ", 1);
inline constexpr QByteArrayView MiddleDot("\xC2\xB7", 2);      // ·
inline constexpr QByteArrayView DashH("\xE2\x94\x84", 3);      // ┄
inline constexpr QByteArrayView DashV("\xE2\x94\x86", 3);      // ┆
inline constexpr QByteArrayView SolidH("\xE2\x94\x80", 3);     // ─
inline constexpr QByteArrayView SolidV("\xE2\x94\x82", 3);     // │
inline constexpr QByteArrayView HeavyH("\xE2\x94\x81", 3);     // ━
inline constexpr QByteArrayView HeavyV("\xE2\x94\x83", 3);     // ┃
inline constexpr QByteArrayView CornerBL("\xE2\x94\x94", 3);   // └
inline constexpr QByteArrayView CornerBR("\xE2\x94\x98", 3);   // ┘
inline constexpr QByteArrayView TickLeft("\xE2\x94\xA4", 3);   // ┤
inline constexpr QByteArrayView TickRight("\xE2\x94\x9C", 3);  // ├
inline constexpr QByteArrayView TickDown("\xE2\x94\xAC", 3);   // ┬
inline constexpr QByteArrayView LightShade("\xE2\x96\x91", 3); // ░
inline constexpr QByteArrayView Bullet("\xE2\x97\x8F", 3);     // ●
inline constexpr QByteArrayView UpperHalf("\xE2\x96\x80", 3);  // ▀
inline constexpr QByteArrayView LowerHalf("\xE2\x96\x84", 3);  // ▄
inline constexpr QByteArrayView FullBlock("\xE2\x96\x88", 3);  // █
} // namespace glyphs

// Terminal-native ANSI palette cycle for series without an explicit color.
inline Color defaultSeriesColor(int index) {
    static constexpr std::array<int, 6> AnsiCycle = {
        6, // ansi:cyan
        2, // ansi:green
        3, // ansi:yellow
        5, // ansi:magenta
        4, // ansi:blue
        1, // ansi:red
    };
    const int wrapped =
        ((index % static_cast<int>(AnsiCycle.size())) + static_cast<int>(AnsiCycle.size())) %
        static_cast<int>(AnsiCycle.size());
    return Color::fromAnsiIndex(AnsiCycle[static_cast<size_t>(wrapped)]);
}

inline uint32_t resolveSeriesArgb(Color color, int fallbackIndex) {
    if (color.isValid() && !color.isDefault() && !color.isTransparent()) {
        return color.argb32();
    }
    return defaultSeriesColor(fallbackIndex).argb32();
}

struct AxisTicks {
    double min = 0.0;
    double max = 1.0;
    double step = 0.25;
    std::vector<double> values;
};

inline double niceNumber(double range, bool roundResult) {
    if (!(range > 0.0) || !std::isfinite(range)) {
        return 1.0;
    }
    const double exponent = std::floor(std::log10(range));
    const double fraction = range / std::pow(10.0, exponent);
    double niceFraction = 1.0;
    if (roundResult) {
        if (fraction < 1.5) {
            niceFraction = 1.0;
        } else if (fraction < 3.0) {
            niceFraction = 2.0;
        } else if (fraction < 7.0) {
            niceFraction = 5.0;
        } else {
            niceFraction = 10.0;
        }
    } else {
        if (fraction <= 1.0) {
            niceFraction = 1.0;
        } else if (fraction <= 2.0) {
            niceFraction = 2.0;
        } else if (fraction <= 5.0) {
            niceFraction = 5.0;
        } else {
            niceFraction = 10.0;
        }
    }
    return niceFraction * std::pow(10.0, exponent);
}

inline AxisTicks computeAxisTicks(double rawMin, double rawMax, int desiredTicks, bool niceBounds,
                                  bool pinMin, bool pinMax) {
    AxisTicks result;
    if (!std::isfinite(rawMin) || !std::isfinite(rawMax)) {
        rawMin = 0.0;
        rawMax = 1.0;
    }
    if (rawMin > rawMax) {
        std::swap(rawMin, rawMax);
    }
    if (std::abs(rawMax - rawMin) < 1e-12) {
        const double pad = std::max(1.0, std::abs(rawMin) * 0.1);
        if (!pinMin && !pinMax) {
            rawMin -= pad;
            rawMax += pad;
        } else if (!pinMax) {
            rawMax = rawMin + pad;
        } else if (!pinMin) {
            rawMin = rawMax - pad;
        } else {
            rawMax = rawMin + 1.0;
        }
    }

    const int tickTarget = std::clamp(desiredTicks, 2, 16);
    const double span = rawMax - rawMin;

    if (niceBounds) {
        const double niceSpan = niceNumber(span, false);
        const double step = niceNumber(niceSpan / static_cast<double>(tickTarget - 1), true);
        const double snappedMin = pinMin ? rawMin : std::floor(rawMin / step) * step;
        const double snappedMax = pinMax ? rawMax : std::ceil(rawMax / step) * step;

        result.min = snappedMin;
        result.max = (snappedMax > snappedMin) ? snappedMax : (snappedMin + step);
        result.step = step;

        if (!pinMin && !pinMax) {
            const int maxIter = 64;
            const double eps = step * 1e-6;
            for (int i = 0; i < maxIter; ++i) {
                const double v = result.min + static_cast<double>(i) * step;
                if (v > result.max + eps) {
                    break;
                }
                result.values.push_back(std::abs(v) < eps ? 0.0 : v);
            }
        } else {
            const double linearStep =
                (result.max - result.min) / static_cast<double>(tickTarget - 1);
            result.step = linearStep;
            for (int i = 0; i < tickTarget; ++i) {
                const double v = result.min + static_cast<double>(i) * linearStep;
                result.values.push_back(std::abs(v) < 1e-12 ? 0.0 : v);
            }
        }
    } else {
        result.min = rawMin;
        result.max = rawMax;
        result.step = (result.max - result.min) / static_cast<double>(tickTarget - 1);
        for (int i = 0; i < tickTarget; ++i) {
            const double v = result.min + static_cast<double>(i) * result.step;
            result.values.push_back(std::abs(v) < 1e-12 ? 0.0 : v);
        }
    }

    if (result.values.size() < 2) {
        result.values = {result.min, result.max};
    }
    return result;
}

inline QString formatNumber(double value, const QString& format, const QString& suffix,
                            double stepHint = 0.0) {
    if (!std::isfinite(value)) {
        return QStringLiteral("-");
    }
    if (std::abs(value) < 1e-12) {
        value = 0.0;
    }

    QString text;
    if (!format.isEmpty()) {
        // Safe subset of printf-style precision specs (e.g. "%.0f", "%.1f", "%.2f", "%+.1f").
        int decimals = -1;
        bool forceSign = false;
        const int pct = format.indexOf(QLatin1Char('%'));
        if (pct >= 0) {
            int pos = pct + 1;
            if (pos < format.size() && format[pos] == QLatin1Char('+')) {
                forceSign = true;
                ++pos;
            }
            if (pos < format.size() && format[pos] == QLatin1Char('.')) {
                ++pos;
                int digits = 0;
                bool hasDigit = false;
                while (pos < format.size() && format[pos].isDigit()) {
                    digits = digits * 10 + format[pos].digitValue();
                    hasDigit = true;
                    ++pos;
                }
                if (hasDigit) {
                    decimals = std::clamp(digits, 0, 6);
                }
            }
            if (pos < format.size() &&
                (format[pos] == QLatin1Char('f') || format[pos] == QLatin1Char('F'))) {
                const QString prefix = format.left(pct);
                const QString tail = format.mid(pos + 1);
                QString num = QString::number(value, 'f', decimals >= 0 ? decimals : 1);
                if (forceSign && value > 0.0) {
                    num.prepend(QLatin1Char('+'));
                }
                text = prefix + num + tail;
            }
        }
    }

    if (text.isEmpty()) {
        const double absVal = std::abs(value);
        if (absVal >= 1e6) {
            text = QString::number(value / 1e6, 'f', 1) + QLatin1Char('M');
        } else if (absVal >= 1e4) {
            text = QString::number(value / 1e3, 'f', 1) + QLatin1Char('k');
        } else {
            int decimals = 0;
            if (stepHint > 0.0 && std::isfinite(stepHint)) {
                if (stepHint < 0.01) {
                    decimals = 3;
                } else if (stepHint < 0.1) {
                    decimals = 2;
                } else if (stepHint < 1.0) {
                    decimals = 1;
                } else if (std::abs(value - std::round(value)) > 1e-6) {
                    decimals = 1;
                }
            } else if (std::abs(value - std::round(value)) > 1e-6) {
                decimals = absVal < 10.0 ? 2 : 1;
            }
            text = QString::number(value, 'f', decimals);
            if (decimals > 0 && text.contains(QLatin1Char('.'))) {
                while (text.endsWith(QLatin1Char('0'))) {
                    text.chop(1);
                }
                if (text.endsWith(QLatin1Char('.'))) {
                    text.chop(1);
                }
            }
        }
    }

    if (!suffix.isEmpty()) {
        text += suffix;
    }
    return text;
}

inline QString elideLabel(const QString& text, int maxColumns, int* outDisplayWidth = nullptr) {
    if (maxColumns <= 0) {
        if (outDisplayWidth) {
            *outDisplayWidth = 0;
        }
        return {};
    }
    const int fullW = UnicodeText::displayWidth(text);
    if (fullW <= maxColumns) {
        if (outDisplayWidth) {
            *outDisplayWidth = fullW;
        }
        return text;
    }
    if (maxColumns == 1) {
        if (outDisplayWidth) {
            *outDisplayWidth = 1;
        }
        return QStringLiteral("\u2026");
    }
    QString elided = UnicodeText::elideText(text, maxColumns - 1) + QStringLiteral("\u2026");
    if (outDisplayWidth) {
        *outDisplayWidth = UnicodeText::displayWidth(elided);
    }
    return elided;
}

// Liang-Barsky floating-point line clipper against [minX, maxX] x [minY, maxY].
inline bool clipLineSegment(double& x0, double& y0, double& x1, double& y1, double minX,
                            double minY, double maxX, double maxY) noexcept {
    if (!std::isfinite(x0) || !std::isfinite(y0) || !std::isfinite(x1) || !std::isfinite(y1)) {
        return false;
    }
    double t0 = 0.0;
    double t1 = 1.0;
    const double dx = x1 - x0;
    const double dy = y1 - y0;

    auto clipTest = [&](double p, double q) noexcept -> bool {
        if (p == 0.0) {
            return q >= 0.0;
        }
        const double r = q / p;
        if (p < 0.0) {
            if (r > t1) {
                return false;
            }
            if (r > t0) {
                t0 = r;
            }
        } else {
            if (r < t0) {
                return false;
            }
            if (r < t1) {
                t1 = r;
            }
        }
        return true;
    };

    if (!clipTest(-dx, x0 - minX) || !clipTest(dx, maxX - x0) || !clipTest(-dy, y0 - minY) ||
        !clipTest(dy, maxY - y0)) {
        return false;
    }

    const double nx0 = x0 + t0 * dx;
    const double ny0 = y0 + t0 * dy;
    const double nx1 = x0 + t1 * dx;
    const double ny1 = y0 + t1 * dy;
    x0 = nx0;
    y0 = ny0;
    x1 = nx1;
    y1 = ny1;
    return true;
}

// Precomputes a 1D gradient lookup table of length `count` so per-subpixel
// painting does O(1) array lookups instead of repeated stop searches.
inline bool buildGradientLut(const Gradient* gradient, int count, std::vector<uint32_t>& out) {
    if (!gradient || gradient->stopsList().isEmpty() || count <= 0) {
        out.clear();
        return false;
    }
    out.resize(static_cast<size_t>(count));
    if (count == 1) {
        out[0] = Color::paintedArgb32(gradient->colorArgbAt(0.0));
        return true;
    }
    const double inv = 1.0 / static_cast<double>(count - 1);
    for (int i = 0; i < count; ++i) {
        out[static_cast<size_t>(i)] =
            Color::paintedArgb32(gradient->colorArgbAt(static_cast<double>(i) * inv));
    }
    return true;
}

inline void writeClippedText(TextGridBuffer& buffer, int x, int y, const QString& text,
                             const ClipRect& clip, uint32_t fgColor = Color::DefaultTag,
                             uint32_t bgColor = Color::DefaultTag,
                             TextAttribute attributes = TextAttribute::None) {
    if (text.isEmpty() || clip.isEmpty()) {
        return;
    }
    if (y < clip.y || y >= clip.y + clip.height || y < 0 || y >= buffer.height()) {
        return;
    }
    const int minX = std::max(0, clip.x);
    const int maxX = std::min(buffer.width(), clip.x + clip.width);
    if (minX >= maxX) {
        return;
    }

    int cursorX = x;
    GraphemeIterator it(text, true);
    GraphemeRef cluster;
    while (it.next(cluster)) {
        if (cursorX >= maxX) {
            break;
        }
        const int w = cluster.width;
        if (w <= 0) {
            if (cursorX > minX && cursorX <= maxX) {
                buffer.setGrapheme(cursorX, y, cluster.utf16, 0, fgColor, bgColor, attributes,
                                   minX);
            }
            continue;
        }
        if (cursorX + w <= minX) {
            cursorX += w;
            continue;
        }
        if (cursorX < minX || cursorX + w > maxX) {
            cursorX += w;
            continue;
        }
        buffer.setGrapheme(cursorX, y, cluster.utf16, w, fgColor, bgColor, attributes, minX);
        cursorX += w;
    }
}

// Fast single-cell write for 1-column UTF-8 glyphs (Braille, blocks, box chars),
// avoiding redundant bounds checks and out-of-line setGrapheme dispatch.
inline void putClippedCell(TextGridBuffer& buffer, int x, int y, QByteArrayView utf8,
                           const ClipRect& clip, uint32_t fgColor = Color::DefaultTag,
                           uint32_t bgColor = Color::DefaultTag,
                           TextAttribute attributes = TextAttribute::None) {
    if (x < clip.x || x >= clip.x + clip.width || y < clip.y || y >= clip.y + clip.height) {
        return;
    }
    if (x < 0 || x >= buffer.width() || y < 0 || y >= buffer.height()) {
        return;
    }
    const uint32_t fg = Color::paintedArgb32(fgColor);
    const uint32_t bg = Color::paintedArgb32(bgColor);
    buffer.splitWideGlyphSpan(x, y, 1);
    Cell& cell = buffer.cellAt(x, y);
    cell.fgColor = fg;
    if ((bg >> 24) != 0) {
        cell.bgColor = bg;
    }
    cell.attributes = attributes;
    cell.linkId = buffer.activeLinkId();
    cell.setCharacter(utf8);
    cell.displayWidth = 1;
    cell.continuation = false;
}

// Fast span-clipped rectangle fill for solid bar bodies and heatmap tiles;
// splits wide glyphs once per row instead of once per cell.
inline void fillClippedRect(TextGridBuffer& buffer, int x, int y, int width, int height,
                            QByteArrayView utf8, const ClipRect& clip,
                            uint32_t fgColor = Color::DefaultTag,
                            uint32_t bgColor = Color::DefaultTag,
                            TextAttribute attributes = TextAttribute::None) {
    if (width <= 0 || height <= 0 || clip.isEmpty()) {
        return;
    }
    const int x0 = std::max({x, clip.x, 0});
    const int y0 = std::max({y, clip.y, 0});
    const int x1 = std::min({x + width, clip.x + clip.width, buffer.width()});
    const int y1 = std::min({y + height, clip.y + clip.height, buffer.height()});
    if (x0 >= x1 || y0 >= y1) {
        return;
    }
    const uint32_t fg = Color::paintedArgb32(fgColor);
    const uint32_t bg = Color::paintedArgb32(bgColor);
    const bool hasBg = (bg >> 24) != 0;
    const uint8_t linkId = buffer.activeLinkId();
    const int spanW = x1 - x0;
    for (int cy = y0; cy < y1; ++cy) {
        buffer.splitWideGlyphSpan(x0, cy, spanW);
        for (int cx = x0; cx < x1; ++cx) {
            Cell& cell = buffer.cellAt(cx, cy);
            cell.fgColor = fg;
            if (hasBg) {
                cell.bgColor = bg;
            }
            cell.attributes = attributes;
            cell.linkId = linkId;
            cell.setCharacter(utf8);
            cell.displayWidth = 1;
            cell.continuation = false;
        }
    }
}

inline uint32_t contrastForegroundFor(uint32_t argb) {
    const uint32_t rgb = Color::toArgb(argb);
    const uint32_t r = (rgb >> 16) & 0xFFU;
    const uint32_t g = (rgb >> 8) & 0xFFU;
    const uint32_t b = rgb & 0xFFU;
    // 0.2126*r + 0.7152*g + 0.0722*b > 0.52 * 255 (= 132.6)
    const uint32_t lum2550 = 2126U * r + 7152U * g + 722U * b;
    return lum2550 > 1326000U ? 0xFF101010U : 0xFFF5F5F5U;
}

inline uint32_t packRgb(int r, int g, int b) {
    const uint32_t cr = static_cast<uint32_t>(std::clamp(r, 0, 255));
    const uint32_t cg = static_cast<uint32_t>(std::clamp(g, 0, 255));
    const uint32_t cb = static_cast<uint32_t>(std::clamp(b, 0, 255));
    return 0xFF000000U | (cr << 16) | (cg << 8) | cb;
}

inline uint32_t interpolateStops(const std::array<std::array<int, 3>, 6>& stops, double t) {
    const double clamped = std::clamp(t, 0.0, 1.0);
    const double scaled = clamped * static_cast<double>(stops.size() - 1);
    const size_t i0 = std::min(static_cast<size_t>(std::floor(scaled)), stops.size() - 1);
    const size_t i1 = std::min(i0 + 1, stops.size() - 1);
    const double frac = scaled - static_cast<double>(i0);
    const int r =
        static_cast<int>(std::lround(stops[i0][0] + (stops[i1][0] - stops[i0][0]) * frac));
    const int g =
        static_cast<int>(std::lround(stops[i0][1] + (stops[i1][1] - stops[i0][1]) * frac));
    const int b =
        static_cast<int>(std::lround(stops[i0][2] + (stops[i1][2] - stops[i0][2]) * frac));
    return packRgb(r, g, b);
}

// Perceptual 6-stop color ramps for Heatmap (0=Viridis, 1=Plasma, 2=Inferno, 3=Thermal, 4=Mono).
inline uint32_t sampleColorScale(int scale, double t) {
    static constexpr std::array<std::array<int, 3>, 6> Viridis = {{
        {68, 1, 84},
        {59, 82, 139},
        {33, 145, 140},
        {94, 201, 98},
        {189, 223, 38},
        {253, 231, 37},
    }};
    static constexpr std::array<std::array<int, 3>, 6> Plasma = {{
        {13, 8, 135},
        {106, 0, 168},
        {177, 42, 144},
        {225, 100, 98},
        {252, 166, 54},
        {240, 249, 33},
    }};
    static constexpr std::array<std::array<int, 3>, 6> Inferno = {{
        {0, 0, 4},
        {66, 10, 104},
        {147, 38, 103},
        {221, 81, 58},
        {252, 165, 10},
        {252, 255, 164},
    }};
    static constexpr std::array<std::array<int, 3>, 6> Thermal = {{
        {20, 45, 110},
        {25, 130, 196},
        {82, 183, 136},
        {244, 211, 94},
        {247, 127, 0},
        {214, 40, 40},
    }};
    static constexpr std::array<std::array<int, 3>, 6> Mono = {{
        {22, 22, 26},
        {68, 72, 80},
        {118, 124, 134},
        {168, 174, 184},
        {214, 218, 226},
        {250, 250, 252},
    }};

    switch (scale) {
    case 1:
        return interpolateStops(Plasma, t);
    case 2:
        return interpolateStops(Inferno, t);
    case 3:
        return interpolateStops(Thermal, t);
    case 4:
        return interpolateStops(Mono, t);
    case 0:
    default:
        return interpolateStops(Viridis, t);
    }
}

} // namespace qmltui::charts::detail

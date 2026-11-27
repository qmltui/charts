#pragma once

#include "AbstractSeries.h"

namespace qmltui::charts {

// Scatter series plotting discrete markers in subpixel space (Dot, Cross) or
// at character-cell resolution with a Unicode glyph.
class ScatterSeries : public AbstractSeries {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(qmltui::charts::ScatterSeries::MarkerStyle markerStyle READ markerStyle WRITE
                   setMarkerStyle NOTIFY markerStyleChanged)
    Q_PROPERTY(QString markerGlyph READ markerGlyph WRITE setMarkerGlyph NOTIFY markerGlyphChanged)

public:
    enum class MarkerStyle : uint8_t { Dot, Cross, Glyph };
    Q_ENUM(MarkerStyle)

    explicit ScatterSeries(QObject* parent = nullptr);

    Kind kind() const noexcept override { return Kind::Scatter; }

    MarkerStyle markerStyle() const { return m_markerStyle; }
    void setMarkerStyle(MarkerStyle style);

    QString markerGlyph() const { return m_markerGlyph; }
    void setMarkerGlyph(const QString& glyph);

signals:
    void markerStyleChanged();
    void markerGlyphChanged();

private:
    MarkerStyle m_markerStyle = MarkerStyle::Dot;
    QString m_markerGlyph = QStringLiteral("\u25CF"); // ●
};

} // namespace qmltui::charts

#include "ScatterSeries.h"

namespace qmltui::charts {

ScatterSeries::ScatterSeries(QObject* parent) : AbstractSeries(parent) {}

void ScatterSeries::setMarkerStyle(MarkerStyle style) {
    if (m_markerStyle == style) {
        return;
    }
    m_markerStyle = style;
    emit markerStyleChanged();
    emit appearanceChanged();
}

void ScatterSeries::setMarkerGlyph(const QString& glyph) {
    if (m_markerGlyph == glyph) {
        return;
    }
    m_markerGlyph = glyph;
    emit markerGlyphChanged();
    emit appearanceChanged();
}

} // namespace qmltui::charts

#include "AreaSeries.h"

#include <cmath>

namespace qmltui::charts {

AreaSeries::AreaSeries(QObject* parent) : AbstractSeries(parent) {}

void AreaSeries::setStepped(bool stepped) {
    if (m_stepped == stepped) {
        return;
    }
    m_stepped = stepped;
    emit steppedChanged();
    emit appearanceChanged();
}

void AreaSeries::setShowMarkers(bool show) {
    if (m_showMarkers == show) {
        return;
    }
    m_showMarkers = show;
    emit showMarkersChanged();
    emit appearanceChanged();
}

void AreaSeries::setBaseline(double baseline) {
    if (!std::isfinite(baseline) || m_baseline == baseline) {
        return;
    }
    m_baseline = baseline;
    emit baselineChanged();
    emit appearanceChanged();
}

void AreaSeries::setFillColor(Color color) {
    if (m_fillColor == color) {
        return;
    }
    m_fillColor = color;
    emit fillColorChanged();
    emit appearanceChanged();
}

void AreaSeries::setFillDim(bool dim) {
    if (m_fillDim == dim) {
        return;
    }
    m_fillDim = dim;
    emit fillDimChanged();
    emit appearanceChanged();
}

void AreaSeries::setDrawOutline(bool draw) {
    if (m_drawOutline == draw) {
        return;
    }
    m_drawOutline = draw;
    emit drawOutlineChanged();
    emit appearanceChanged();
}

void AreaSeries::setFillStyle(FillStyle style) {
    if (m_fillStyle == style) {
        return;
    }
    m_fillStyle = style;
    emit fillStyleChanged();
    emit appearanceChanged();
}

} // namespace qmltui::charts

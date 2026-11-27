#include "LineSeries.h"

namespace qmltui::charts {

LineSeries::LineSeries(QObject* parent) : AbstractSeries(parent) {}

void LineSeries::setClosed(bool closed) {
    if (m_closed == closed) {
        return;
    }
    m_closed = closed;
    emit closedChanged();
    emit appearanceChanged();
}

void LineSeries::setStepped(bool stepped) {
    if (m_stepped == stepped) {
        return;
    }
    m_stepped = stepped;
    emit steppedChanged();
    emit appearanceChanged();
}

void LineSeries::setShowMarkers(bool show) {
    if (m_showMarkers == show) {
        return;
    }
    m_showMarkers = show;
    emit showMarkersChanged();
    emit appearanceChanged();
}

} // namespace qmltui::charts

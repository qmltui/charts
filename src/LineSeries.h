#pragma once

#include "AbstractSeries.h"

namespace qmltui::charts {

// Polyline series rendered in subpixel Braille or HalfBlock space.
// Supports closed loops (for XY phase orbits), stepped transitions, and point markers.
class LineSeries : public AbstractSeries {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool closed READ closed WRITE setClosed NOTIFY closedChanged)
    Q_PROPERTY(bool stepped READ stepped WRITE setStepped NOTIFY steppedChanged)
    Q_PROPERTY(bool showMarkers READ showMarkers WRITE setShowMarkers NOTIFY showMarkersChanged)

public:
    explicit LineSeries(QObject* parent = nullptr);

    Kind kind() const noexcept override { return Kind::Line; }

    bool closed() const { return m_closed; }
    void setClosed(bool closed);

    bool stepped() const { return m_stepped; }
    void setStepped(bool stepped);

    bool showMarkers() const { return m_showMarkers; }
    void setShowMarkers(bool show);

signals:
    void closedChanged();
    void steppedChanged();
    void showMarkersChanged();

private:
    bool m_closed = false;
    bool m_stepped = false;
    bool m_showMarkers = false;
};

} // namespace qmltui::charts

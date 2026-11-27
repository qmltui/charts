#pragma once

#include "AbstractSeries.h"

namespace qmltui::charts {

// Area-under-curve series filling between data samples and baseline, with
// optional solid or dithered fill, stepped transitions, and crisp top outline.
class AreaSeries : public AbstractSeries {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool stepped READ stepped WRITE setStepped NOTIFY steppedChanged)
    Q_PROPERTY(bool showMarkers READ showMarkers WRITE setShowMarkers NOTIFY showMarkersChanged)
    Q_PROPERTY(double baseline READ baseline WRITE setBaseline NOTIFY baselineChanged)
    Q_PROPERTY(qmltui::Color fillColor READ fillColor WRITE setFillColor NOTIFY fillColorChanged)
    Q_PROPERTY(bool fillDim READ fillDim WRITE setFillDim NOTIFY fillDimChanged)
    Q_PROPERTY(bool drawOutline READ drawOutline WRITE setDrawOutline NOTIFY drawOutlineChanged)
    Q_PROPERTY(qmltui::charts::AreaSeries::FillStyle fillStyle READ fillStyle WRITE setFillStyle
                   NOTIFY fillStyleChanged)

public:
    enum class FillStyle : uint8_t { Solid, Dithered };
    Q_ENUM(FillStyle)

    explicit AreaSeries(QObject* parent = nullptr);

    Kind kind() const noexcept override { return Kind::Area; }

    bool stepped() const { return m_stepped; }
    void setStepped(bool stepped);

    bool showMarkers() const { return m_showMarkers; }
    void setShowMarkers(bool show);

    double baseline() const { return m_baseline; }
    void setBaseline(double baseline);

    Color fillColor() const { return m_fillColor; }
    void setFillColor(Color color);

    bool fillDim() const { return m_fillDim; }
    void setFillDim(bool dim);

    bool drawOutline() const { return m_drawOutline; }
    void setDrawOutline(bool draw);

    FillStyle fillStyle() const { return m_fillStyle; }
    void setFillStyle(FillStyle style);

signals:
    void steppedChanged();
    void showMarkersChanged();
    void baselineChanged();
    void fillColorChanged();
    void fillDimChanged();
    void drawOutlineChanged();
    void fillStyleChanged();

private:
    bool m_stepped = false;
    bool m_showMarkers = false;
    double m_baseline = 0.0;
    Color m_fillColor = Color::Invalid;
    bool m_fillDim = true;
    bool m_drawOutline = true;
    FillStyle m_fillStyle = FillStyle::Solid;
};

} // namespace qmltui::charts

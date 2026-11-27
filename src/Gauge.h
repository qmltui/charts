#pragma once

#include <QmlTui/Core/Items/Gradient.h>
#include <QmlTui/Core/Items/Item.h>
#include <QmlTui/Core/Primitives/Color.h>
#include <QPointer>
#include <QString>
#include <Qt>
#include <cstdint>
#include <limits>

namespace qmltui::charts {

// Linear telemetry and industrial meter rendered with 1/8-cell sub-block
// precision in Horizontal or Vertical orientation, supporting Solid or Zoned
// warning/danger thresholds (high or inverted low-bound alarms), optional
// threshold markers, bullet-chart target markers, compact 1-row inline layout,
// and min/max scale labels.
class Gauge : public Item {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(double value READ value WRITE setValue NOTIFY valueChanged)
    Q_PROPERTY(double min READ min WRITE setMin NOTIFY minChanged)
    Q_PROPERTY(double max READ max WRITE setMax NOTIFY maxChanged)

    Q_PROPERTY(QString label READ label WRITE setLabel NOTIFY labelChanged)
    Q_PROPERTY(QString unit READ unit WRITE setUnit NOTIFY unitChanged)
    Q_PROPERTY(int decimals READ decimals WRITE setDecimals NOTIFY decimalsChanged)
    // Optional printf-style override (e.g. "%.1f"); when empty, uses `decimals`.
    Q_PROPERTY(QString valueFormat READ valueFormat WRITE setValueFormat NOTIFY valueFormatChanged)
    Q_PROPERTY(bool showValue READ showValue WRITE setShowValue NOTIFY showValueChanged)
    Q_PROPERTY(bool showScale READ showScale WRITE setShowScale NOTIFY showScaleChanged)

    Q_PROPERTY(
        Qt::Orientation orientation READ orientation WRITE setOrientation NOTIFY orientationChanged)
    Q_PROPERTY(ThresholdMode thresholdMode READ thresholdMode WRITE setThresholdMode NOTIFY
                   thresholdModeChanged)
    Q_PROPERTY(bool showThresholdMarkers READ showThresholdMarkers WRITE setShowThresholdMarkers
                   NOTIFY showThresholdMarkersChanged)
    // When true, warning/danger trigger when value <= threshold (e.g. low battery/pressure).
    Q_PROPERTY(bool invertThresholds READ invertThresholds WRITE setInvertThresholds NOTIFY
                   invertThresholdsChanged)

    Q_PROPERTY(double warningThreshold READ warningThreshold WRITE setWarningThreshold NOTIFY
                   warningThresholdChanged)
    Q_PROPERTY(double dangerThreshold READ dangerThreshold WRITE setDangerThreshold NOTIFY
                   dangerThresholdChanged)
    // Optional bullet-chart target/setpoint marker (NaN disables).
    Q_PROPERTY(double targetValue READ targetValue WRITE setTargetValue NOTIFY targetValueChanged)

    Q_PROPERTY(qmltui::Color color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(qmltui::Color warningColor READ warningColor WRITE setWarningColor NOTIFY
                   warningColorChanged)
    Q_PROPERTY(
        qmltui::Color dangerColor READ dangerColor WRITE setDangerColor NOTIFY dangerColorChanged)
    Q_PROPERTY(
        qmltui::Color targetColor READ targetColor WRITE setTargetColor NOTIFY targetColorChanged)
    Q_PROPERTY(
        qmltui::Color trackColor READ trackColor WRITE setTrackColor NOTIFY trackColorChanged)
    Q_PROPERTY(
        qmltui::Color labelColor READ labelColor WRITE setLabelColor NOTIFY labelColorChanged)
    Q_PROPERTY(
        qmltui::Color valueColor READ valueColor WRITE setValueColor NOTIFY valueColorChanged)
    Q_PROPERTY(qmltui::Gradient* gradient READ gradient WRITE setGradient NOTIFY gradientChanged)
    Q_PROPERTY(qmltui::Color backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY
                   backgroundColorChanged)

public:
    enum class ThresholdMode : uint8_t { Solid, Zoned };
    Q_ENUM(ThresholdMode)

    explicit Gauge(QObject* parent = nullptr);

    double value() const { return m_value; }
    void setValue(double value);

    double min() const { return m_min; }
    void setMin(double min);

    double max() const { return m_max; }
    void setMax(double max);

    QString label() const { return m_label; }
    void setLabel(const QString& label);

    QString unit() const { return m_unit; }
    void setUnit(const QString& unit);

    int decimals() const { return m_decimals; }
    void setDecimals(int decimals);

    QString valueFormat() const { return m_valueFormat; }
    void setValueFormat(const QString& format);

    bool showValue() const { return m_showValue; }
    void setShowValue(bool show);

    bool showScale() const { return m_showScale; }
    void setShowScale(bool show);

    Qt::Orientation orientation() const { return m_orientation; }
    void setOrientation(Qt::Orientation orientation);

    ThresholdMode thresholdMode() const { return m_thresholdMode; }
    void setThresholdMode(ThresholdMode mode);

    bool showThresholdMarkers() const { return m_showThresholdMarkers; }
    void setShowThresholdMarkers(bool show);

    bool invertThresholds() const { return m_invertThresholds; }
    void setInvertThresholds(bool invert);

    double warningThreshold() const { return m_warningThreshold; }
    void setWarningThreshold(double threshold);

    double dangerThreshold() const { return m_dangerThreshold; }
    void setDangerThreshold(double threshold);

    double targetValue() const { return m_targetValue; }
    void setTargetValue(double target);

    Color color() const { return m_color; }
    void setColor(Color color);

    Color warningColor() const { return m_warningColor; }
    void setWarningColor(Color color);

    Color dangerColor() const { return m_dangerColor; }
    void setDangerColor(Color color);

    Color targetColor() const { return m_targetColor; }
    void setTargetColor(Color color);

    Color trackColor() const { return m_trackColor; }
    void setTrackColor(Color color);

    Color labelColor() const { return m_labelColor; }
    void setLabelColor(Color color);

    Color valueColor() const { return m_valueColor; }
    void setValueColor(Color color);

    Gradient* gradient() const { return m_gradient.data(); }
    void setGradient(Gradient* gradient);

    Color backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(Color color);

    void paint(TextGridBuffer& buffer, int absX, int absY,
               const ClipRect& clipRect = ClipRect()) const override;

signals:
    void valueChanged();
    void minChanged();
    void maxChanged();
    void labelChanged();
    void unitChanged();
    void decimalsChanged();
    void valueFormatChanged();
    void showValueChanged();
    void showScaleChanged();
    void orientationChanged();
    void thresholdModeChanged();
    void showThresholdMarkersChanged();
    void invertThresholdsChanged();
    void warningThresholdChanged();
    void dangerThresholdChanged();
    void targetValueChanged();
    void colorChanged();
    void warningColorChanged();
    void dangerColorChanged();
    void targetColorChanged();
    void trackColorChanged();
    void labelColorChanged();
    void valueColorChanged();
    void gradientChanged();
    void backgroundColorChanged();
    void appearanceChanged();

private:
    void refreshImplicitSize();
    uint32_t thresholdColorForValue(double sampleVal) const;
    uint32_t activeFillColor(double normalizedPos, double sampleVal, uint32_t solidColor) const;
    QString formattedValue() const;

    void paintHorizontal(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip) const;
    void paintVertical(TextGridBuffer& buffer, int absX, int absY, const ClipRect& clip) const;

    double m_value = 0.0;
    double m_min = 0.0;
    double m_max = 100.0;

    QString m_label;
    QString m_unit;
    int m_decimals = 0;
    QString m_valueFormat;
    bool m_showValue = true;
    bool m_showScale = false;

    Qt::Orientation m_orientation = Qt::Horizontal;
    ThresholdMode m_thresholdMode = ThresholdMode::Solid;
    bool m_showThresholdMarkers = false;
    bool m_invertThresholds = false;

    double m_warningThreshold = std::numeric_limits<double>::quiet_NaN();
    double m_dangerThreshold = std::numeric_limits<double>::quiet_NaN();
    double m_targetValue = std::numeric_limits<double>::quiet_NaN();

    Color m_color = Color::fromAnsiIndex(2);        // ansi:green
    Color m_warningColor = Color::fromAnsiIndex(3); // ansi:yellow
    Color m_dangerColor = Color::fromAnsiIndex(1);  // ansi:red
    Color m_targetColor = Color::Default;
    Color m_trackColor = Color::Default;
    Color m_labelColor = Color::Default;
    Color m_valueColor = Color::Invalid;
    QPointer<Gradient> m_gradient;
    Color m_backgroundColor = Color::Transparent;
};

} // namespace qmltui::charts

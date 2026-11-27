#include "ReferenceLine.h"

#include <cmath>

namespace qmltui::charts {

ReferenceLine::ReferenceLine(QObject* parent) : QObject(parent) {}

void ReferenceLine::setOrientation(Qt::Orientation orientation) {
    if (m_orientation == orientation) {
        return;
    }
    m_orientation = orientation;
    emit orientationChanged();
    emit changed();
}

void ReferenceLine::setValue(double value) {
    if (!std::isfinite(value) || m_value == value) {
        return;
    }
    m_value = value;
    emit valueChanged();
    emit changed();
}

void ReferenceLine::setAxis(ValueAxis* axis) {
    if (m_axis.data() == axis) {
        return;
    }
    if (m_axis) {
        disconnect(m_axis, &QObject::destroyed, this, nullptr);
    }
    m_axis = axis;
    if (m_axis) {
        connect(m_axis, &QObject::destroyed, this, [this]() {
            m_axis = nullptr;
            emit axisChanged();
            emit changed();
        });
    }
    emit axisChanged();
    emit changed();
}

void ReferenceLine::setLabel(const QString& label) {
    if (m_label == label) {
        return;
    }
    m_label = label;
    emit labelChanged();
    emit changed();
}

void ReferenceLine::setColor(Color color) {
    if (m_color == color) {
        return;
    }
    m_color = color;
    emit colorChanged();
    emit changed();
}

void ReferenceLine::setDashed(bool dashed) {
    if (m_dashed == dashed) {
        return;
    }
    m_dashed = dashed;
    emit dashedChanged();
    emit changed();
}

void ReferenceLine::setDim(bool dim) {
    if (m_dim == dim) {
        return;
    }
    m_dim = dim;
    emit dimChanged();
    emit changed();
}

void ReferenceLine::setVisible(bool visible) {
    if (m_visible == visible) {
        return;
    }
    m_visible = visible;
    emit visibleChanged();
    emit changed();
}

void ReferenceLine::setIncludeInRange(bool include) {
    if (m_includeInRange == include) {
        return;
    }
    m_includeInRange = include;
    emit includeInRangeChanged();
    emit changed();
}

void ReferenceLine::setBehindData(bool behind) {
    if (m_behindData == behind) {
        return;
    }
    m_behindData = behind;
    emit behindDataChanged();
    emit changed();
}

} // namespace qmltui::charts

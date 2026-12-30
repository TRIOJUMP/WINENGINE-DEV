#include "WaveformWidget.hpp"

#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace win::tools::qt {

WaveformWidget::WaveformWidget(QWidget* parent)
    : QWidget(parent) {
    setMinimumHeight(180);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setToolTip(tr("Click or drag on the waveform to seek."));
}

void WaveformWidget::setPeaks(std::vector<float> peaks) {
    m_peaks = std::move(peaks);
    update();
}

void WaveformWidget::setDuration(float seconds) {
    m_duration = std::max(0.f, seconds);
    update();
}

void WaveformWidget::setPosition(float seconds) {
    m_position = std::clamp(seconds, 0.f, m_duration);
    update();
}

void WaveformWidget::setSeekHandler(std::function<void(float)> handler) {
    m_seekHandler = std::move(handler);
}

void WaveformWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(19, 24, 32));
    const QRectF area = rect().adjusted(12, 12, -12, -12);
    painter.setPen(QPen(QColor(61, 75, 94), 1));
    painter.drawRect(area);
    const qreal middle = area.center().y();
    painter.setPen(QPen(QColor(61, 75, 94), 1));
    painter.drawLine(QPointF(area.left(), middle), QPointF(area.right(), middle));
    if (!m_peaks.empty()) {
        painter.setPen(QPen(QColor(72, 196, 160), 1));
        const qreal bucketWidth = area.width() / m_peaks.size();
        for (std::size_t i = 0; i < m_peaks.size(); ++i) {
            const qreal height = std::clamp<qreal>(m_peaks[i], 0.0, 1.0) *
                                 area.height() * 0.46;
            const qreal x = area.left() + (static_cast<qreal>(i) + 0.5) * bucketWidth;
            painter.drawLine(QPointF(x, middle - height), QPointF(x, middle + height));
        }
    } else {
        painter.setPen(QColor(155, 165, 180));
        painter.drawText(area, Qt::AlignCenter, tr("Open an audio file to display its waveform"));
    }
    if (m_duration > 0.f) {
        const qreal x = area.left() + area.width() * (m_position / m_duration);
        painter.setPen(QPen(QColor(255, 190, 85), 2));
        painter.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
    }
}

void WaveformWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        seekAt(event->pos());
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void WaveformWidget::mouseMoveEvent(QMouseEvent* event) {
    if (event->buttons() & Qt::LeftButton) {
        seekAt(event->pos());
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void WaveformWidget::seekAt(const QPoint& point) {
    if (!m_seekHandler || m_duration <= 0.f) {
        return;
    }
    const QRectF area = rect().adjusted(12, 12, -12, -12);
    const float ratio = std::clamp(
        static_cast<float>((point.x() - area.left()) / area.width()), 0.f, 1.f);
    m_seekHandler(ratio * m_duration);
}

} // namespace win::tools::qt

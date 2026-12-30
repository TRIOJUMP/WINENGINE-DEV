#include "GridGraphicsView.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace win::tools::qt {

GridGraphicsView::GridGraphicsView(QWidget* parent)
    : QGraphicsView(parent) {
    setRenderHint(QPainter::Antialiasing);
    setBackgroundBrush(QColor(22, 27, 35));
    setDragMode(QGraphicsView::NoDrag);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setFocusPolicy(Qt::StrongFocus);
}

void GridGraphicsView::resetCamera() {
    resetTransform();
    if (scene()) {
        centerOn(scene()->sceneRect().center());
    } else {
        centerOn(0, 0);
    }
}

void GridGraphicsView::drawBackground(QPainter* painter, const QRectF& rect) {
    painter->fillRect(rect, QColor(22, 27, 35));
    const qreal scale = transform().m11();
    qreal gridSpacing = 16.0;
    while (gridSpacing * scale < 12.0) gridSpacing *= 2.0;
    while (gridSpacing * scale > 64.0) gridSpacing *= 0.5;

    QPen gridPen(QColor(39, 48, 61), 0);
    painter->setPen(gridPen);
    const qreal left = std::floor(rect.left() / gridSpacing) * gridSpacing;
    const qreal top = std::floor(rect.top() / gridSpacing) * gridSpacing;
    for (qreal x = left; x <= rect.right(); x += gridSpacing) {
        painter->drawLine(QLineF(x, rect.top(), x, rect.bottom()));
    }
    for (qreal y = top; y <= rect.bottom(); y += gridSpacing) {
        painter->drawLine(QLineF(rect.left(), y, rect.right(), y));
    }

    QPen axisPen(QColor(90, 151, 196), 0);
    painter->setPen(axisPen);
    painter->drawLine(QLineF(0, rect.top(), 0, rect.bottom()));
    painter->drawLine(QLineF(rect.left(), 0, rect.right(), 0));
}

void GridGraphicsView::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::RightButton || event->button() == Qt::MiddleButton) {
        m_panning = true;
        m_panStart = event->pos();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void GridGraphicsView::mouseMoveEvent(QMouseEvent* event) {
    if (m_panning) {
        const QPoint delta = event->pos() - m_panStart;
        m_panStart = event->pos();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void GridGraphicsView::mouseReleaseEvent(QMouseEvent* event) {
    if (m_panning && (event->button() == Qt::RightButton ||
                      event->button() == Qt::MiddleButton)) {
        m_panning = false;
        setCursor(Qt::ArrowCursor);
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void GridGraphicsView::wheelEvent(QWheelEvent* event) {
    const qreal factor = event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
    scale(factor, factor);
    event->accept();
}

void GridGraphicsView::keyPressEvent(QKeyEvent* event) {
    if (event->key() == Qt::Key_Home) {
        resetCamera();
        event->accept();
        return;
    }
    QGraphicsView::keyPressEvent(event);
}

} // namespace win::tools::qt

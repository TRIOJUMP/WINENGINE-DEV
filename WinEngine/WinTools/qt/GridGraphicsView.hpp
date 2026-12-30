#pragma once

#include <QGraphicsView>

class QMouseEvent;
class QWheelEvent;
class QKeyEvent;

namespace win::tools::qt {

class GridGraphicsView final : public QGraphicsView {
public:
    explicit GridGraphicsView(QWidget* parent = nullptr);
    void resetCamera();

protected:
    void drawBackground(QPainter* painter, const QRectF& rect) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    bool m_panning = false;
    QPoint m_panStart;
};

} // namespace win::tools::qt

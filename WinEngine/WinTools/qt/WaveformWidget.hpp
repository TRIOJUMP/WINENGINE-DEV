#pragma once

#include <QWidget>

#include <functional>
#include <vector>

namespace win::tools::qt {

class WaveformWidget final : public QWidget {
public:
    explicit WaveformWidget(QWidget* parent = nullptr);
    void setPeaks(std::vector<float> peaks);
    void setDuration(float seconds);
    void setPosition(float seconds);
    void setSeekHandler(std::function<void(float)> handler);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private:
    void seekAt(const QPoint& point);
    std::vector<float> m_peaks;
    float m_duration = 0.f;
    float m_position = 0.f;
    std::function<void(float)> m_seekHandler;
};

} // namespace win::tools::qt

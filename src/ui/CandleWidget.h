#pragma once

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

// Minimalist candle drawn with QPainter. Its height follows the remaining
// time and its flame flickers softly (~30 fps) while lit.
class CandleWidget : public QWidget {
    Q_OBJECT
public:
    enum class Mode { Unlit, Burning, Paused, Break };

    explicit CandleWidget(QWidget* parent = nullptr);
    void setRemaining(double fraction);   // 1 = full candle, 0 = burnt down
    void setMode(Mode mode);
    QSize sizeHint() const override { return {280, 340}; }

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void updateAnimation();   // run the flame timer only when lit and visible

    double m_remaining = 1.0;
    Mode m_mode = Mode::Unlit;
    QTimer m_frameTimer;
    QElapsedTimer m_clock;
};

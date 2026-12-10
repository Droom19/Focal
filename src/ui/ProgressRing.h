#pragma once

#include <QColor>
#include <QWidget>

// Circular progress indicator with a big centered text and a caption.
class ProgressRing : public QWidget {
    Q_OBJECT
public:
    explicit ProgressRing(QWidget* parent = nullptr);

    void setValue(double fraction);            // 0..1
    void setText(const QString& big, const QString& caption = {});
    void setColors(const QColor& track, const QColor& fill, const QColor& text, const QColor& caption);
    void setThickness(int px) { m_thickness = px; update(); }
    void setBigPointSize(int pt) { m_bigPt = pt; update(); }
    QSize sizeHint() const override { return {200, 200}; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    double m_value = 0;
    QString m_big, m_caption;
    QColor m_track, m_fill, m_text, m_captionColor;
    int m_thickness = 12;
    int m_bigPt = 26;
};

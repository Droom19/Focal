#include "ProgressRing.h"

#include <QPainter>

#include "Theme.h"

ProgressRing::ProgressRing(QWidget* parent)
    : QWidget(parent), m_track(Theme::SurfaceAlt), m_fill(Theme::Accent),
      m_text(Theme::Text), m_captionColor(Theme::TextMuted)
{
    setMinimumSize(140, 140);
}

void ProgressRing::setValue(double fraction)
{
    m_value = qBound(0.0, fraction, 1.0);
    update();
}

void ProgressRing::setText(const QString& big, const QString& caption)
{
    m_big = big;
    m_caption = caption;
    update();
}

void ProgressRing::setColors(const QColor& track, const QColor& fill, const QColor& text,
                             const QColor& caption)
{
    m_track = track;
    m_fill = fill;
    m_text = text;
    m_captionColor = caption;
    update();
}

void ProgressRing::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int side = qMin(width(), height()) - m_thickness - 2;
    const QRectF ring((width() - side) / 2.0, (height() - side) / 2.0, side, side);

    p.setPen(QPen(m_track, m_thickness, Qt::SolidLine, Qt::RoundCap));
    p.drawEllipse(ring);
    if (m_value > 0) {
        p.setPen(QPen(m_fill, m_thickness, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(ring, 90 * 16, -int(m_value * 360 * 16));   // clockwise from 12 o'clock
    }

    QFont big(Theme::FontFamily);
    big.setPointSize(m_bigPt);
    big.setWeight(QFont::DemiBold);
    QFont small(Theme::FontFamily);
    small.setPointSize(9);

    const double bigH = QFontMetricsF(big).height();
    const double smallH = m_caption.isEmpty() ? 0 : QFontMetricsF(small).height();
    double y = height() / 2.0 - (bigH + smallH) / 2.0;

    p.setFont(big);
    p.setPen(m_text);
    p.drawText(QRectF(0, y, width(), bigH), Qt::AlignCenter, m_big);
    if (!m_caption.isEmpty()) {
        p.setFont(small);
        p.setPen(m_captionColor);
        p.drawText(QRectF(0, y + bigH, width(), smallH), Qt::AlignCenter, m_caption);
    }
}

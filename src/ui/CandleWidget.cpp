#include "CandleWidget.h"

#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QtMath>

#include "Theme.h"

CandleWidget::CandleWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(160, 170);
    m_clock.start();
    m_frameTimer.setInterval(33);   // ~30 fps, only while the flame is lit
    connect(&m_frameTimer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
}

void CandleWidget::setRemaining(double fraction)
{
    fraction = qBound(0.0, fraction, 1.0);
    if (!qFuzzyCompare(fraction + 1.0, m_remaining + 1.0)) {
        m_remaining = fraction;
        update();
    }
}

void CandleWidget::setMode(Mode mode)
{
    m_mode = mode;
    updateAnimation();
    update();
}

void CandleWidget::updateAnimation()
{
    // Animate only while lit and actually on screen (another page or a
    // minimized window doesn't need 30 repaints a second).
    const bool animate = m_mode != Mode::Unlit && isVisible() && !window()->isMinimized();
    if (!animate)
        m_frameTimer.stop();
    else if (!m_frameTimer.isActive())
        m_frameTimer.start();
}

// Minimizing the window also sends these (spontaneous) events.
void CandleWidget::showEvent(QShowEvent*) { updateAnimation(); }
void CandleWidget::hideEvent(QHideEvent*) { updateAnimation(); }

void CandleWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);

    const double w = width(), h = height();
    const double cx = w / 2;
    const double bodyW = qMin(w * 0.30, h * 0.24);   // grows with the window, keeps its shape
    const double baseY = h * 0.90;
    const double maxH = h * 0.52;
    const double minH = maxH * 0.10;
    const double bodyH = minH + (maxH - minH) * m_remaining;
    const double topY = baseY - bodyH;

    // Holder plate.
    p.setBrush(Theme::SurfaceAlt);
    p.drawRoundedRect(QRectF(cx - bodyW * 1.0, baseY - 6, bodyW * 2.0, 14), 7, 7);

    // Wax body with a soft side shade for volume.
    QLinearGradient wax(cx - bodyW / 2, 0, cx + bodyW / 2, 0);
    wax.setColorAt(0.0, Theme::Wax.lighter(103));
    wax.setColorAt(0.65, Theme::Wax);
    wax.setColorAt(1.0, Theme::WaxShade);
    p.setBrush(wax);
    p.drawRoundedRect(QRectF(cx - bodyW / 2, topY, bodyW, bodyH), 10, 10);

    // Melted pool on top and a small drip.
    p.setBrush(Theme::WaxShade);
    p.drawEllipse(QRectF(cx - bodyW / 2 + 5, topY + 3, bodyW - 10, 9));
    p.setBrush(Theme::Wax.lighter(103));
    p.drawRoundedRect(QRectF(cx - bodyW / 2 + 8, topY + 2, 9, qMin(28.0, bodyH * 0.45)), 4.5, 4.5);

    // Wick.
    const double wickTop = topY - 12;
    p.setPen(QPen(Theme::Ink, 3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(cx, topY + 5), QPointF(cx, wickTop));
    p.setPen(Qt::NoPen);

    if (m_mode == Mode::Unlit)
        return;

    // Flame: a teardrop whose size and tip sway with layered sine "noise".
    const double t = m_clock.elapsed() / 1000.0;
    const bool calm = m_mode != Mode::Burning;
    double flicker = 1.0 + 0.05 * qSin(t * 7.3) + 0.03 * qSin(t * 13.1 + 1.0) + 0.02 * qSin(t * 23.7);
    double sway = 2.0 * qSin(t * 3.1) + 1.2 * qSin(t * 7.7 + 0.5);
    if (calm) {
        flicker = 1.0 + 0.02 * qSin(t * 2.0);
        sway *= 0.3;
    }
    const double scale = m_mode == Mode::Burning ? 1.0 : m_mode == Mode::Paused ? 0.6 : 0.55;
    const double flameH = bodyW * 0.95 * flicker * scale;
    const double flameW = flameH * 0.46;
    const QPointF base(cx, wickTop + flameH * 0.18);
    const QPointF tip(cx + sway, base.y() - flameH);

    const QColor outer = m_mode == Mode::Break ? Theme::BreakFlame : Theme::Accent;
    const QColor core = m_mode == Mode::Break ? Theme::Surface : Theme::FlameCore;

    // Glow.
    QRadialGradient glow(QPointF(cx, base.y() - flameH * 0.45), flameH * 1.5);
    QColor glowColor = outer;
    glowColor.setAlpha(calm ? 45 : 80);
    glow.setColorAt(0, glowColor);
    glowColor.setAlpha(0);
    glow.setColorAt(1, glowColor);
    p.setBrush(glow);
    p.drawEllipse(QPointF(cx, base.y() - flameH * 0.45), flameH * 1.5, flameH * 1.5);

    auto teardrop = [](QPointF tipPt, QPointF basePt, double halfW, double height) {
        QPainterPath path(tipPt);
        path.cubicTo(tipPt + QPointF(halfW * 0.25, height * 0.35),
                     basePt + QPointF(halfW * 1.1, -height * 0.25),
                     basePt + QPointF(0, height * 0.02));
        path.cubicTo(basePt + QPointF(-halfW * 1.1, -height * 0.25),
                     tipPt + QPointF(-halfW * 0.25, height * 0.35), tipPt);
        return path;
    };

    QRadialGradient fill(base - QPointF(0, flameH * 0.25), flameH);
    fill.setColorAt(0.0, core);
    fill.setColorAt(0.45, outer);
    fill.setColorAt(1.0, outer.darker(110));
    p.setBrush(fill);
    p.drawPath(teardrop(tip, base, flameW, flameH));

    // Bright inner core.
    const double coreH = flameH * 0.45;
    p.setBrush(core);
    p.drawPath(teardrop(QPointF(cx + sway * 0.4, base.y() - coreH), base, flameW * 0.42, coreH));
}

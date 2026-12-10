#include "FlipCard.h"

#include <QPainter>
#include <QTextBrowser>
#include <QtMath>

#include "Theme.h"

FlipCard::FlipCard(QWidget* parent) : QWidget(parent), m_animation(this, "flip")
{
    setMinimumSize(420, 260);
    m_animation.setDuration(380);
    m_animation.setEasingCurve(QEasingCurve::InOutCubic);
    connect(&m_animation, &QPropertyAnimation::finished, this, &FlipCard::answerShown);
    connect(&m_animation, &QPropertyAnimation::finished, this, &FlipCard::updateReader);

    // Long texts that don't fit are shown in this scrollable reader instead.
    m_reader = new QTextBrowser(this);
    m_reader->setFrameShape(QFrame::NoFrame);
    m_reader->setStyleSheet("QTextBrowser { background: transparent; }");
    m_reader->hide();
}

QRectF FlipCard::textRect() const
{
    return QRectF(rect()).adjusted(4, 4, -4, -8).adjusted(32, 50, -32, -24);
}

QFont FlipCard::textFont(bool back) const
{
    QFont text(Theme::FontFamily);
    text.setPointSize(back ? 15 : 18);
    text.setWeight(back ? QFont::Normal : QFont::DemiBold);
    return text;
}

void FlipCard::updateReader()
{
    // Only when the card is at rest (not mid-flip).
    const bool back = m_flip >= 0.5;
    const QString text = back ? m_answer : m_question;
    const QRectF area = textRect();
    const QRect needed = QFontMetrics(textFont(back))
        .boundingRect(area.toRect(), Qt::AlignCenter | Qt::TextWordWrap, text);
    // Too tall, or too wide (a long word or URL can't wrap in the painted text).
    const bool overflows = m_animation.state() != QAbstractAnimation::Running
                           && (needed.height() > area.height() || needed.width() > area.width());
    if (overflows) {
        m_reader->setFont(textFont(back));
        m_reader->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        m_reader->setPlainText(text);
        m_reader->setAlignment(Qt::AlignHCenter);
        m_reader->setGeometry(area.toRect());
    }
    m_reader->setVisible(overflows);
    update();
}

void FlipCard::resizeEvent(QResizeEvent*)
{
    updateReader();
}

void FlipCard::showCard(const QString& question, const QString& answer)
{
    m_animation.stop();
    m_question = question;
    m_answer = answer;
    m_flip = 0.0;
    updateReader();
}

void FlipCard::flipToAnswer()
{
    if (m_flip > 0.0)
        return;
    m_reader->hide();   // hidden during the flip
    m_animation.setStartValue(0.0);
    m_animation.setEndValue(1.0);
    m_animation.start();
}

void FlipCard::setFlip(double value)
{
    m_flip = value;
    update();
}

void FlipCard::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // Squash horizontally around the center to fake a 3D flip.
    const double squash = qAbs(qCos(m_flip * M_PI));
    const bool back = m_flip >= 0.5;
    const QRectF full = rect().adjusted(4, 4, -4, -8);
    const double w = full.width() * qMax(0.02, squash);
    const QRectF face(full.center().x() - w / 2, full.top(), w, full.height());

    // Soft shadow.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(46, 58, 64, 18));
    p.drawRoundedRect(face.translated(0, 5), Theme::RadiusCard, Theme::RadiusCard);

    p.setBrush(Theme::Surface);
    p.drawRoundedRect(face, Theme::RadiusCard, Theme::RadiusCard);
    // Colored top band tells front and back apart.
    p.setBrush(back ? Theme::Accent : Theme::Primary);
    p.save();
    p.setClipRect(QRectF(face.left(), face.top(), face.width(), 8));
    p.drawRoundedRect(face, Theme::RadiusCard, Theme::RadiusCard);
    p.restore();

    if (squash < 0.15)
        return;   // too thin to draw text nicely

    QFont caption(Theme::FontFamily);
    caption.setPointSize(9);
    caption.setWeight(QFont::DemiBold);
    caption.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
    p.setFont(caption);
    p.setPen(back ? Theme::AccentHover : Theme::Primary);
    p.drawText(face.adjusted(0, 26, 0, 0), Qt::AlignHCenter | Qt::AlignTop,
               back ? tr("ANSWER") : tr("QUESTION"));

    if (m_reader->isVisible())
        return;   // the scrollable reader shows this long text
    p.setFont(textFont(back));
    p.setPen(Theme::Text);
    p.drawText(face.adjusted(32, 50, -32, -24), Qt::AlignCenter | Qt::TextWordWrap,
               back ? m_answer : m_question);
}

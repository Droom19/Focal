#include "AvatarWidget.h"

#include <QPainter>
#include <QPainterPath>

#include "MediaImage.h"
#include "Theme.h"

AvatarWidget::AvatarWidget(int size, QWidget* parent)
    : QWidget(parent), m_media(new MediaImage(this)), m_color(Theme::Primary), m_ring(Theme::Surface)
{
    setFixedSize(size, size);
    connect(m_media, &MediaImage::updated, this, qOverload<>(&QWidget::update));
}

void AvatarWidget::setImagePath(const QString& path)
{
    m_media->load(path);
}

void AvatarWidget::setName(const QString& name, const QColor& color)
{
    QString initials;
    for (const QString& word : name.split(' ', Qt::SkipEmptyParts))
        if (initials.size() < 2)
            initials += word.at(0).toUpper();
    m_initials = initials.isEmpty() ? QStringLiteral("?") : initials;
    m_color = color;
    update();
}

void AvatarWidget::setPresence(Presence presence, bool visible)
{
    m_presence = presence;
    m_showPresence = visible;
    update();
}

void AvatarWidget::showEvent(QShowEvent*) { m_media->setPlaying(true); }
void AvatarWidget::hideEvent(QHideEvent*) { m_media->setPlaying(false); }

void AvatarWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double s = width();
    const double ring = qMax(2.0, s * 0.05);
    const QRectF outer(0, 0, s, s);
    const QRectF inner = outer.adjusted(ring, ring, -ring, -ring);

    p.setPen(Qt::NoPen);
    p.setBrush(m_ring);
    p.drawEllipse(outer);

    QPainterPath circle;
    circle.addEllipse(inner);
    p.save();
    p.setClipPath(circle);
    const QImage frame = m_media->frame();
    if (frame.isNull()) {
        p.fillRect(inner, m_color);
        QFont f(Theme::FontFamily);
        f.setPixelSize(int(s * 0.36));
        f.setWeight(QFont::DemiBold);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(inner, Qt::AlignCenter, m_initials);
    } else {
        MediaImage::drawCover(p, inner, frame);
    }
    p.restore();

    if (m_showPresence) {
        const double d = s * 0.28;
        const QRectF dot(s - d - ring * 0.2, s - d - ring * 0.2, d, d);
        p.setBrush(m_ring);
        p.drawEllipse(dot);
        p.setBrush(Theme::presenceColor(int(m_presence)));
        p.drawEllipse(dot.adjusted(d * 0.18, d * 0.18, -d * 0.18, -d * 0.18));
    }
}

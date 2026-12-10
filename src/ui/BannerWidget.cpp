#include "BannerWidget.h"

#include <QPainter>
#include <QPainterPath>

#include "MediaImage.h"
#include "Theme.h"

BannerWidget::BannerWidget(QWidget* parent) : QWidget(parent), m_media(new MediaImage(this))
{
    connect(m_media, &MediaImage::updated, this, qOverload<>(&QWidget::update));
}

void BannerWidget::setImagePath(const QString& path)
{
    m_media->load(path);
}

void BannerWidget::setTexts(const QString& title, const QString& subtitle)
{
    m_title = title;
    m_subtitle = subtitle;
    update();
}

bool BannerWidget::hasImage() const
{
    return !m_media->isNull();
}

void BannerWidget::showEvent(QShowEvent*) { m_media->setPlaying(true); }
void BannerWidget::hideEvent(QHideEvent*) { m_media->setPlaying(false); }

void BannerWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QImage frame = m_media->frame();

    if (m_hero && !frame.isNull()) {
        paintHero(p, frame);
        paintTexts(p, height() * 0.58);
        return;
    }

    const QRectF r = rect();
    const double radius = Theme::RadiusCard;
    // Rounded top corners always; bottom corners optional (profile card).
    QPainterPath clip;
    if (m_roundBottom) {
        clip.addRoundedRect(r, radius, radius);
    } else {
        // Round a taller rect, then cut it to our height: square bottom corners.
        clip.addRoundedRect(r.adjusted(0, 0, 0, radius), radius, radius);
        QPainterPath box;
        box.addRect(r);
        clip = clip.intersected(box);
    }
    p.setClipPath(clip);

    if (frame.isNull()) {
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0, Theme::Primary);
        g.setColorAt(1, Theme::PrimaryDeep);
        p.fillRect(r, g);
    } else {
        MediaImage::drawCover(p, r, frame);
    }
    paintTexts(p, r.bottom() - 24);
}

void BannerWidget::paintHero(QPainter& p, const QImage& frame)
{
    const QRectF r = rect();

    // 1) Backdrop: a tiny copy scaled back up = a soft blur that fills the width.
    const QImage tiny = frame.scaled(qMax(1, frame.width() / 12), qMax(1, frame.height() / 12),
                                     Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    MediaImage::drawCover(p, r, tiny);
    p.fillRect(r, QColor(20, 22, 30, 60));

    // 2) The sharp image near its real size (fit to height), placed right of
    //    center, with its left and right edges fading into the backdrop.
    // Fit the height, never wider than the banner, and never blown up past 160%.
    const double scale = qMin(qMin(r.height() / frame.height(), r.width() / frame.width()), 1.6);
    const QSize size(int(frame.width() * scale), int(frame.height() * scale));
    QImage sharp(size, QImage::Format_ARGB32_Premultiplied);
    sharp.fill(Qt::transparent);
    {
        QPainter sp(&sharp);
        sp.setRenderHint(QPainter::SmoothPixmapTransform);
        sp.drawImage(QRect(QPoint(0, 0), size), frame);
        sp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        QLinearGradient mask(0, 0, size.width(), 0);
        mask.setColorAt(0.0, QColor(0, 0, 0, 0));
        mask.setColorAt(0.25, QColor(0, 0, 0, 255));
        mask.setColorAt(0.75, QColor(0, 0, 0, 255));
        mask.setColorAt(1.0, QColor(0, 0, 0, 0));
        sp.fillRect(sharp.rect(), mask);
    }
    const double x = qMax(0.0, qMin(r.width() * 0.66 - size.width() / 2.0, r.width() - size.width()));
    p.drawImage(QPointF(x, (r.height() - size.height()) / 2.0), sharp);

    // 3) Fade everything into the page: gently at the sides, fully at the bottom.
    const QColor bg = Theme::Background;
    QColor clear = bg;
    clear.setAlpha(0);
    QLinearGradient sides(0, 0, r.width(), 0);
    sides.setColorAt(0.0, bg);
    sides.setColorAt(0.06, clear);
    sides.setColorAt(0.94, clear);
    sides.setColorAt(1.0, bg);
    p.fillRect(r, sides);
    QLinearGradient bottom(0, 0, 0, r.height());
    bottom.setColorAt(0.0, clear);
    bottom.setColorAt(0.45, clear);
    bottom.setColorAt(1.0, bg);
    p.fillRect(r, bottom);
}

void BannerWidget::paintTexts(QPainter& p, double baseline)
{
    if (m_title.isEmpty() && m_subtitle.isEmpty())
        return;
    const QRectF r = rect();

    // Darken the left side so white text stays readable on any image.
    QLinearGradient shade(r.left(), 0, r.left() + r.width() * 0.55, 0);
    shade.setColorAt(0, QColor(20, 26, 30, 140));
    shade.setColorAt(1, QColor(20, 26, 30, 0));
    p.fillRect(QRectF(r.left(), 0, r.width(), m_hero ? baseline + 20 : r.height()), shade);

    QFont titleFont(Theme::TitleFamily);
    titleFont.setPointSize(Theme::TitleSize);
    titleFont.setWeight(QFont::DemiBold);
    QFont subFont(Theme::FontFamily);
    subFont.setPointSize(12);
    const double left = m_hero ? Theme::PagePadding + 2 : 28;
    const double titleH = QFontMetricsF(titleFont).height();
    const double subH = QFontMetricsF(subFont).height();
    const double top = baseline - titleH - subH;

    p.setPen(Qt::white);
    p.setFont(titleFont);
    p.drawText(QRectF(left, top, r.width() - left, titleH), Qt::AlignLeft | Qt::AlignVCenter, m_title);
    p.setPen(QColor(255, 255, 255, 215));
    p.setFont(subFont);
    p.drawText(QRectF(left, top + titleH, r.width() - left, subH), Qt::AlignLeft | Qt::AlignVCenter, m_subtitle);
}

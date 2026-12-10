#include "MediaImage.h"

#include <QImageReader>
#include <QMovie>
#include <QPainter>

MediaImage::MediaImage(QObject* parent) : QObject(parent) {}

void MediaImage::load(const QString& path)
{
    if (path == m_path)
        return;
    m_path = path;
    delete m_movie;
    m_movie = nullptr;
    m_still = QImage();

    if (!path.isEmpty()) {
        QImageReader reader(path);
        const bool animated = reader.supportsAnimation() && reader.imageCount() != 1;
        if (animated) {
            m_movie = new QMovie(path, QByteArray(), this);
            m_movie->setCacheMode(QMovie::CacheNone);   // decode on the fly: low memory
            connect(m_movie, &QMovie::frameChanged, this, &MediaImage::updated);
            m_movie->start();
            m_movie->setPaused(!m_playing);   // loaded while hidden: stay paused
        } else {
            reader.setAutoTransform(true);
            m_still = reader.read();
        }
    }
    emit updated();
}

bool MediaImage::isNull() const
{
    return m_movie ? !m_movie->isValid() : m_still.isNull();
}

QImage MediaImage::frame() const
{
    return m_movie ? m_movie->currentImage() : m_still;
}

void MediaImage::setPlaying(bool playing)
{
    m_playing = playing;
    if (m_movie)
        m_movie->setPaused(!playing);
}

void MediaImage::drawCover(QPainter& p, const QRectF& target, const QImage& image)
{
    if (image.isNull() || target.isEmpty())
        return;
    const double scale = qMax(target.width() / image.width(), target.height() / image.height());
    const QSizeF visible(target.width() / scale, target.height() / scale);
    const QRectF source((image.width() - visible.width()) / 2, (image.height() - visible.height()) / 2,
                        visible.width(), visible.height());
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(target, image, source);
    p.restore();
}

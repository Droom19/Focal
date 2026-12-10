#pragma once

#include <QImage>
#include <QObject>

class QMovie;
class QPainter;

// An image that may be animated (GIF / animated WebP) or still (PNG, JPG...).
// Widgets ask for frame() when painting and repaint on updated().
class MediaImage : public QObject {
    Q_OBJECT
public:
    explicit MediaImage(QObject* parent = nullptr);

    void load(const QString& path);   // an empty path clears the image
    bool isNull() const;
    QImage frame() const;
    void setPlaying(bool playing);    // pause animations while not visible

    // Draws the image scaled to fill target completely, cropping the overflow
    // around the center (like CSS "object-fit: cover").
    static void drawCover(QPainter& p, const QRectF& target, const QImage& image);

signals:
    void updated();

private:
    QString m_path;
    bool m_playing = false;   // widgets start playback when they are shown
    QMovie* m_movie = nullptr;
    QImage m_still;
};

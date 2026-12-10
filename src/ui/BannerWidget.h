#pragma once

#include <QWidget>

class MediaImage;

// Wide (optionally animated) banner image with rounded corners and an optional
// title + subtitle drawn over a soft dark gradient for readability.
// Without an image it shows a calm gradient in the theme colors.
class BannerWidget : public QWidget {
    Q_OBJECT
public:
    explicit BannerWidget(QWidget* parent = nullptr);

    void setImagePath(const QString& path);
    void setTexts(const QString& title, const QString& subtitle);
    void setRoundedBottom(bool rounded) { m_roundBottom = rounded; update(); }
    // Hero mode: no frame; a blurred backdrop fills the width, the sharp image
    // sits near its real size, and everything fades into the page background.
    void setHeroMode(bool hero) { m_hero = hero; update(); }
    bool hasImage() const;

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    MediaImage* m_media;
    QString m_title, m_subtitle;
    bool m_roundBottom = true;
    bool m_hero = false;

    void paintHero(QPainter& p, const QImage& frame);
    void paintTexts(QPainter& p, double baseline);
};

#pragma once

#include <QColor>
#include <QWidget>

#include "models/Profile.h"

class MediaImage;

// Round profile picture (may be animated) with a ring and a presence dot.
// Without a picture it shows the user's initials on their name color.
class AvatarWidget : public QWidget {
    Q_OBJECT
public:
    explicit AvatarWidget(int size, QWidget* parent = nullptr);

    void setImagePath(const QString& path);
    void setName(const QString& name, const QColor& color);   // for initials
    void setPresence(Presence presence, bool visible = true);
    void setRingColor(const QColor& color) { m_ring = color; update(); }

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    MediaImage* m_media;
    QString m_initials;
    QColor m_color;
    QColor m_ring;
    Presence m_presence = Presence::Online;
    bool m_showPresence = true;
};

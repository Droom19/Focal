#pragma once

#include <QColor>
#include <QJsonObject>
#include <QString>

// What the user is up to, shown as a colored dot on the avatar.
enum class Presence { Online, Focusing, Away, DoNotDisturb };

// The user's public-looking profile: images, texts and name color.
// The display name itself is Settings::userName.
struct Profile {
    QString handle;                 // e.g. "only.aless"
    QString note;                   // short status bubble, e.g. "Studying pointers"
    QString bio;
    Presence presence = Presence::Online;
    QString avatarFile;             // file names inside DataStore::mediaDir()
    QString bannerFile;
    QColor nameColor = QColor("#C98B2E");

    QJsonObject toJson() const
    {
        return {{"handle", handle}, {"note", note}, {"bio", bio},
                {"presence", int(presence)}, {"avatarFile", avatarFile},
                {"bannerFile", bannerFile}, {"nameColor", nameColor.name()}};
    }

    static Profile fromJson(const QJsonObject& o)
    {
        Profile p;
        p.handle = o["handle"].toString();
        p.note = o["note"].toString();
        p.bio = o["bio"].toString();
        p.presence = Presence(qBound(0, o["presence"].toInt(), 3));
        p.avatarFile = o["avatarFile"].toString();
        p.bannerFile = o["bannerFile"].toString();
        const QColor c(o["nameColor"].toString());
        if (c.isValid())
            p.nameColor = c;
        return p;
    }
};

inline QString presenceName(Presence p)
{
    switch (p) {
    case Presence::Online:       return QStringLiteral("Online");
    case Presence::Focusing:     return QStringLiteral("Focusing");
    case Presence::Away:         return QStringLiteral("Away");
    case Presence::DoNotDisturb: return QStringLiteral("Do not disturb");
    }
    return {};
}

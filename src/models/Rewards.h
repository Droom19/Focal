#pragma once

#include <QDate>
#include <QJsonArray>
#include <QSet>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

// Stars are earned by completing things and spent in the Rewards shop.
constexpr int StarsPerAction = 25;

// Companion: an animated character pack (see CompanionPack), only listed when installed.
enum class RewardKind { Icon, Palette, Pet, Companion };

// The premium original companion of the "Special companions" shop section.
const QString OriginalCompanionId = QStringLiteral("companion.original");
constexpr int OriginalCompanionPrice = 2000;

// One item of the shop catalog. Items with price 0 are the free defaults.
struct RewardItem {
    QString id;
    RewardKind kind;
    QString name;
    QString description;
    int price;
};

// The fixed list of everything the shop offers.
const QList<RewardItem>& rewardCatalog();
const RewardItem* findReward(const QString& id);

// The user's star balance, purchases and current choices.
struct Rewards {
    int stars = 0;
    int totalEarned = 0;
    QStringList owned;                  // purchased item ids
    QString icon = "icon.classic";
    QString palette = "palette.sage";
    QStringList pets;                   // the companion walking in the window (at most one)
    // Things that already paid out stars ("task:<id>:<date>", "habit:<id>:<date>"),
    // so unchecking and checking again can't farm stars.
    QSet<QString> credited;
    QDate lastReviewBonus;              // flashcard bonus: at most once per day

    bool owns(const QString& id) const;
    bool owns(const QString& id, RewardKind kind) const;   // owned and of that kind
    void unlockAll();                   // redeem code: every shop item, free

    QJsonObject toJson() const
    {
        return {{"stars", stars}, {"totalEarned", totalEarned},
                {"owned", QJsonArray::fromStringList(owned)},
                {"icon", icon}, {"palette", palette},
                {"pets", QJsonArray::fromStringList(pets)},
                {"credited", QJsonArray::fromStringList(QStringList(credited.cbegin(), credited.cend()))},
                {"lastReviewBonus", lastReviewBonus.toString(Qt::ISODate)}};
    }

    static Rewards fromJson(const QJsonObject& o)
    {
        Rewards r;
        r.stars = qMax(0, o["stars"].toInt());
        r.totalEarned = qMax(0, o["totalEarned"].toInt());
        for (const QJsonValue& v : o["owned"].toArray())
            r.owned << v.toString();
        // Ignore unknown or unowned choices (e.g. a hand-edited file).
        const QString icon = o["icon"].toString(r.icon);
        const QString palette = o["palette"].toString(r.palette);
        QStringList pets;
        for (const QJsonValue& v : o["pets"].toArray())
            pets << v.toString();
        if (o.contains("pet"))   // files from before several pets were allowed
            pets << o["pet"].toString();
        for (const QJsonValue& v : o["credited"].toArray())
            r.credited.insert(v.toString());
        r.lastReviewBonus = QDate::fromString(o["lastReviewBonus"].toString(), Qt::ISODate);
        // Each slot only accepts an owned item of the right kind.
        if (r.owns(icon, RewardKind::Icon)) r.icon = icon;
        if (r.owns(palette, RewardKind::Palette)) r.palette = palette;
        for (const QString& pet : pets) {
            // A purchased companion stays equipped even on a PC (or build) that
            // doesn't have its pack right now; the window just doesn't show it.
            const bool ownedCompanion = pet.startsWith("companion.") && r.owned.contains(pet);
            if (r.owns(pet, RewardKind::Pet) || ownedCompanion) {
                r.pets = {pet};   // only one companion at a time
                break;
            }
        }
        return r;
    }
};

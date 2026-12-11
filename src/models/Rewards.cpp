#include "Rewards.h"

#include "CompanionPack.h"

const QList<RewardItem>& rewardCatalog()
{
    static const QList<RewardItem> items = [] {
    QList<RewardItem> list = {
        {"icon.classic", RewardKind::Icon, "Classic", "Slate blue, the original look.", 0},
        {"icon.midnight", RewardKind::Icon, "Midnight", "A candle for late study nights.", 500},
        {"icon.sage", RewardKind::Icon, "Sage", "Soft green, calm and fresh.", 500},
        {"icon.rose", RewardKind::Icon, "Rose", "Warm, dusty pink.", 500},
        {"icon.ocean", RewardKind::Icon, "Ocean", "Deep teal like still water.", 500},

        {"palette.sage", RewardKind::Palette, "Sage & Slate", "The default calm palette.", 0},
        {"palette.lavender", RewardKind::Palette, "Lavender Dusk", "Muted violet with a honey accent.", 500},
        {"palette.forest", RewardKind::Palette, "Forest Calm", "Pine green with golden light.", 500},
        {"palette.ocean", RewardKind::Palette, "Ocean Breeze", "Cool teal with a coral accent.", 500},
        {"palette.terracotta", RewardKind::Palette, "Terracotta", "Stone blue with clay orange.", 500},

        {"pet.dog", RewardKind::Pet, "Biscuit", "A loyal dog who cheers every win.", 500},
        {"pet.cat", RewardKind::Pet, "Miso", "A calm cat who keeps you focused.", 500},
        {"pet.bear", RewardKind::Pet, "Honey", "A cozy bear for long study days.", 500},
        {"pet.bunny", RewardKind::Pet, "Clover", "A cheerful bunny full of energy.", 500},
    };
    // Animated companions installed on this PC. Their price comes from each
    // pack; the original premium companion always costs 2000.
    for (const CompanionPack& pack : CompanionPack::installed()) {
        const bool original = pack.shopId() == OriginalCompanionId;
        list.append({pack.shopId(), RewardKind::Companion, pack.name, pack.description,
                     original ? OriginalCompanionPrice : pack.price});
    }
    return list;
    }();
    return items;
}

const RewardItem* findReward(const QString& id)
{
    for (const RewardItem& item : rewardCatalog())
        if (item.id == id)
            return &item;
    return nullptr;
}

void Rewards::unlockAll()
{
    for (const RewardItem& item : rewardCatalog())
        if (item.price > 0 && !owned.contains(item.id))
            owned << item.id;
}

bool Rewards::owns(const QString& id, RewardKind kind) const
{
    const RewardItem* item = findReward(id);
    return item && item->kind == kind && owns(id);
}

bool Rewards::owns(const QString& id) const
{
    const RewardItem* item = findReward(id);
    return item && (item->price == 0 || owned.contains(id));
}

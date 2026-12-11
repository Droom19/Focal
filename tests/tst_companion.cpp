// Companion packs and buying them in the shop.
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QtTest>

#include "data/DataStore.h"
#include "models/CompanionPack.h"

class CompanionTests : public QObject {
    Q_OBJECT

    QString m_packDir;

    static void writeJson(const QString& path, const QJsonObject& o)
    {
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QJsonDocument(o).toJson());
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setApplicationName("FocalTests");
        QStandardPaths::setTestModeEnabled(true);
        // A tiny pack with 4 frames, installed before the shop catalog is built.
        m_packDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/companions/testchar";
        QDir(m_packDir).removeRecursively();
        QVERIFY(QDir().mkpath(m_packDir));
        QImage atlas(40, 20, QImage::Format_ARGB32);
        atlas.fill(Qt::red);
        QVERIFY(atlas.save(m_packDir + "/atlas.png"));
        writeJson(m_packDir + "/frames.json",
                  {{"cell", QJsonArray{20, 10}}, {"perRow", 2}, {"anchor", QJsonArray{10, 9}},
                   {"frames", QJsonArray{QJsonObject{}, QJsonObject{}, QJsonObject{}, QJsonObject{}}}});
        writeJson(m_packDir + "/companion.json",
                  {{"name", "Tester"}, {"price", 1500},
                   {"animations", QJsonObject{
                       {"idle", QJsonObject{{"frames", QJsonArray{0, 1}}, {"fps", 4}, {"loop", true}}},
                       {"walk", QJsonObject{{"frames", QJsonArray{2, 3, 9}}, {"fps", 8}}},   // 9 doesn't exist
                       {"blink", QJsonObject{{"frames", 1}}}}}});   // a single number is accepted
        QFile::remove(DataStore().filePath());
    }

    void cleanupTestCase()
    {
        QDir(m_packDir).removeRecursively();
    }

    void loadsAndReportsBadFrames()
    {
        const CompanionPack p = CompanionPack::load(m_packDir);
        QVERIFY(p.isValid());
        QCOMPARE(p.name, QString("Tester"));
        QCOMPARE(p.price, 1500);
        QCOMPARE(p.frameCount, 4);
        QCOMPARE(p.animations.value("walk").frames, QList<int>({2, 3}));   // 9 dropped
        QCOMPARE(p.animations.value("blink").frames, QList<int>({1}));
        bool reported = false;
        for (const QString& problem : p.problems)
            reported = reported || problem.contains("frame 9");
        QVERIFY(reported);
    }

    void fallsBackToWhatItHas()
    {
        const CompanionPack p = CompanionPack::load(m_packDir);
        QCOMPARE(p.resolve("walk"), QString("walk"));
        QCOMPARE(p.resolve("run"), QString("walk"));      // no run: walks faster
        QCOMPARE(p.resolve("special"), QString("idle"));  // nothing better available
    }

    void incompletePackIsInvalid()
    {
        QTemporaryDir empty;
        QVERIFY(!CompanionPack::load(empty.path()).isValid());
    }

    void buyingChecksBalanceAndNeverChargesTwice()
    {
        const QString id = "companion.testchar";
        const RewardItem* item = findReward(id);
        QVERIFY(item);
        QCOMPARE(item->kind, RewardKind::Companion);
        QCOMPARE(item->price, 1500);

        DataStore store;
        store.rewards.stars = 1000;
        QVERIFY(!store.buyReward(id));          // not enough stars
        QCOMPARE(store.rewards.stars, 1000);
        store.rewards.stars = 2000;
        QVERIFY(store.buyReward(id));
        QCOMPARE(store.rewards.stars, 500);
        QVERIFY(!store.buyReward(id));          // already owned: nothing charged
        QCOMPARE(store.rewards.stars, 500);
        store.rewards.pets = {id};              // equipped
        QVERIFY(store.save());

        DataStore again;                         // after a restart
        QCOMPARE(again.load(), DataStore::LoadResult::Loaded);
        QVERIFY(again.rewards.owns(id, RewardKind::Companion));
        QCOMPARE(again.rewards.pets, QStringList{id});
        QCOMPARE(again.rewards.stars, 500);
    }

    void equippedCompanionSurvivesAMissingPack()
    {
        // e.g. the public build, or a PC where the pack isn't installed yet
        const QJsonObject saved{{"owned", QJsonArray{"companion.ghost"}}, {"pets", QJsonArray{"companion.ghost"}}};
        const Rewards r = Rewards::fromJson(saved);
        QCOMPARE(r.pets, QStringList{"companion.ghost"});
        const QJsonObject notBought{{"pets", QJsonArray{"companion.ghost"}}};
        QVERIFY(Rewards::fromJson(notBought).pets.isEmpty());   // can't equip what you don't own
    }
};

QTEST_GUILESS_MAIN(CompanionTests)
#include "tst_companion.moc"

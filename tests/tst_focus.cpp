// Focus-time accounting: partial blocks, crash recovery and no double counting.
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QtTest>

#include "data/DataStore.h"

class FocusTests : public QObject {
    Q_OBJECT

    static FocusSession block(int seconds, const QString& id = DataStore::newId())
    {
        FocusSession s;
        s.id = id;
        s.start = QDateTime::currentDateTime().addSecs(-seconds);
        s.end = QDateTime::currentDateTime();
        s.seconds = seconds;
        s.label = "Test";
        return s;
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setApplicationName("FocalTests");
        QStandardPaths::setTestModeEnabled(true);   // never touches the real data file
    }

    void init()
    {
        QFile::remove(DataStore().filePath());
    }

    void partialBlockIsRecordedWithoutStars()
    {
        DataStore store;
        store.activeFocus = block(35 * 60);   // 35 min of a 60 min candle
        QVERIFY(store.recordActiveFocus(false));
        QCOMPARE(store.focusSessions.size(), 1);
        QVERIFY(!store.focusSessions[0].completed);
        QCOMPARE(store.focusMinutesOn(QDate::currentDate()), 35);
        QCOMPARE(store.rewards.stars, 0);
        QVERIFY(!store.activeFocus);
    }

    void recordingTwiceNeverDuplicates()
    {
        DataStore store;
        const FocusSession b = block(600);
        store.activeFocus = b;
        store.recordActiveFocus(false);
        QVERIFY(!store.recordActiveFocus(false));   // nothing in progress any more
        store.activeFocus = b;                      // the same block shows up again
        store.recordActiveFocus(false);
        QCOMPARE(store.focusSessions.size(), 1);
        QCOMPARE(store.focusMinutesOn(QDate::currentDate()), 10);
    }

    void crashRecoveryRecordsOnce()
    {
        const FocusSession b = block(20 * 60);
        {
            DataStore running;
            running.checkpointFocus(b);   // saved to disk, then "crash"
        }
        DataStore next;
        QCOMPARE(next.load(), DataStore::LoadResult::Loaded);
        QVERIFY(next.activeFocus.has_value());
        QVERIFY(next.recordActiveFocus(false));
        QVERIFY(next.save());

        DataStore again;
        QCOMPARE(again.load(), DataStore::LoadResult::Loaded);
        QVERIFY(!again.activeFocus);
        QVERIFY(!again.recordActiveFocus(false));
        QCOMPARE(again.focusSessions.size(), 1);
        QCOMPARE(again.focusSessions[0].id, b.id);
        QCOMPARE(again.focusMinutesOn(QDate::currentDate()), 20);
    }

    void tooShortBlockIsDropped()
    {
        DataStore store;
        store.activeFocus = block(DataStore::MinRecordedFocusSeconds - 1);
        QVERIFY(store.recordActiveFocus(false));
        QVERIFY(store.focusSessions.isEmpty());
        QVERIFY(!store.activeFocus);
    }

    void secondsAddUpAcrossBlocks()
    {
        DataStore store;
        store.activeFocus = block(90);
        store.recordActiveFocus(false);
        store.activeFocus = block(90);
        store.recordActiveFocus(true);
        QCOMPARE(store.focusMinutesOn(QDate::currentDate()), 3);   // 180 s, not 1 + 1
    }

    void oldSavesStillLoad()
    {
        const QJsonObject old{{"end", QDateTime::currentDateTime().toString(Qt::ISODate)},
                              {"minutes", 25}, {"label", "Old"}};
        const FocusSession s = FocusSession::fromJson(old);
        QCOMPARE(s.seconds, 25 * 60);
        QVERIFY(s.completed);
    }

    void eraseDropsTheBlockInProgress()
    {
        DataStore store;
        store.activeFocus = block(600);
        store.clearAll();
        QVERIFY(!store.activeFocus);
        QVERIFY(!store.recordActiveFocus(false));
        QVERIFY(store.focusSessions.isEmpty());
    }
};

QTEST_GUILESS_MAIN(FocusTests)
#include "tst_focus.moc"

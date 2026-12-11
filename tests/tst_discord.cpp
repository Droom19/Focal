// Discord status text: what is shared, and that private details stay hidden by default.
#include <QStandardPaths>
#include <QtTest>

#include "data/DataStore.h"
#include "models/DiscordPresence.h"
#include "models/PomodoroTimer.h"

class DiscordTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setApplicationName("FocalTests");
        QStandardPaths::setTestModeEnabled(true);
    }

    void idleShowsAGenericStatus()
    {
        DataStore store;
        PomodoroTimer timer(&store);
        DiscordPresence presence(&store, &timer);
        QCOMPARE(presence.currentActivity().details, QString("Planning with Focal"));
    }

    void focusHidesTheTaskUnlessAllowed()
    {
        DataStore store;
        PomodoroTimer timer(&store);
        DiscordPresence presence(&store, &timer);
        timer.setIntention("Secret project");
        timer.startOrPause();
        DiscordPresence::Activity a = presence.currentActivity();
        QCOMPARE(a.details, QString("Focusing"));
        QVERIFY(!a.state.contains("Secret"));          // private by default
        QVERIFY(a.endsAt > QDateTime::currentSecsSinceEpoch());   // timer shown by default

        store.settings.discordShowNames = true;
        store.settings.discordShowTimer = false;
        a = presence.currentActivity();
        QCOMPARE(a.state, QString("Secret project"));
        QCOMPARE(a.endsAt, qint64(0));
        timer.resetAll();
    }
};

QTEST_MAIN(DiscordTests)
#include "tst_discord.moc"

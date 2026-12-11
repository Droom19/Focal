// Agenda / Planner shared data: pending list and completion.
#include <QStandardPaths>
#include <QtTest>

#include "data/DataStore.h"

class TaskTests : public QObject {
    Q_OBJECT

    static PlannerTask task(const QString& title, const QDate& date, Repeat repeat = Repeat::None)
    {
        PlannerTask t;
        t.id = DataStore::newId();
        t.title = title;
        t.date = date;
        t.repeat = repeat;
        return t;
    }

    static QStringList titles(const QList<DataStore::Occurrence>& list)
    {
        QStringList out;
        for (const DataStore::Occurrence& o : list)
            out << o.task->title + "@" + o.day.toString(Qt::ISODate);
        return out;
    }

private slots:
    void initTestCase()
    {
        QCoreApplication::setApplicationName("FocalTests");
        QStandardPaths::setTestModeEnabled(true);
    }

    void pendingListsOverdueTodayAndAhead()
    {
        const QDate today(2026, 12, 10);
        DataStore store;
        store.tasks << task("old", today.addDays(-3)) << task("now", today)
                    << task("soon", today.addDays(2)) << task("far", today.addDays(30))
                    << task("ancient", today.addDays(-90));
        QCOMPARE(titles(store.pendingOccurrences(today)),
                 QStringList({"old@2026-12-07", "now@2026-12-10", "soon@2026-12-12"}));
    }

    void doneTasksAndMissedRepeatsAreNotPending()
    {
        const QDate today(2026, 12, 10);
        DataStore store;
        PlannerTask done = task("done", today.addDays(-1));
        done.setDoneOn(done.date, true);
        store.tasks << done << task("daily", today.addDays(-5), Repeat::Daily);
        // The daily task shows from today on (8 days), never for the missed days.
        const QList<DataStore::Occurrence> pending = store.pendingOccurrences(today);
        QCOMPARE(pending.size(), 8);
        QCOMPARE(pending.first().day, today);
    }

    void completingFromAgendaIsSeenByPlanner()
    {
        // Both screens read the same list; completion is stored once per day.
        const QDate today = QDate::currentDate();
        DataStore store;
        store.tasks << task("shared", today);
        const QString id = store.tasks.first().id;
        store.setTaskDone(id, today, true);
        QVERIFY(store.tasksOn(today).first()->isDoneOn(today));
        QCOMPARE(store.pendingTasksOn(today), 0);
        const int stars = store.rewards.stars;
        store.setTaskDone(id, today, false);
        store.setTaskDone(id, today, true);   // re-checking never pays twice
        QCOMPARE(store.rewards.stars, stars);
    }
};

QTEST_GUILESS_MAIN(TaskTests)
#include "tst_tasks.moc"

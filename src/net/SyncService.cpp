#include "net/SyncService.h"

#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QUrl>

#include "data/DataStore.h"
#include "models/PomodoroTimer.h"
#include "net/SupabaseClient.h"

namespace {

QString statePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/sync-state.json";
}

QString isoUtc(const QDateTime& t)
{
    return t.toUTC().toString(Qt::ISODateWithMs);
}

// The server refused this row for good (implausible data), so retrying can't help.
bool permanentlyRejected(const QString& error)
{
    return error.contains("future") || error.contains("16 hours") || error.contains("violates")
           || error.contains("check constraint");
}

constexpr int BatchSize = 200;

} // namespace

SyncService::SyncService(DataStore* store, PomodoroTimer* timer, SupabaseClient* client, QObject* parent)
    : QObject(parent), m_store(store), m_timer(timer), m_client(client)
{
    loadState();
    m_presenceTimer.setInterval(60 * 1000);
    connect(&m_presenceTimer, &QTimer::timeout, this, &SyncService::pushPresence);
    m_slowTimer.setInterval(5 * 60 * 1000);
    connect(&m_slowTimer, &QTimer::timeout, this, &SyncService::syncNow);
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(4000);
    connect(&m_debounce, &QTimer::timeout, this, &SyncService::syncNow);

    connect(m_store, &DataStore::changed, this, [this] {
        if (m_client->signedIn())
            m_debounce.start();
    });
    connect(m_timer, &PomodoroTimer::stateChanged, this, [this] {
        if (m_client->signedIn())
            pushPresence();   // friends see "focusing" right away
    });
    connect(m_client, &SupabaseClient::sessionChanged, this, [this] {
        m_busy = false;       // replies of the previous account are ignored
        loadState();          // the state belongs to the account
        if (m_client->signedIn()) {
            m_presenceTimer.start();
            m_slowTimer.start();
            syncNow();
        } else {
            m_presenceTimer.stop();
            m_slowTimer.stop();
        }
    });
    if (m_client->signedIn()) {
        m_presenceTimer.start();
        m_slowTimer.start();
        QTimer::singleShot(1500, this, &SyncService::syncNow);   // after the window is up
    }
}

QString SyncService::deviceId()
{
    const QByteArray machine = QSysInfo::machineUniqueId();
    return QString::fromLatin1(QCryptographicHash::hash(machine + "|focal-device", QCryptographicHash::Sha256)
                                   .toHex().left(32));
}

// ---- State per account -----------------------------------------------------------------

void SyncService::loadState()
{
    m_uploaded.clear();
    m_since = QDateTime();
    const QString me = m_client->userId();
    if (me.isEmpty() || m_client->isGuest())
        return;
    QFile f(statePath());
    QJsonObject all;
    if (f.open(QIODevice::ReadOnly))
        all = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonObject mine = all[me].toObject();
    for (const QJsonValue& v : mine["uploaded"].toArray())
        m_uploaded.insert(v.toString());
    m_since = QDateTime::fromString(mine["since"].toString(), Qt::ISODate);
    if (!m_since.isValid()) {
        // The first account on this PC owns the existing local history; an
        // account added later only gets what happens from now on.
        bool othersHere = false;
        for (auto it = all.begin(); it != all.end(); ++it)
            othersHere = othersHere || it.key() != me;
        m_since = othersHere ? QDateTime::currentDateTimeUtc() : QDateTime::fromSecsSinceEpoch(0, QTimeZone::UTC);
        saveState();
    }
}

void SyncService::saveState() const
{
    const QString me = m_client->userId();
    if (me.isEmpty() || m_client->isGuest())
        return;
    QJsonObject all;
    QFile in(statePath());
    if (in.open(QIODevice::ReadOnly))
        all = QJsonDocument::fromJson(in.readAll()).object();
    in.close();
    all[me] = QJsonObject{
        {"uploaded", QJsonArray::fromStringList(QStringList(m_uploaded.cbegin(), m_uploaded.cend()))},
        {"since", m_since.toUTC().toString(Qt::ISODate)}};
    QSaveFile out(statePath());
    const QByteArray bytes = QJsonDocument(all).toJson(QJsonDocument::Compact);
    if (out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size())
        out.commit();
}

// ---- One sync pass --------------------------------------------------------------------------

void SyncService::syncNow()
{
    if (!m_client->signedIn() || m_busy)
        return;
    m_busy = true;
    m_client->rpc("register_device", {{"device", deviceId()}}, [](bool, const QJsonValue&, const QString&) {});
    m_client->patch("profiles?id=eq." + m_client->userId(),
                    {{"daily_goal_minutes", m_store->settings.dailyGoalMinutes}},
                    [](bool, const QJsonValue&, const QString&) {});
    pushPresence();
    pushTasks();
    pullStars();
    uploadSessions();   // finishes the pass (sets lastSync, emits synced)
}

void SyncService::uploadSessions()
{
    const QString me = m_client->userId();
    QJsonArray batch;
    QStringList ids;
    for (const FocusSession& s : m_store->focusSessions) {
        if (s.id.isEmpty() || m_uploaded.contains(s.id) || s.seconds < DataStore::MinRecordedFocusSeconds
            || s.end < m_since)
            continue;
        const QDateTime start = s.start.isValid() ? s.start : s.end.addSecs(-s.seconds);
        batch.append(QJsonObject{{"id", s.id}, {"started_at", isoUtc(start)}, {"ended_at", isoUtc(s.end)},
                                 {"seconds", qMin(s.seconds, 14400)}, {"completed", s.completed}});
        ids << s.id;
        if (batch.size() == BatchSize)
            break;
    }
    auto done = [this, me] {
        if (m_client->userId() != me)
            return;   // another account signed in meanwhile
        m_busy = false;
        m_lastSync = QDateTime::currentDateTime();
        saveState();
        emit synced();
    };
    if (batch.isEmpty()) {
        done();
        return;
    }
    m_client->post("focus_sessions", batch,
                   [this, me, batch, ids, done](bool ok, const QJsonValue&, const QString& error) {
        if (m_client->userId() != me)
            return;
        if (ok) {
            for (const QString& id : ids)
                m_uploaded.insert(id);
            done();
            if (ids.size() == BatchSize)
                QTimer::singleShot(0, this, &SyncService::syncNow);   // more to send
            return;
        }
        if (!permanentlyRejected(error)) {
            done();   // offline or a temporary server problem: retry later, nothing lost
            return;
        }
        // One implausible session refused the batch: send them one by one so the
        // good ones count. Only accepted or permanently refused ones are settled.
        auto remaining = std::make_shared<int>(int(batch.size()));
        for (int i = 0; i < batch.size(); ++i) {
            const QString id = ids[i];
            m_client->post("focus_sessions", QJsonArray{batch[i]},
                           [this, me, id, remaining, done](bool ok1, const QJsonValue&, const QString& err1) {
                if (m_client->userId() != me)
                    return;
                if (ok1 || permanentlyRejected(err1))
                    m_uploaded.insert(id);
                if (--*remaining == 0)
                    done();
            }, "resolution=ignore-duplicates");
        }
    }, "resolution=ignore-duplicates");
}

void SyncService::pushPresence()
{
    if (!m_client->signedIn())
        return;
    QString state = "online";
    const auto now = QDateTime::currentDateTimeUtc();
    QJsonValue endsAt(QJsonValue::Null);
    if (m_timer->state() == PomodoroTimer::State::Running) {
        state = m_timer->stage() == PomodoroTimer::Stage::Focus ? "focusing" : "break";
        endsAt = isoUtc(now.addMSecs(m_timer->remainingMs()));
    } else if (m_store->activeDeepWork) {
        state = "studying";
    }
    m_lastState = state;
    m_client->post("presence",
                   QJsonObject{{"user_id", m_client->userId()}, {"state", state},
                               {"updated_at", isoUtc(now)}, {"ends_at", endsAt}},
                   [](bool, const QJsonValue&, const QString&) {}, "resolution=merge-duplicates");
}

void SyncService::pushTasks()
{
    // Unfinished tasks of the next week plus today's finished ones. Groups only
    // see them if the user turned on "share tasks" there.
    const QString me = m_client->userId();
    QJsonArray rows;
    QStringList quoted;
    const QDate today = QDate::currentDate();
    auto add = [&](const PlannerTask* t, const QDate& day, bool done) {
        if (rows.size() >= 100)
            return;
        const QString id = t->id + "@" + day.toString(Qt::ISODate);
        rows.append(QJsonObject{{"user_id", me}, {"id", id}, {"title", t->title.left(200)},
                                {"due", day.toString(Qt::ISODate)}, {"done", done}});
        quoted << "\"" + id + "\"";
    };
    for (const DataStore::Occurrence& o : m_store->pendingOccurrences(today, 7, 7))
        add(o.task, o.day, false);
    for (const PlannerTask* t : m_store->tasksOn(today))
        if (t->isDoneOn(today))
            add(t, today, true);
    // Upsert the current snapshot first, then remove rows that are no longer in
    // it, so the shared list is never empty in between.
    auto removeStale = [this, me, quoted] {
        if (m_client->userId() != me)
            return;
        QString filter = "shared_tasks?user_id=eq." + me;
        if (!quoted.isEmpty())
            filter += "&id=not.in.(" + QString::fromLatin1(QUrl::toPercentEncoding(quoted.join(','))) + ")";
        m_client->remove(filter, [](bool, const QJsonValue&, const QString&) {});
    };
    if (rows.isEmpty()) {
        removeStale();
        return;
    }
    m_client->post("shared_tasks", rows, [removeStale](bool ok, const QJsonValue&, const QString&) {
        if (ok)
            removeStale();
    }, "resolution=merge-duplicates");
}

void SyncService::pullStars()
{
    // Newest first: anything older was applied on an earlier pass.
    const QString me = m_client->userId();
    m_client->get("star_ledger?select=id,delta,reason&order=created_at.desc,id.desc&limit=200",
                  [this, me](bool ok, const QJsonValue& data, const QString&) {
        if (!ok || m_client->userId() != me)
            return;
        int added = 0;
        for (const QJsonValue& v : data.toArray()) {
            const QJsonObject row = v.toObject();
            const QString key = "ledger:" + row["id"].toString();
            if (row["id"].toString().isEmpty() || m_store->rewards.credited.contains(key))
                continue;
            // Kept in Rewards::credited, so the balance and "already paid" are
            // saved together in the same atomic data file write.
            m_store->rewards.credited.insert(key);
            m_store->addStars(row["delta"].toInt(), row["reason"].toString());
            added += row["delta"].toInt();
        }
        if (added != 0) {
            m_store->commit();
            emit starsReceived(added);
        }
    });
}

void SyncService::goOffline()
{
    if (!m_client->signedIn())
        return;
    // Closing: tell friends right away, but never hold the app up for long.
    QEventLoop wait;
    m_client->post("presence",
                   QJsonObject{{"user_id", m_client->userId()}, {"state", "offline"},
                               {"ends_at", QJsonValue::Null},
                               {"updated_at", isoUtc(QDateTime::currentDateTime())}},
                   [&wait](bool, const QJsonValue&, const QString&) { wait.quit(); },
                   "resolution=merge-duplicates");
    QTimer::singleShot(1500, &wait, &QEventLoop::quit);
    wait.exec();
}

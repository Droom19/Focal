#pragma once

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QTimer>

class DataStore;
class PomodoroTimer;
class SupabaseClient;

// Keeps the signed-in account in step with the local data (local JSON stays
// the source of truth; everything works offline and catches up later):
//  - uploads focus sessions >= 1 min (by id, so a retry never double counts)
//  - publishes the live status (focusing / break / online / offline)
//  - shares today's and upcoming tasks (visible only if the user enables it per group)
//  - keeps the daily goal on the profile, registers this install's device id
//  - applies server-granted stars (referral rewards) exactly once
class SyncService : public QObject {
    Q_OBJECT
public:
    SyncService(DataStore* store, PomodoroTimer* timer, SupabaseClient* client, QObject* parent = nullptr);

    // Hashed, stable id of this Windows install (used against self-referrals).
    static QString deviceId();
    QDateTime lastSync() const { return m_lastSync; }
    bool busy() const { return m_busy; }

public slots:
    void syncNow();
    void goOffline();   // Focal is closing

signals:
    void synced();                 // lastSync() changed
    void starsReceived(int stars); // referral rewards applied

private:
    void uploadSessions();
    void pushPresence();
    void pushTasks();
    void pullStars();
    void loadState();
    void saveState() const;

    DataStore* m_store;
    PomodoroTimer* m_timer;
    SupabaseClient* m_client;
    QTimer m_presenceTimer;   // 60 s
    QTimer m_debounce;        // data changed: sync a few seconds later
    QTimer m_slowTimer;       // 5 min: stars and a full pass
    QSet<QString> m_uploaded;      // focus session ids already on the server
    QDateTime m_since;             // local sessions ending before this belong to another account
    QDateTime m_lastSync;
    QString m_lastState;
    bool m_busy = false;
};

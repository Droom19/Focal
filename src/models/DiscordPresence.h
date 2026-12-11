#pragma once

#include <QDateTime>
#include <QLocalSocket>
#include <QObject>
#include <QTimer>

class DataStore;
class PomodoroTimer;

// Optional Discord Rich Presence ("Focusing · 18 min left" on your Discord
// profile). Talks to the Discord desktop app over its local pipe; if Discord
// isn't running or the feature is off, it does nothing and costs nothing.
// Respects Settings: discordPresence (on/off), discordShowTimer,
// discordShowNames (what you're working on; off by default for privacy).
class DiscordPresence : public QObject {
    Q_OBJECT
public:
    // The Discord application ("Focal") that shows up on profiles. Created by
    // the owner in the Discord Developer Portal; empty = feature unavailable.
    static const char* const ClientId;
    static bool available();

    DiscordPresence(DataStore* store, PomodoroTimer* timer, QObject* parent = nullptr);
    ~DiscordPresence() override;

    // What would be shown now (also used by tests and the Settings preview).
    struct Activity {
        QString details;     // first line, e.g. "Focusing"
        QString state;       // second line, e.g. "Calculus review"
        qint64 endsAt = 0;   // unix seconds; Discord shows a countdown
    };
    Activity currentActivity() const;

private:
    void refresh();            // settings or app state changed
    void connectToDiscord();
    void send(int opcode, const QByteArray& json);
    void sendActivity();
    void clearActivity();

    DataStore* m_store;
    PomodoroTimer* m_timer;
    QLocalSocket m_socket;
    QTimer m_retry;            // reconnects while enabled and Discord is closed
    QTimer m_throttle;         // Discord allows ~5 updates per 20 s
    bool m_ready = false;      // handshake done
    bool m_pending = false;
    QString m_lastSent;
};

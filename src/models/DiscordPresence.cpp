#include "models/DiscordPresence.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>
#include <QUuid>

#include "data/DataStore.h"
#include "models/PomodoroTimer.h"

// Set this to the Application ID from https://discord.com/developers/applications
// (not a secret: every Rich Presence app ships it).
const char* const DiscordPresence::ClientId = "1580766251746066739";

namespace {
enum Opcode { Handshake = 0, Frame = 1, Close = 2 };
}

bool DiscordPresence::available()
{
    return ClientId[0] != '\0';
}

DiscordPresence::DiscordPresence(DataStore* store, PomodoroTimer* timer, QObject* parent)
    : QObject(parent), m_store(store), m_timer(timer)
{
    m_retry.setInterval(30 * 1000);
    connect(&m_retry, &QTimer::timeout, this, &DiscordPresence::connectToDiscord);
    m_throttle.setSingleShot(true);
    m_throttle.setInterval(5 * 1000);
    connect(&m_throttle, &QTimer::timeout, this, [this] {
        if (m_pending)
            sendActivity();
    });
    connect(&m_socket, &QLocalSocket::connected, this, [this] {
        const QJsonObject hello{{"v", 1}, {"client_id", QString::fromLatin1(ClientId)}};
        send(Handshake, QJsonDocument(hello).toJson(QJsonDocument::Compact));
    });
    connect(&m_socket, &QLocalSocket::readyRead, this, [this] {
        m_socket.readAll();   // first reply = READY; later replies need no handling
        if (!m_ready) {
            m_ready = true;
            m_lastSent.clear();
            sendActivity();
        }
    });
    connect(&m_socket, &QLocalSocket::disconnected, this, [this] { m_ready = false; });
    connect(m_store, &DataStore::changed, this, &DiscordPresence::refresh);
    connect(m_timer, &PomodoroTimer::stateChanged, this, &DiscordPresence::refresh);
    refresh();
}

DiscordPresence::~DiscordPresence()
{
    if (m_ready)
        clearActivity();
    m_socket.disconnectFromServer();
}

DiscordPresence::Activity DiscordPresence::currentActivity() const
{
    const Settings& s = m_store->settings;
    Activity a;
    const bool running = m_timer->state() == PomodoroTimer::State::Running;
    if (running && m_timer->stage() == PomodoroTimer::Stage::Focus) {
        a.details = tr("Focusing");
        if (s.discordShowNames && !m_timer->intention().trimmed().isEmpty())
            a.state = m_timer->intention().trimmed().left(100);
        else
            a.state = tr("Focus session · %1 min").arg(m_timer->totalMs() / 60000);
        if (s.discordShowTimer)
            a.endsAt = QDateTime::currentSecsSinceEpoch() + m_timer->remainingMs() / 1000;
    } else if (running) {
        a.details = tr("Taking a break");
        if (s.discordShowTimer)
            a.endsAt = QDateTime::currentSecsSinceEpoch() + m_timer->remainingMs() / 1000;
    } else if (m_store->activeDeepWork) {
        a.details = tr("Deep work");
        if (s.discordShowNames)
            a.state = m_store->activeDeepWork->intention.left(100);
    } else {
        a.details = tr("Planning with Focal");
        a.state = tr("%1 focus minutes today").arg(m_store->focusMinutesOn(QDate::currentDate()));
    }
    return a;
}

void DiscordPresence::refresh()
{
    const bool wanted = available() && m_store->settings.discordPresence;
    if (!wanted) {
        m_retry.stop();
        if (m_ready)
            clearActivity();
        m_socket.disconnectFromServer();
        return;
    }
    if (m_socket.state() == QLocalSocket::UnconnectedState) {
        connectToDiscord();
        m_retry.start();
        return;
    }
    sendActivity();
}

void DiscordPresence::connectToDiscord()
{
    if (m_socket.state() != QLocalSocket::UnconnectedState)
        return;
    // Discord listens on discord-ipc-0 (or -1.. when several clients run).
    m_socket.connectToServer("discord-ipc-0");
}

void DiscordPresence::send(int opcode, const QByteArray& json)
{
    QByteArray header(8, '\0');
    qToLittleEndian<qint32>(opcode, header.data());
    qToLittleEndian<qint32>(qint32(json.size()), header.data() + 4);
    m_socket.write(header + json);
    m_socket.flush();
}

void DiscordPresence::sendActivity()
{
    if (!m_ready)
        return;
    if (m_throttle.isActive()) {   // too soon: send the latest state when allowed
        m_pending = true;
        return;
    }
    m_pending = false;
    const Activity a = currentActivity();
    QJsonObject activity{{"details", a.details}};
    if (!a.state.isEmpty())
        activity["state"] = a.state;
    if (a.endsAt > 0)
        activity["timestamps"] = QJsonObject{{"end", a.endsAt}};
    activity["assets"] = QJsonObject{{"large_image", "focal"}, {"large_text", "Focal"}};
    const QJsonObject cmd{{"cmd", "SET_ACTIVITY"}, {"nonce", QUuid::createUuid().toString(QUuid::WithoutBraces)},
                          {"args", QJsonObject{{"pid", qint64(QCoreApplication::applicationPid())},
                                               {"activity", activity}}}};
    const QByteArray json = QJsonDocument(cmd).toJson(QJsonDocument::Compact);
    const QString key = a.details + a.state + QString::number(a.endsAt / 30);   // ignore tiny clock drift
    if (key == m_lastSent)
        return;
    m_lastSent = key;
    send(Frame, json);
    m_throttle.start();
}

void DiscordPresence::clearActivity()
{
    const QJsonObject cmd{{"cmd", "SET_ACTIVITY"}, {"nonce", QUuid::createUuid().toString(QUuid::WithoutBraces)},
                          {"args", QJsonObject{{"pid", qint64(QCoreApplication::applicationPid())}}}};
    send(Frame, QJsonDocument(cmd).toJson(QJsonDocument::Compact));
    m_lastSent.clear();
}

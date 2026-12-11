#pragma once

#include <functional>

#include <QDateTime>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QObject>

class QTcpServer;

// Minimal client for Focal's Supabase project (Auth + PostgREST + RPC) over
// plain HTTPS. Signing in is optional: Focal works fully offline without it.
//
// The session (access + refresh token) is stored encrypted for the current
// Windows user (DPAPI) in AppData\Focal\account.bin and refreshed on demand.
// Every callback runs on the GUI thread, exactly once.
class SupabaseClient : public QObject {
    Q_OBJECT
public:
    // Public by design: the publishable key only allows what the database's
    // Row Level Security rules allow. Never put a secret key in the app.
    static const char* const Url;
    static const char* const PublishableKey;
    // Loopback address Supabase redirects to after "Continue with Discord".
    // Must be listed in Supabase > Authentication > URL Configuration > Redirect URLs.
    static constexpr quint16 OAuthPort = 53682;

    // ok: request succeeded; data: parsed JSON body; error: short readable message.
    using Reply = std::function<void(bool ok, const QJsonValue& data, const QString& error)>;

    // guest: a one-time session that never signs in nor reads or writes account files.
    explicit SupabaseClient(bool guest = false, QObject* parent = nullptr);
    bool isGuest() const { return m_guest; }
    ~SupabaseClient() override;

    bool signedIn() const { return !m_refreshToken.isEmpty(); }
    QString userId() const { return m_userId; }
    QString email() const { return m_email; }
    QString displayName() const { return m_name; }     // Discord name or email name
    QString avatarUrl() const { return m_avatarUrl; }

    // Email + password. Sign-up sends a confirmation email; the account can
    // sign in once the link was opened (data.message says so).
    void signUp(const QString& email, const QString& password, Reply done);
    void signIn(const QString& email, const QString& password, Reply done);
    // Opens the browser on Discord's consent page; finishes when the browser
    // comes back to the loopback address (or fails after 3 minutes).
    void signInWithDiscord(Reply done);
    void signOut();

    // PostgREST (paths are relative to /rest/v1/, e.g. "groups?select=*").
    void rpc(const QString& function, const QJsonObject& args, Reply done);
    void get(const QString& pathAndQuery, Reply done);
    // prefer: optional "Prefer" header, e.g. "resolution=ignore-duplicates" or
    // "resolution=merge-duplicates" (upsert).
    void post(const QString& table, const QJsonValue& body, Reply done, const QString& prefer = {});
    void patch(const QString& pathAndQuery, const QJsonObject& body, Reply done);
    void remove(const QString& pathAndQuery, Reply done);

signals:
    void sessionChanged();   // signed in, signed out, or the session expired

private:
    enum class Method { Get, Post, Patch, Delete };
    void request(Method method, const QString& url, const QByteArray& body, const QString& prefer,
                 bool authed, Reply done);
    void withFreshToken(std::function<void(bool ok, const QString& error)> next);
    void authToken(const QString& grantType, const QJsonObject& body, Reply done);
    void startDiscordFlow(Reply done);
    void adoptSession(const QJsonObject& session);
    void loadSession();
    void saveSession() const;
    void clearSession();

    QNetworkAccessManager m_net;
    QString m_accessToken, m_refreshToken, m_userId, m_email, m_name, m_avatarUrl;
    QDateTime m_expiresAt;
    QList<std::function<void(bool, const QString&)>> m_waitingForRefresh;
    bool m_refreshing = false;
    QTcpServer* m_oauthServer = nullptr;
    int m_oauthAttempt = 0;   // only the latest Discord attempt may sign in
    int m_generation = 0;     // bumps on every sign-in/out; stale replies are ignored
    bool m_guest = false;
};

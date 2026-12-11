#include "net/SupabaseClient.h"

#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QPointer>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrlQuery>

#include <windows.h>
#include <dpapi.h>

const char* const SupabaseClient::Url = "https://uyjbkajsxxgizfdyxydv.supabase.co";
const char* const SupabaseClient::PublishableKey = "sb_publishable_p2NiUpJf8aTiM1H40ID1FA_2dO47isZ";

namespace {

QString sessionPath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + "/account.bin";
}

// Encrypted for the current Windows user only (DPAPI).
QByteArray protect(const QByteArray& plain, bool encrypt)
{
    DATA_BLOB in{DWORD(plain.size()), reinterpret_cast<BYTE*>(const_cast<char*>(plain.data()))};
    DATA_BLOB out{};
    const BOOL ok = encrypt ? CryptProtectData(&in, L"Focal", nullptr, nullptr, nullptr, 0, &out)
                            : CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, 0, &out);
    if (!ok)
        return {};
    QByteArray result(reinterpret_cast<const char*>(out.pbData), int(out.cbData));
    LocalFree(out.pbData);
    return result;
}

QString errorText(const QJsonValue& body, QNetworkReply* reply)
{
    const QJsonObject o = body.toObject();
    for (const char* key : {"msg", "message", "error_description", "error"})
        if (o.value(key).isString() && !o.value(key).toString().isEmpty())
            return o.value(key).toString();
    if (reply->error() != QNetworkReply::NoError
        && !reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid())
        return "Network: " + reply->errorString();   // offline, DNS, TLS...
    return QString("Request failed (%1)").arg(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt());
}

QString base64Url(const QByteArray& bytes)
{
    return QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

} // namespace

SupabaseClient::SupabaseClient(bool guest, QObject* parent) : QObject(parent), m_guest(guest)
{
    if (!m_guest)   // a guest session never uses (or touches) the saved account
        loadSession();
}

SupabaseClient::~SupabaseClient() = default;

// ---- Session ---------------------------------------------------------------------

void SupabaseClient::adoptSession(const QJsonObject& s)
{
    ++m_generation;
    m_accessToken = s["access_token"].toString();
    m_refreshToken = s["refresh_token"].toString();
    m_expiresAt = QDateTime::currentDateTimeUtc().addSecs(s["expires_in"].toInt(3600));
    const QJsonObject user = s["user"].toObject();
    const QJsonObject meta = user["user_metadata"].toObject();
    m_userId = user["id"].toString();
    m_email = user["email"].toString();
    m_name = meta["full_name"].toString(meta["name"].toString(m_email.section('@', 0, 0)));
    m_avatarUrl = meta["avatar_url"].toString();
    saveSession();
}

void SupabaseClient::saveSession() const
{
    const QJsonObject o{{"access_token", m_accessToken}, {"refresh_token", m_refreshToken},
                        {"expires_at", m_expiresAt.toString(Qt::ISODate)}, {"user_id", m_userId},
                        {"email", m_email}, {"name", m_name}, {"avatar_url", m_avatarUrl}};
    QSaveFile f(sessionPath());
    const QByteArray sealed = protect(QJsonDocument(o).toJson(QJsonDocument::Compact), true);
    if (!sealed.isEmpty() && f.open(QIODevice::WriteOnly) && f.write(sealed) == sealed.size())
        f.commit();
}

void SupabaseClient::loadSession()
{
    QFile f(sessionPath());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject o = QJsonDocument::fromJson(protect(f.readAll(), false)).object();
    m_accessToken = o["access_token"].toString();
    m_refreshToken = o["refresh_token"].toString();
    m_expiresAt = QDateTime::fromString(o["expires_at"].toString(), Qt::ISODate);
    m_userId = o["user_id"].toString();
    m_email = o["email"].toString();
    m_name = o["name"].toString();
    m_avatarUrl = o["avatar_url"].toString();
}

void SupabaseClient::clearSession()
{
    const bool was = signedIn();
    ++m_generation;
    m_accessToken.clear();
    m_refreshToken.clear();
    m_userId.clear();
    m_email.clear();
    m_name.clear();
    m_avatarUrl.clear();
    if (!m_guest)
        QFile::remove(sessionPath());
    if (was)
        emit sessionChanged();
}

// ---- Auth ---------------------------------------------------------------------------

void SupabaseClient::authToken(const QString& grantType, const QJsonObject& body, Reply done)
{
    request(Method::Post, QString("%1/auth/v1/token?grant_type=%2").arg(Url, grantType),
            QJsonDocument(body).toJson(QJsonDocument::Compact), {}, false,
            [this, done](bool ok, const QJsonValue& data, const QString& error) {
                if (ok && data.toObject().contains("access_token")) {
                    adoptSession(data.toObject());
                    emit sessionChanged();
                }
                done(ok, data, error);
            });
}

void SupabaseClient::signIn(const QString& email, const QString& password, Reply done)
{
    if (m_guest) {
        done(false, {}, "Accounts aren't available in a guest session.");
        return;
    }
    authToken("password", {{"email", email.trimmed()}, {"password", password}}, std::move(done));
}

void SupabaseClient::signUp(const QString& email, const QString& password, Reply done)
{
    if (m_guest) {
        done(false, {}, "Accounts aren't available in a guest session.");
        return;
    }
    const QJsonObject body{{"email", email.trimmed()}, {"password", password}};
    request(Method::Post, QString("%1/auth/v1/signup").arg(Url), QJsonDocument(body).toJson(), {}, false,
            [this, done](bool ok, const QJsonValue& data, const QString& error) {
                if (ok && data.toObject().contains("access_token")) {   // no email confirmation needed
                    adoptSession(data.toObject());
                    emit sessionChanged();
                    done(true, QJsonObject{{"message", "Account created. You're signed in."}}, {});
                } else if (ok) {
                    done(true, QJsonObject{{"message", "Check your email and open the confirmation link, "
                                                       "then sign in here."}}, {});
                } else {
                    done(false, data, error);
                }
            });
}

void SupabaseClient::signInWithDiscord(Reply done)
{
    if (m_guest) {
        done(false, {}, "Accounts aren't available in a guest session.");
        return;
    }
    // Ask the server first: with the provider off, the browser would only
    // show an error page.
    request(Method::Get, QString("%1/auth/v1/settings").arg(Url), {}, {}, false,
            [this, done](bool ok, const QJsonValue& data, const QString& error) {
        if (!ok) {
            done(false, {}, error);
            return;
        }
        if (!data.toObject()["external"].toObject()["discord"].toBool()) {
            done(false, {}, "Discord sign-in isn't turned on for Focal yet. Use email for now.");
            return;
        }
        startDiscordFlow(done);
    });
}

void SupabaseClient::startDiscordFlow(Reply done)
{
    // OAuth with PKCE: the browser does the Discord consent, Supabase sends it
    // back to a one-time listener on 127.0.0.1, and the code is swapped for a session.
    const int attempt = ++m_oauthAttempt;   // only the latest attempt may sign in
    if (m_oauthServer) {
        m_oauthServer->close();
        m_oauthServer->deleteLater();
    }
    m_oauthServer = new QTcpServer(this);
    if (!m_oauthServer->listen(QHostAddress::LocalHost, OAuthPort)) {
        done(false, {}, "Port " + QString::number(OAuthPort) + " is busy. Close other sign-in windows and retry.");
        return;
    }
    QByteArray random(48, '\0');
    for (char& c : random)
        c = char(QRandomGenerator::system()->bounded(256));
    const QString verifier = base64Url(random);
    const QString challenge = base64Url(QCryptographicHash::hash(verifier.toLatin1(), QCryptographicHash::Sha256));
    const QString redirect = QString("http://127.0.0.1:%1/callback").arg(OAuthPort);

    QPointer<QTcpServer> server = m_oauthServer;
    auto finished = std::make_shared<bool>(false);
    auto finish = [this, server, finished, done, attempt](bool ok, const QJsonValue& data, const QString& error) {
        if (*finished)
            return;
        if (attempt != m_oauthAttempt) {   // a newer attempt replaced this one
            *finished = true;
            return;
        }
        *finished = true;
        if (server) {
            server->close();
            server->deleteLater();
        }
        if (m_oauthServer == server)
            m_oauthServer = nullptr;
        done(ok, data, error);
    };
    QTimer::singleShot(3 * 60 * 1000, this, [finish] { finish(false, {}, "Discord sign-in timed out."); });

    connect(m_oauthServer, &QTcpServer::newConnection, this, [this, server, verifier, finish, finished, attempt] {
        if (!server)
            return;
        QTcpSocket* socket = server->nextPendingConnection();
        auto buffer = std::make_shared<QByteArray>();
        connect(socket, &QTcpSocket::readyRead, socket, [this, socket, verifier, finish, finished, attempt, buffer] {
            *buffer += socket->readAll();
            if (!buffer->contains("\r\n")) {   // wait for the whole request line
                if (buffer->size() > 8192)
                    socket->abort();
                return;
            }
            const QByteArray target = buffer->left(buffer->indexOf("\r\n")).split(' ').value(1);
            const QUrl callback(QString::fromLatin1(target));
            const QUrlQuery query(callback.query());
            const QString code = query.queryItemValue("code");
            const QString problem = query.queryItemValue("error_description", QUrl::FullyDecoded);
            const QByteArray page = code.isEmpty()
                ? "<h2>Sign-in was cancelled.</h2><p>You can close this tab and go back to Focal.</p>"
                : "<h2>You're signed in to Focal.</h2><p>You can close this tab and go back to the app.</p>";
            socket->write("HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\n"
                          "Content-Length: " + QByteArray::number(page.size()) + "\r\n\r\n" + page);
            socket->disconnectFromHost();
            socket->deleteLater();
            if (callback.path() != "/callback")
                return;   // e.g. a favicon request
            if (code.isEmpty()) {
                finish(false, {}, problem.isEmpty() ? QString("Discord sign-in was cancelled.") : problem);
                return;
            }
            // Swap the code for a session; adopt it only if this attempt is still current.
            const QJsonObject body{{"auth_code", code}, {"code_verifier", verifier}};
            request(Method::Post, QString("%1/auth/v1/token?grant_type=pkce").arg(Url),
                    QJsonDocument(body).toJson(QJsonDocument::Compact), {}, false,
                    [this, finish, finished, attempt](bool ok, const QJsonValue& data, const QString& error) {
                if (*finished || attempt != m_oauthAttempt)
                    return;
                if (ok && data.toObject().contains("access_token")) {
                    adoptSession(data.toObject());
                    emit sessionChanged();
                }
                finish(ok, data, error);
            });
        });
    });

    QUrl url(QString("%1/auth/v1/authorize").arg(Url));
    QUrlQuery q;
    q.addQueryItem("provider", "discord");
    q.addQueryItem("redirect_to", redirect);
    q.addQueryItem("code_challenge", challenge);
    q.addQueryItem("code_challenge_method", "s256");
    url.setQuery(q);
    if (!QDesktopServices::openUrl(url))
        finish(false, {}, "Couldn't open the web browser.");
}

void SupabaseClient::signOut()
{
    ++m_oauthAttempt;   // a pending Discord sign-in must not sign back in
    if (!m_accessToken.isEmpty()) {   // best effort: end it on the server with its own token
        QNetworkRequest req{QUrl(QString("%1/auth/v1/logout").arg(Url))};
        req.setRawHeader("apikey", PublishableKey);
        req.setRawHeader("Authorization", "Bearer " + m_accessToken.toUtf8());
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        QNetworkReply* reply = m_net.post(req, "{}");
        connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    }
    clearSession();
}

void SupabaseClient::withFreshToken(std::function<void(bool, const QString&)> next)
{
    if (!signedIn()) {
        next(false, "Not signed in.");
        return;
    }
    if (!m_accessToken.isEmpty() && m_expiresAt.isValid()
        && QDateTime::currentDateTimeUtc().secsTo(m_expiresAt) > 60) {
        next(true, {});
        return;
    }
    m_waitingForRefresh << next;
    if (m_refreshing)
        return;
    m_refreshing = true;
    const int generation = m_generation;
    const QJsonObject body{{"refresh_token", m_refreshToken}};
    request(Method::Post, QString("%1/auth/v1/token?grant_type=refresh_token").arg(Url),
            QJsonDocument(body).toJson(QJsonDocument::Compact), {}, false,
            [this, generation](bool ok, const QJsonValue& data, const QString& error) {
                m_refreshing = false;
                if (generation != m_generation) {   // signed out or in again meanwhile: drop it
                    const auto waiting = std::exchange(m_waitingForRefresh, {});
                    for (const auto& w : waiting)
                        w(false, "Session changed.");
                    return;
                }
                const bool refreshed = ok && data.toObject().contains("access_token");
                if (refreshed)
                    adoptSession(data.toObject());
                else if (error.contains("Invalid Refresh Token", Qt::CaseInsensitive)
                         || error.contains("refresh_token_not_found") || error.contains("session_not_found"))
                    clearSession();   // revoked or expired: sign in again
                // anything else (offline, 429, 503...) keeps the session and retries later
                const auto waiting = std::exchange(m_waitingForRefresh, {});
                for (const auto& w : waiting)
                    w(refreshed, refreshed ? QString() : error);
            });
}

// ---- Data API --------------------------------------------------------------------------

void SupabaseClient::request(Method method, const QString& url, const QByteArray& body, const QString& prefer,
                             bool authed, Reply done)
{
    auto send = [this, method, url, body, prefer, done](bool ok, const QString& error) {
        if (!ok) {
            done(false, {}, error);
            return;
        }
        QNetworkRequest req{QUrl(url)};
        req.setRawHeader("apikey", PublishableKey);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        req.setTransferTimeout(20000);
        if (!m_accessToken.isEmpty() && (url.contains("/rest/v1/") || url.endsWith("/logout")))
            req.setRawHeader("Authorization", "Bearer " + m_accessToken.toUtf8());
        if (!prefer.isEmpty())
            req.setRawHeader("Prefer", prefer.toUtf8());
        QNetworkReply* reply = nullptr;
        switch (method) {
        case Method::Get:    reply = m_net.get(req); break;
        case Method::Post:   reply = m_net.post(req, body); break;
        case Method::Patch:  reply = m_net.sendCustomRequest(req, "PATCH", body); break;
        case Method::Delete: reply = m_net.deleteResource(req); break;
        }
        connect(reply, &QNetworkReply::finished, this, [reply, done] {
            reply->deleteLater();
            const QByteArray raw = reply->readAll();
            const QJsonDocument doc = QJsonDocument::fromJson(raw);
            const QJsonValue data = doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool ok = reply->error() == QNetworkReply::NoError && status >= 200 && status < 300;
            done(ok, data, ok ? QString() : errorText(data, reply));
        });
    };
    if (authed)
        withFreshToken(send);
    else
        send(true, {});
}

void SupabaseClient::rpc(const QString& function, const QJsonObject& args, Reply done)
{
    request(Method::Post, QString("%1/rest/v1/rpc/%2").arg(Url, function),
            QJsonDocument(args).toJson(QJsonDocument::Compact), {}, true, std::move(done));
}

void SupabaseClient::get(const QString& pathAndQuery, Reply done)
{
    request(Method::Get, QString("%1/rest/v1/%2").arg(Url, pathAndQuery), {}, {}, true, std::move(done));
}

void SupabaseClient::post(const QString& table, const QJsonValue& body, Reply done, const QString& prefer)
{
    const QByteArray json = body.isArray() ? QJsonDocument(body.toArray()).toJson(QJsonDocument::Compact)
                                           : QJsonDocument(body.toObject()).toJson(QJsonDocument::Compact);
    request(Method::Post, QString("%1/rest/v1/%2").arg(Url, table), json, prefer, true, std::move(done));
}

void SupabaseClient::patch(const QString& pathAndQuery, const QJsonObject& body, Reply done)
{
    request(Method::Patch, QString("%1/rest/v1/%2").arg(Url, pathAndQuery),
            QJsonDocument(body).toJson(QJsonDocument::Compact), "return=minimal", true, std::move(done));
}

void SupabaseClient::remove(const QString& pathAndQuery, Reply done)
{
    request(Method::Delete, QString("%1/rest/v1/%2").arg(Url, pathAndQuery), {}, {}, true, std::move(done));
}

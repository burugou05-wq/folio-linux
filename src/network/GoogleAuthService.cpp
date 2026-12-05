#include "network/GoogleAuthService.hpp"
#include "network/HttpClient.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QEventLoop>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QRandomGenerator>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTimer>
#include <QUrlQuery>

namespace folio {

namespace {

QString randomUrlSafeString(int byteCount) {
    QByteArray bytes(byteCount, Qt::Uninitialized);
    auto* rng = QRandomGenerator::global();
    for (int i = 0; i < byteCount; ++i) {
        bytes[i] = static_cast<char>(rng->bounded(256));
    }
    return GoogleAuthService::base64UrlEncode(bytes);
}

void sendHttpHtml(QTcpSocket* socket, const QByteArray& statusLine, const QString& html) {
    const QByteArray body = html.toUtf8();
    const QByteArray header = QByteArray("HTTP/1.1 ") + statusLine + "\r\n"
        + "Content-Type: text/html; charset=utf-8\r\n"
        + "Content-Length: " + QByteArray::number(body.size()) + "\r\n"
        + "Connection: close\r\n\r\n";
    socket->write(header);
    socket->write(body);
    socket->flush();
    socket->disconnectFromHost();
}

} // namespace

GoogleAuthService::GoogleAuthService(const LibraryStorage& storage, QObject* parent)
    : QObject(parent)
    , m_storage(storage)
    , m_config(storage.loadSyncConfig())
    , m_tokens(storage.loadAuthTokens()) {}

void GoogleAuthService::setConfig(const GoogleSyncConfig& cfg) {
    GoogleSyncConfig normalized = cfg;
    normalized.clientID = normalized.clientID.trimmed();
    normalized.clientSecret = normalized.clientSecret.trimmed();
    if (normalized == m_config) return;
    m_config = normalized;
    m_storage.saveSyncConfig(m_config);
    emit configChanged();
}

void GoogleAuthService::setClientID(const QString& id) {
    GoogleSyncConfig copy = m_config;
    copy.clientID = id.trimmed();
    setConfig(copy);
}

void GoogleAuthService::setClientSecret(const QString& secret) {
    GoogleSyncConfig copy = m_config;
    copy.clientSecret = secret.trimmed();
    setConfig(copy);
}

void GoogleAuthService::setAutoSyncEnabled(bool enabled) {
    GoogleSyncConfig copy = m_config;
    copy.autoSyncEnabled = enabled;
    setConfig(copy);
}

void GoogleAuthService::resetToDefaultClientConfig() {
    GoogleSyncConfig defaults = LibraryStorage::bundledDefaultSyncConfig();
    defaults.autoSyncEnabled = m_config.autoSyncEnabled;
    setConfig(defaults);
}

QString GoogleAuthService::base64UrlEncode(const QByteArray& bytes) {
    QByteArray b64 = bytes.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return QString::fromLatin1(b64);
}

QString GoogleAuthService::generateCodeVerifier() {
    return randomUrlSafeString(48);
}

QString GoogleAuthService::codeChallengeS256(const QString& verifier) {
    const QByteArray digest = QCryptographicHash::hash(verifier.toUtf8(), QCryptographicHash::Sha256);
    return base64UrlEncode(digest);
}

void GoogleAuthService::signOut() {
    const QString tokenToRevoke = m_tokens
        ? (!m_tokens->refreshToken.isEmpty() ? m_tokens->refreshToken : m_tokens->accessToken)
        : QString();

    m_tokens.reset();
    m_storage.clearAuthTokens();
    emit authStateChanged();

    if (!tokenToRevoke.isEmpty()) {
        QThread* thread = QThread::create([tokenToRevoke]() {
            const QByteArray body = HttpClient::formUrlEncode({{QStringLiteral("token"), tokenToRevoke}});
            HttpClient::request(
                QStringLiteral("POST"),
                QUrl(QStringLiteral("https://oauth2.googleapis.com/revoke")),
                {{"Content-Type", "application/x-www-form-urlencoded; charset=utf-8"}},
                body,
                10000);
        });
        QObject::connect(thread, &QThread::finished, thread, &QObject::deleteLater);
        thread->start();
    }
}

GoogleAuthResult GoogleAuthService::signInInteractive(const std::function<void(const QUrl&)>& openBrowserFn) {
    const QString cid = m_config.clientID.trimmed();
    if (cid.isEmpty()) {
        return {false, GoogleAuthErrorCode::MissingClientId,
            QStringLiteral("Google OAuth Client ID が設定されていません。同期設定から入力してください。")};
    }
    if (m_isAuthenticating) {
        return {false, GoogleAuthErrorCode::AuthorizationCancelledOrTimedOut,
            QStringLiteral("認証処理がすでに進行中です。")};
    }

    m_isAuthenticating = true;
    QMetaObject::invokeMethod(this, "authStateChanged", Qt::QueuedConnection);
    auto resetFlag = [&]() {
        m_isAuthenticating = false;
        QMetaObject::invokeMethod(this, "authStateChanged", Qt::QueuedConnection);
    };

    const QString codeVerifier = generateCodeVerifier();
    const QString codeChallenge = codeChallengeS256(codeVerifier);
    const QString expectedState = randomUrlSafeString(24);

    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) {
        resetFlag();
        return {false, GoogleAuthErrorCode::ListenerFailed,
            QStringLiteral("認証コールバックの待ち受けを開始できませんでした: %1").arg(server.errorString())};
    }

    const quint16 port = server.serverPort();
    const QString redirectUri = QStringLiteral("http://127.0.0.1:%1/callback").arg(port);

    QUrl authUrl(QStringLiteral("https://accounts.google.com/o/oauth2/v2/auth"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), cid);
    query.addQueryItem(QStringLiteral("redirect_uri"), redirectUri);
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("scope"), QStringLiteral(
        "https://www.googleapis.com/auth/drive.file "
        "https://www.googleapis.com/auth/userinfo.email "
        "https://www.googleapis.com/auth/userinfo.profile"));
    query.addQueryItem(QStringLiteral("code_challenge"), codeChallenge);
    query.addQueryItem(QStringLiteral("code_challenge_method"), QStringLiteral("S256"));
    query.addQueryItem(QStringLiteral("access_type"), QStringLiteral("offline"));
    query.addQueryItem(QStringLiteral("prompt"), QStringLiteral("consent"));
    query.addQueryItem(QStringLiteral("state"), expectedState);
    authUrl.setQuery(query);

    QString capturedCode;
    GoogleAuthErrorCode cbErrorCode = GoogleAuthErrorCode::AuthorizationCancelledOrTimedOut;
    QString cbErrorMessage = QStringLiteral("Google サインインがキャンセルされたかタイムアウトしました。");
    bool done = false;

    QEventLoop loop;
    QTimer timeoutTimer;
    timeoutTimer.setSingleShot(true);
    QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, &QEventLoop::quit);

    QObject::connect(&server, &QTcpServer::newConnection, &loop, [&]() {
        while (server.hasPendingConnections()) {
            QTcpSocket* socket = server.nextPendingConnection();
            QObject::connect(socket, &QTcpSocket::readyRead, &loop, [&, socket]() {
                const QByteArray raw = socket->readAll();
                const int crlf = raw.indexOf("\r\n");
                const QByteArray firstLine = crlf > 0 ? raw.left(crlf) : raw;
                const QList<QByteArray> parts = firstLine.split(' ');
                if (parts.size() < 2) {
                    socket->disconnectFromHost();
                    return;
                }
                const QString target = QString::fromUtf8(parts[1]);
                if (target.startsWith(QStringLiteral("/favicon.ico"))) {
                    sendHttpHtml(socket, "404 Not Found", {});
                    return;
                }
                const QUrl parsed(QStringLiteral("http://127.0.0.1") + target);
                if (parsed.path() != QStringLiteral("/callback")) {
                    sendHttpHtml(socket, "404 Not Found", QStringLiteral("Not Found"));
                    return;
                }

                const QUrlQuery q(parsed);
                const QString err = q.queryItemValue(QStringLiteral("error"));
                if (!err.isEmpty()) {
                    sendHttpHtml(socket, "200 OK", QStringLiteral(
                        "<!doctype html><html lang=\"ja\"><meta charset=\"utf-8\">"
                        "<body style=\"font-family:sans-serif;padding:40px;text-align:center;\">"
                        "<h2>Google 連携をキャンセルしました</h2>"
                        "<p>エラー: %1</p><p>このタブを閉じて Folio に戻ってください。</p>"
                        "</body></html>").arg(err.toHtmlEscaped()));
                    cbErrorCode = GoogleAuthErrorCode::AuthorizationFailed;
                    cbErrorMessage = QStringLiteral("Google 認証に失敗しました: %1").arg(err);
                    done = true;
                    loop.quit();
                    return;
                }

                const QString state = q.queryItemValue(QStringLiteral("state"));
                const QString code = q.queryItemValue(QStringLiteral("code"));
                if (state != expectedState || code.isEmpty()) {
                    sendHttpHtml(socket, "400 Bad Request", QStringLiteral(
                        "<!doctype html><html lang=\"ja\"><meta charset=\"utf-8\">"
                        "<body style=\"font-family:sans-serif;padding:40px;text-align:center;\">"
                        "<h2>認証パラメータが一致しませんでした</h2>"
                        "<p>このタブを閉じて Folio からもう一度お試しください。</p>"
                        "</body></html>"));
                    cbErrorCode = GoogleAuthErrorCode::AuthorizationFailed;
                    cbErrorMessage = QStringLiteral("Google 認証に失敗しました: state が一致しません");
                    done = true;
                    loop.quit();
                    return;
                }

                sendHttpHtml(socket, "200 OK", QStringLiteral(
                    "<!doctype html><html lang=\"ja\"><meta charset=\"utf-8\">"
                    "<body style=\"font-family:sans-serif;padding:48px;text-align:center;\">"
                    "<h2>Folio の Google アカウント連携が完了しました</h2>"
                    "<p>このタブを閉じて Folio アプリに戻ってください。</p>"
                    "</body></html>"));
                capturedCode = code;
                done = true;
                loop.quit();
            });
            QObject::connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        }
    });

    if (openBrowserFn) {
        openBrowserFn(authUrl);
    } else {
        QMetaObject::invokeMethod(qApp, [authUrl]() {
            QDesktopServices::openUrl(authUrl);
        }, Qt::QueuedConnection);
    }

    timeoutTimer.start(180000);
    loop.exec();
    server.close();

    if (!done || capturedCode.isEmpty()) {
        resetFlag();
        return {false, cbErrorCode, cbErrorMessage};
    }

    QVector<QPair<QString, QString>> params = {
        {QStringLiteral("client_id"), cid},
        {QStringLiteral("code"), capturedCode},
        {QStringLiteral("code_verifier"), codeVerifier},
        {QStringLiteral("grant_type"), QStringLiteral("authorization_code")},
        {QStringLiteral("redirect_uri"), redirectUri}
    };
    const QString secret = m_config.clientSecret.trimmed();
    if (!secret.isEmpty()) {
        params.append({QStringLiteral("client_secret"), secret});
    }

    QString tokenErr;
    auto newTokens = postTokenRequest(params, &tokenErr);
    if (!newTokens.has_value()) {
        resetFlag();
        return {false, GoogleAuthErrorCode::TokenExchangeFailed, tokenErr};
    }

    fetchUserInfo(newTokens->accessToken, &newTokens->userEmail, &newTokens->userName);
    m_tokens = newTokens;
    m_storage.saveAuthTokens(*newTokens);
    resetFlag();
    return {true, GoogleAuthErrorCode::None, {}};
}

std::optional<QString> GoogleAuthService::validAccessToken(QString* errorOut, GoogleAuthErrorCode* codeOut) {
    if (!m_tokens.has_value()) {
        if (codeOut) *codeOut = GoogleAuthErrorCode::NotSignedIn;
        if (errorOut) *errorOut = QStringLiteral("Google アカウントにサインインしていません。");
        return std::nullopt;
    }

    if (!m_tokens->isAccessTokenExpired()) {
        return m_tokens->accessToken;
    }

    if (m_tokens->refreshToken.trimmed().isEmpty()) {
        QMetaObject::invokeMethod(this, &GoogleAuthService::signOut, Qt::QueuedConnection);
        if (codeOut) *codeOut = GoogleAuthErrorCode::NotSignedIn;
        if (errorOut) *errorOut = QStringLiteral("Google アカウントにサインインしていません。");
        return std::nullopt;
    }

    const QString cid = m_config.clientID.trimmed();
    if (cid.isEmpty()) {
        if (codeOut) *codeOut = GoogleAuthErrorCode::MissingClientId;
        if (errorOut) *errorOut = QStringLiteral("Google OAuth Client ID が設定されていません。");
        return std::nullopt;
    }

    QVector<QPair<QString, QString>> params = {
        {QStringLiteral("client_id"), cid},
        {QStringLiteral("refresh_token"), m_tokens->refreshToken},
        {QStringLiteral("grant_type"), QStringLiteral("refresh_token")}
    };
    const QString secret = m_config.clientSecret.trimmed();
    if (!secret.isEmpty()) {
        params.append({QStringLiteral("client_secret"), secret});
    }

    QString err;
    auto refreshed = postTokenRequest(params, &err);
    if (!refreshed.has_value()) {
        if (codeOut) *codeOut = GoogleAuthErrorCode::TokenExchangeFailed;
        if (errorOut) *errorOut = err;
        return std::nullopt;
    }

    GoogleAuthTokens updated = *m_tokens;
    updated.accessToken = refreshed->accessToken;
    updated.expiresAt = refreshed->expiresAt;
    if (!refreshed->refreshToken.isEmpty()) {
        updated.refreshToken = refreshed->refreshToken;
    }
    if (!refreshed->scope.isEmpty()) {
        updated.scope = refreshed->scope;
    }
    if (updated.userEmail.isEmpty()) {
        fetchUserInfo(updated.accessToken, &updated.userEmail, &updated.userName);
    }

    m_tokens = updated;
    m_storage.saveAuthTokens(updated);
    QMetaObject::invokeMethod(this, "authStateChanged", Qt::QueuedConnection);
    return updated.accessToken;
}

std::optional<GoogleAuthTokens> GoogleAuthService::postTokenRequest(
    const QVector<QPair<QString, QString>>& params,
    QString* errorOut) {
    const QByteArray body = HttpClient::formUrlEncode(params);
    for (int attempt = 1; attempt <= 2; ++attempt) {
        const HttpResponse resp = HttpClient::request(
            QStringLiteral("POST"),
            QUrl(QStringLiteral("https://oauth2.googleapis.com/token")),
            {{"Content-Type", "application/x-www-form-urlencoded; charset=utf-8"}},
            body,
            30000);

        if (resp.networkError) {
            if (attempt < 2) {
                QThread::msleep(350);
                continue;
            }
            if (errorOut) *errorOut = QStringLiteral("トークンの取得・更新に失敗しました: %1").arg(resp.errorString);
            return std::nullopt;
        }

        if (resp.statusCode < 200 || resp.statusCode >= 300) {
            const QJsonDocument errDoc = QJsonDocument::fromJson(resp.body);
            if (errDoc.isObject()) {
                const QJsonObject obj = errDoc.object();
                const QString e = obj.value(QStringLiteral("error")).toString();
                const QString d = obj.value(QStringLiteral("error_description")).toString();
                if (!e.isEmpty()) {
                    if (errorOut) {
                        *errorOut = QStringLiteral("トークンの取得・更新に失敗しました: %1: %2")
                            .arg(e, d.isEmpty() ? e : d);
                    }
                    return std::nullopt;
                }
            }
            if (errorOut) *errorOut = QStringLiteral("トークンの取得・更新に失敗しました: HTTP %1").arg(resp.statusCode);
            return std::nullopt;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(resp.body);
        if (!doc.isObject()) {
            if (errorOut) *errorOut = QStringLiteral("トークン応答を解析できませんでした");
            return std::nullopt;
        }
        const QJsonObject obj = doc.object();
        const QString accessToken = obj.value(QStringLiteral("access_token")).toString();
        if (accessToken.isEmpty()) {
            if (errorOut) *errorOut = QStringLiteral("アクセストークンが含まれていません");
            return std::nullopt;
        }

        GoogleAuthTokens tokens;
        tokens.accessToken = accessToken;
        tokens.refreshToken = obj.value(QStringLiteral("refresh_token")).toString();
        const int expiresIn = obj.value(QStringLiteral("expires_in")).toInt(3600);
        tokens.expiresAt = QDateTime::currentDateTimeUtc().addSecs(expiresIn);
        tokens.tokenType = obj.value(QStringLiteral("token_type")).toString(QStringLiteral("Bearer"));
        tokens.scope = obj.value(QStringLiteral("scope")).toString();
        return tokens;
    }
    return std::nullopt;
}

bool GoogleAuthService::fetchUserInfo(const QString& accessToken, QString* emailOut, QString* nameOut) {
    const HttpResponse resp = HttpClient::request(
        QStringLiteral("GET"),
        QUrl(QStringLiteral("https://www.googleapis.com/oauth2/v2/userinfo")),
        {{"Authorization", QByteArray("Bearer ") + accessToken.toUtf8()}},
        {},
        15000);
    if (resp.statusCode < 200 || resp.statusCode >= 300) {
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(resp.body);
    if (!doc.isObject()) return false;
    const QJsonObject obj = doc.object();
    if (emailOut) *emailOut = obj.value(QStringLiteral("email")).toString();
    if (nameOut) *nameOut = obj.value(QStringLiteral("name")).toString();
    return true;
}

} // namespace folio

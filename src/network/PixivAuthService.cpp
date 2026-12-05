#include "network/PixivAuthService.hpp"
#include "network/HttpClient.hpp"

#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWebEngineProfile>
#include <QSet>
#include <QWebEngineCookieStore>

namespace folio {

PixivAuthService::PixivAuthService(const LibraryStorage& storage, QObject* parent)
    : QObject(parent)
    , m_storage(storage)
    , m_session(storage.loadPixivSession()) {}

bool PixivAuthService::isSignedIn() const {
    return m_session.has_value() && !m_session->phpSessionID.trimmed().isEmpty();
}

QString PixivAuthService::displayAccountLabel() const {
    if (!m_session.has_value()) {
        return QStringLiteral("未ログイン");
    }
    if (!m_session->userName.trimmed().isEmpty()) {
        return m_session->userName.trimmed();
    }
    if (!m_session->userID.trimmed().isEmpty()) {
        return QStringLiteral("ID: %1").arg(m_session->userID.trimmed());
    }
    return QStringLiteral("ログイン済み");
}

QString PixivAuthService::stripEphemeralCloudflareCookies(const QString& cookieHeader) {
    if (cookieHeader.trimmed().isEmpty()) return {};
    static const QSet<QString> ignored = {
        QStringLiteral("__cf_bm"),
        QStringLiteral("_cfuvid"),
        QStringLiteral("cf_clearance")
    };
    QStringList kept;
    const QStringList pairs = cookieHeader.split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString& rawPair : pairs) {
        const QString pair = rawPair.trimmed();
        const int eq = pair.indexOf(QLatin1Char('='));
        if (eq <= 0) continue;
        const QString name = pair.left(eq).trimmed().toLower();
        if (!name.isEmpty() && !ignored.contains(name)) {
            kept.append(pair);
        }
    }
    return kept.join(QStringLiteral("; "));
}

QString PixivAuthService::cookieHeaderValue() const {
    if (!m_session.has_value()) return {};
    const QString cleaned = stripEphemeralCloudflareCookies(m_session->cookieHeader);
    if (!cleaned.isEmpty()) {
        return cleaned;
    }
    const QString sid = m_session->phpSessionID.trimmed();
    return sid.isEmpty() ? QString() : QStringLiteral("PHPSESSID=%1").arg(sid);
}

QString PixivAuthService::normalizePhpSessionId(const QString& rawInput) {
    QString cleaned = rawInput.trimmed();
    const int idx = cleaned.indexOf(QStringLiteral("PHPSESSID="), 0, Qt::CaseInsensitive);
    if (idx >= 0) {
        cleaned = cleaned.mid(idx + 10);
        const int semi = cleaned.indexOf(QLatin1Char(';'));
        if (semi >= 0) {
            cleaned = cleaned.left(semi);
        }
    }
    return cleaned.trimmed();
}

bool PixivAuthService::isAuthenticatedSessionId(const QString& rawValue) {
    const QString sid = normalizePhpSessionId(rawValue);
    const int underscore = sid.indexOf(QLatin1Char('_'));
    if (underscore <= 0 || underscore + 1 >= sid.size()) {
        return false;
    }
    const QString prefix = sid.left(underscore);
    for (QChar ch : prefix) {
        if (!ch.isDigit()) return false;
    }
    return true;
}

QString PixivAuthService::extractUserId(const QString& rawValue) {
    const QString sid = normalizePhpSessionId(rawValue);
    if (!isAuthenticatedSessionId(sid)) return {};
    const int underscore = sid.indexOf(QLatin1Char('_'));
    return underscore > 0 ? sid.left(underscore) : QString();
}

bool PixivAuthService::saveManualSessionId(const QString& rawInput) {
    const QString sid = normalizePhpSessionId(rawInput);
    if (sid.isEmpty()) {
        return false;
    }
    const QString userId = extractUserId(sid);
    const QString header = QStringLiteral("PHPSESSID=%1").arg(sid);
    QString userName;
    if (!userId.isEmpty()) {
        userName = fetchUserNameSync(userId, header);
    }

    PixivSession next;
    next.phpSessionID = sid;
    next.cookieHeader = header;
    next.userID = userId;
    next.userName = userName;
    next.savedAt = QDateTime::currentDateTimeUtc();

    if (!m_storage.savePixivSession(next)) {
        return false;
    }
    m_session = next;
    emit sessionChanged();
    return true;
}

bool PixivAuthService::saveFromCookies(const QList<QNetworkCookie>& cookies) {
    static const QSet<QString> ignored = {
        QStringLiteral("__cf_bm"),
        QStringLiteral("_cfuvid"),
        QStringLiteral("cf_clearance")
    };

    QStringList cookiePairs;
    QString phpSessionValue;
    for (const QNetworkCookie& cookie : cookies) {
        const QString domain = cookie.domain().toLower();
        const QString name = QString::fromUtf8(cookie.name());
        if (!domain.contains(QStringLiteral("pixiv.net")) || ignored.contains(name.toLower())) {
            continue;
        }
        const QString value = QString::fromUtf8(cookie.value());
        cookiePairs.append(QStringLiteral("%1=%2").arg(name, value));
        if (name == QStringLiteral("PHPSESSID") && isAuthenticatedSessionId(value)) {
            phpSessionValue = value;
        }
    }

    if (phpSessionValue.isEmpty()) {
        return false;
    }

    const QString header = cookiePairs.join(QStringLiteral("; "));
    const QString userId = extractUserId(phpSessionValue);
    QString userName;
    if (!userId.isEmpty()) {
        userName = fetchUserNameSync(userId, header);
    }

    PixivSession next;
    next.phpSessionID = phpSessionValue;
    next.cookieHeader = header;
    next.userID = userId;
    next.userName = userName;
    next.savedAt = QDateTime::currentDateTimeUtc();

    if (!m_storage.savePixivSession(next)) {
        return false;
    }
    m_session = next;
    emit sessionChanged();
    return true;
}

void PixivAuthService::attachWebProfile(QObject* profileObj) {
    auto* profile = qobject_cast<QQuickWebEngineProfile*>(profileObj);
    if (!profile || m_webProfile == profile) {
        return;
    }
    m_webProfile = profile;
    m_liveCookies.clear();

    if (auto* store = profile->cookieStore()) {
        connect(store, &QWebEngineCookieStore::cookieAdded, this, [this](const QNetworkCookie& cookie) {
            const QString key = QStringLiteral("%1|%2|%3")
                .arg(cookie.domain(), cookie.path(), QString::fromUtf8(cookie.name()));
            m_liveCookies.insert(key, cookie);
        });
        connect(store, &QWebEngineCookieStore::cookieRemoved, this, [this](const QNetworkCookie& cookie) {
            const QString key = QStringLiteral("%1|%2|%3")
                .arg(cookie.domain(), cookie.path(), QString::fromUtf8(cookie.name()));
            m_liveCookies.remove(key);
        });
        store->loadAllCookies();
    }
}

bool PixivAuthService::captureWebCookies() {
    if (m_liveCookies.isEmpty()) {
        return false;
    }
    return saveFromCookies(m_liveCookies.values());
}

void PixivAuthService::signOut() {
    m_session.reset();
    m_storage.clearPixivSession();
    m_liveCookies.clear();
    if (m_webProfile) {
        if (auto* store = m_webProfile->cookieStore()) {
            store->deleteAllCookies();
        }
    }
    emit webProfileClearRequested();
    emit sessionChanged();
}

QString PixivAuthService::fetchUserNameSync(const QString& userId, const QString& cookieHeader) {
    const QUrl url(QStringLiteral("https://www.pixiv.net/ajax/user/%1").arg(userId));
    const QVector<QPair<QByteArray, QByteArray>> headers = {
        {"User-Agent", "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36"},
        {"Accept", "application/json"},
        {"Referer", "https://www.pixiv.net/"},
        {"Cookie", cookieHeader.toUtf8()}
    };
    const HttpResponse resp = HttpClient::request(QStringLiteral("GET"), url, headers, {}, 10000);
    if (resp.statusCode < 200 || resp.statusCode >= 300) {
        return {};
    }
    const QJsonDocument doc = QJsonDocument::fromJson(resp.body);
    if (!doc.isObject()) return {};
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("error")).toBool(false)) return {};
    return root.value(QStringLiteral("body")).toObject().value(QStringLiteral("name")).toString().trimmed();
}

} // namespace folio

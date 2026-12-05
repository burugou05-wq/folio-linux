#pragma once

#include "core/ArtworkModels.hpp"
#include "storage/LibraryStorage.hpp"

#include <QMap>
#include <QNetworkCookie>
#include <QObject>
#include <QPointer>
#include <QString>

#include <optional>

class QQuickWebEngineProfile;

namespace folio {

class PixivAuthService : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool signedIn READ isSignedIn NOTIFY sessionChanged)
    Q_PROPERTY(QString accountLabel READ displayAccountLabel NOTIFY sessionChanged)

public:
    explicit PixivAuthService(const LibraryStorage& storage, QObject* parent = nullptr);

    bool isSignedIn() const;
    QString displayAccountLabel() const;
    QString cookieHeaderValue() const;
    std::optional<PixivSession> session() const { return m_session; }

    static bool isAuthenticatedSessionId(const QString& rawValue);
    static QString extractUserId(const QString& rawValue);
    static QString normalizePhpSessionId(const QString& rawInput);
    static QString stripEphemeralCloudflareCookies(const QString& cookieHeader);

    Q_INVOKABLE bool saveManualSessionId(const QString& rawInput);
    Q_INVOKABLE void attachWebProfile(QObject* profileObj);
    Q_INVOKABLE bool captureWebCookies();
    bool saveFromCookies(const QList<QNetworkCookie>& cookies);
    Q_INVOKABLE void signOut();

signals:
    void sessionChanged();
    void webProfileClearRequested();

private:
    const LibraryStorage& m_storage;
    std::optional<PixivSession> m_session;
    QPointer<QQuickWebEngineProfile> m_webProfile;
    QMap<QString, QNetworkCookie> m_liveCookies;

    static QString fetchUserNameSync(const QString& userId, const QString& cookieHeader);
};

} // namespace folio

#pragma once

#include "core/ArtworkModels.hpp"
#include "storage/LibraryStorage.hpp"

#include <QObject>
#include <QString>

#include <optional>

namespace folio {

enum class GoogleAuthErrorCode {
    None,
    MissingClientId,
    NotSignedIn,
    ListenerFailed,
    AuthorizationCancelledOrTimedOut,
    AuthorizationFailed,
    TokenExchangeFailed
};

struct GoogleAuthResult {
    bool ok = false;
    GoogleAuthErrorCode errorCode = GoogleAuthErrorCode::None;
    QString errorMessage;
};

class GoogleAuthService : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool signedIn READ isSignedIn NOTIFY authStateChanged)
    Q_PROPERTY(QString signedInEmail READ signedInEmail NOTIFY authStateChanged)
    Q_PROPERTY(QString signedInName READ signedInName NOTIFY authStateChanged)
    Q_PROPERTY(bool authenticating READ isAuthenticating NOTIFY authStateChanged)
    Q_PROPERTY(QString clientID READ clientID WRITE setClientID NOTIFY configChanged)
    Q_PROPERTY(QString clientSecret READ clientSecret WRITE setClientSecret NOTIFY configChanged)
    Q_PROPERTY(bool autoSyncEnabled READ autoSyncEnabled WRITE setAutoSyncEnabled NOTIFY configChanged)
    Q_PROPERTY(bool configured READ isConfigured NOTIFY configChanged)

public:
    static constexpr const char* DriveFileScope = "https://www.googleapis.com/auth/drive.file";

    explicit GoogleAuthService(const LibraryStorage& storage, QObject* parent = nullptr);

    bool isSignedIn() const { return m_tokens.has_value(); }
    bool isAuthenticating() const { return m_isAuthenticating; }
    QString signedInEmail() const { return m_tokens ? m_tokens->userEmail : QString(); }
    QString signedInName() const { return m_tokens ? m_tokens->userName : QString(); }

    GoogleSyncConfig config() const { return m_config; }
    void setConfig(const GoogleSyncConfig& cfg);

    QString clientID() const { return m_config.clientID; }
    void setClientID(const QString& id);
    QString clientSecret() const { return m_config.clientSecret; }
    void setClientSecret(const QString& secret);
    bool autoSyncEnabled() const { return m_config.autoSyncEnabled; }
    void setAutoSyncEnabled(bool enabled);
    bool isConfigured() const { return m_config.isConfigured(); }

    Q_INVOKABLE void resetToDefaultClientConfig();
    Q_INVOKABLE void signOut();

    // Blocking call intended to be run on background thread or via async wrapper
    GoogleAuthResult signInInteractive(const std::function<void(const QUrl&)>& openBrowserFn = nullptr);
    std::optional<QString> validAccessToken(QString* errorOut = nullptr, GoogleAuthErrorCode* codeOut = nullptr);

    static QString generateCodeVerifier();
    static QString codeChallengeS256(const QString& verifier);
    static QString base64UrlEncode(const QByteArray& bytes);

signals:
    void authStateChanged();
    void configChanged();

private:
    const LibraryStorage& m_storage;
    GoogleSyncConfig m_config;
    std::optional<GoogleAuthTokens> m_tokens;
    bool m_isAuthenticating = false;

    static std::optional<GoogleAuthTokens> postTokenRequest(
        const QVector<QPair<QString, QString>>& params,
        QString* errorOut);
    static bool fetchUserInfo(const QString& accessToken, QString* emailOut, QString* nameOut);
};

} // namespace folio

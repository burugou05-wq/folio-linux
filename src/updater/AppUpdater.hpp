#pragma once

#include <QObject>
#include <QString>

#include <optional>

namespace folio {

struct GitHubReleaseInfo {
    QString tagName;
    QString version;
    QString releaseUrl;
    QString packageDownloadUrl;
    QString packageFileName;
    qint64 packageSizeBytes = 0;
    QString checksumsDownloadUrl;
    QString expectedSha256;
    QString releaseNotes;

    bool operator==(const GitHubReleaseInfo& other) const = default;
};

class AppUpdater : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
    Q_PROPERTY(QString repoSlug READ repoSlug CONSTANT)
    Q_PROPERTY(QString statusKind READ statusKind NOTIFY statusChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(bool hasAvailableUpdate READ hasAvailableUpdate NOTIFY statusChanged)
    Q_PROPERTY(QString availableVersion READ availableVersion NOTIFY statusChanged)
    Q_PROPERTY(QString releaseNotes READ releaseNotes NOTIFY statusChanged)
    Q_PROPERTY(QString releaseUrl READ releaseUrl NOTIFY statusChanged)
    Q_PROPERTY(qint64 packageSizeBytes READ packageSizeBytes NOTIFY statusChanged)
    Q_PROPERTY(double downloadProgress READ downloadProgress NOTIFY statusChanged)
    Q_PROPERTY(bool isPackageManaged READ isPackageManaged CONSTANT)
    Q_PROPERTY(QString pacmanUpdateCommand READ pacmanUpdateCommand CONSTANT)
    Q_PROPERTY(QString yayUpdateCommand READ yayUpdateCommand CONSTANT)
    Q_PROPERTY(bool updateDialogRequested READ updateDialogRequested WRITE setUpdateDialogRequested NOTIFY dialogRequestedChanged)

public:
    explicit AppUpdater(QString currentVersion = {}, QObject* parent = nullptr);

    QString currentVersion() const { return m_currentVersion; }
    QString repoSlug() const;
    QString statusKind() const { return m_statusKind; }
    QString statusMessage() const { return m_statusMessage; }
    bool hasAvailableUpdate() const { return m_availableRelease.has_value(); }
    QString availableVersion() const { return m_availableRelease ? m_availableRelease->version : QString(); }
    QString releaseNotes() const { return m_availableRelease ? m_availableRelease->releaseNotes : QString(); }
    QString releaseUrl() const { return m_availableRelease ? m_availableRelease->releaseUrl : QString(); }
    qint64 packageSizeBytes() const { return m_availableRelease ? m_availableRelease->packageSizeBytes : 0; }
    double downloadProgress() const { return m_downloadProgress; }
    bool isPackageManaged() const;
    QString pacmanUpdateCommand() const { return QStringLiteral("sudo pacman -Syu folio-linux"); }
    QString yayUpdateCommand() const { return pacmanUpdateCommand(); }

    bool updateDialogRequested() const { return m_updateDialogRequested; }
    void setUpdateDialogRequested(bool v);

    Q_INVOKABLE void performLaunchCheckIfNeeded();
    Q_INVOKABLE void checkForUpdates(bool userInitiated = true);
    Q_INVOKABLE void installPortableUpdate();

    static std::optional<GitHubReleaseInfo> parseLatestReleaseJson(const QByteArray& data, const QString& arch = {});
    static QString parseSha256ForFile(const QString& text, const QString& fileName);
    static bool isVersionNewer(const QString& candidate, const QString& current);

signals:
    void statusChanged();
    void dialogRequestedChanged();

private:
    QString m_currentVersion;
    QString m_statusKind = QStringLiteral("idle");
    QString m_statusMessage;
    std::optional<GitHubReleaseInfo> m_availableRelease;
    double m_downloadProgress = 0.0;
    bool m_hasPerformedLaunchCheck = false;
    bool m_updateDialogRequested = false;
};

} // namespace folio

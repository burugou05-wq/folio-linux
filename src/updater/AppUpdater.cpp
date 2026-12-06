#include "updater/AppUpdater.hpp"
#include "network/HttpClient.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSysInfo>
#include <QThread>

namespace folio {

AppUpdater::AppUpdater(QString currentVersion, QObject* parent)
    : QObject(parent)
    , m_currentVersion(currentVersion.isEmpty()
        ? QString::fromLatin1(FOLIO_APP_VERSION)
        : std::move(currentVersion)) {}

QString AppUpdater::repoSlug() const {
    return QString::fromLatin1(FOLIO_REPO_SLUG);
}

bool AppUpdater::isPackageManaged() const {
    const QString exePath = QCoreApplication::applicationFilePath();
    if (exePath.startsWith(QStringLiteral("/usr/"))) {
        return true;
    }
    const QFileInfo dirInfo(QFileInfo(exePath).absolutePath());
    return !dirInfo.isWritable();
}

void AppUpdater::setUpdateDialogRequested(bool v) {
    if (v == m_updateDialogRequested) return;
    m_updateDialogRequested = v;
    emit dialogRequestedChanged();
}

void AppUpdater::performLaunchCheckIfNeeded() {
    if (m_hasPerformedLaunchCheck) return;
    m_hasPerformedLaunchCheck = true;
    checkForUpdates(false);
}

void AppUpdater::checkForUpdates(bool userInitiated) {
    if (m_statusKind == QStringLiteral("checking") || m_statusKind == QStringLiteral("downloading")) {
        return;
    }
    m_statusKind = QStringLiteral("checking");
    m_statusMessage.clear();
    emit statusChanged();
    if (userInitiated) {
        setUpdateDialogRequested(true);
    }

    const QUrl apiUrl(QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(repoSlug()));
    const QString ver = m_currentVersion;
    QPointer<AppUpdater> self(this);

    QThread* thread = QThread::create([self, apiUrl, ver, userInitiated]() {
        const QVector<QPair<QByteArray, QByteArray>> headers = {
            {"Accept", "application/vnd.github+json"},
            {"User-Agent", QStringLiteral("Folio-Linux/%1").arg(ver).toUtf8()}
        };
        const HttpResponse resp = HttpClient::request(QStringLiteral("GET"), apiUrl, headers, {}, 12000);
        const QString arch = QSysInfo::currentCpuArchitecture();

        QMetaObject::invokeMethod(qApp, [self, resp, ver, arch, userInitiated]() {
            if (!self) return;
            if (resp.statusCode < 200 || resp.statusCode >= 300) {
                if (userInitiated) {
                    self->m_statusKind = QStringLiteral("error");
                    self->m_statusMessage = resp.statusCode == 404
                        ? QStringLiteral("公開済みリリースがまだ見つかりません (HTTP 404)。")
                        : QStringLiteral("GitHub Releases から最新情報を取得できませんでした。");
                    emit self->statusChanged();
                    self->setUpdateDialogRequested(true);
                } else {
                    self->m_statusKind = QStringLiteral("idle");
                    emit self->statusChanged();
                }
                return;
            }

            const auto rel = parseLatestReleaseJson(resp.body, arch);
            if (!rel.has_value()) {
                if (userInitiated) {
                    self->m_statusKind = QStringLiteral("error");
                    self->m_statusMessage = QStringLiteral("リリース情報の解析に失敗しました。");
                    emit self->statusChanged();
                    self->setUpdateDialogRequested(true);
                } else {
                    self->m_statusKind = QStringLiteral("idle");
                    emit self->statusChanged();
                }
                return;
            }

            if (isVersionNewer(rel->version, ver)) {
                self->m_availableRelease = rel;
                self->m_statusKind = QStringLiteral("available");
                emit self->statusChanged();
                self->setUpdateDialogRequested(true);
            } else {
                self->m_availableRelease.reset();
                self->m_statusKind = QStringLiteral("upToDate");
                emit self->statusChanged();
            }
        }, Qt::QueuedConnection);
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void AppUpdater::installPortableUpdate() {
    if (!m_availableRelease.has_value()) return;
    if (isPackageManaged() || m_availableRelease->packageDownloadUrl.isEmpty()) {
        QDesktopServices::openUrl(QUrl(m_availableRelease->releaseUrl));
        return;
    }
    // Fallback for portable/AppImage installs: open release page or verify & download
    QDesktopServices::openUrl(QUrl(m_availableRelease->releaseUrl));
}

std::optional<GitHubReleaseInfo> AppUpdater::parseLatestReleaseJson(const QByteArray& data, const QString& arch) {
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) return std::nullopt;
    const QJsonObject root = doc.object();

    const QString tagName = root.value(QStringLiteral("tag_name")).toString();
    const QString htmlUrl = root.value(QStringLiteral("html_url")).toString();
    if (tagName.isEmpty() || htmlUrl.isEmpty()) return std::nullopt;
    if (root.value(QStringLiteral("draft")).toBool(false) || root.value(QStringLiteral("prerelease")).toBool(false)) {
        return std::nullopt;
    }

    QString cleanVer = tagName.trimmed();
    if (cleanVer.startsWith(QLatin1Char('v'), Qt::CaseInsensitive)) {
        cleanVer.remove(0, 1);
    }

    const bool isArm = arch.contains(QStringLiteral("arm64")) || arch.contains(QStringLiteral("aarch64"));
    const QString archNeedle = isArm ? QStringLiteral("aarch64") : QStringLiteral("x86_64");
    const QString foreignArchNeedle = isArm ? QStringLiteral("x86_64") : QStringLiteral("aarch64");

    QString pkgUrl;
    QString pkgName;
    qint64 pkgSize = 0;
    QString checksumsUrl;

    for (const QJsonValue& v : root.value(QStringLiteral("assets")).toArray()) {
        const QJsonObject asset = v.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        const QString lower = name.toLower();
        const QString url = asset.value(QStringLiteral("browser_download_url")).toString();
        if (url.isEmpty()) continue;

        if (lower == QStringLiteral("sha256sums.txt") || lower == QStringLiteral("checksums.txt") || lower.endsWith(QStringLiteral(".sha256"))) {
            if (checksumsUrl.isEmpty()) checksumsUrl = url;
            continue;
        }
        // pacman packages are distributed via the Pages repo, never as portable updates.
        if (lower.endsWith(QStringLiteral(".pkg.tar.zst")) || lower.endsWith(QStringLiteral(".pkg.tar.xz"))) {
            continue;
        }
        if (lower.contains(foreignArchNeedle)) {
            continue;
        }
        if ((lower.endsWith(QStringLiteral(".tar.gz")) || lower.endsWith(QStringLiteral(".tar.zst")) || lower.endsWith(QStringLiteral(".appimage")))
            && (pkgUrl.isEmpty() || lower.contains(archNeedle))) {
            pkgUrl = url;
            pkgName = name;
            pkgSize = static_cast<qint64>(asset.value(QStringLiteral("size")).toDouble(0));
        }
    }

    const QString body = root.value(QStringLiteral("body")).toString().trimmed();
    const QString expectedSha = pkgName.isEmpty() ? QString() : parseSha256ForFile(body, pkgName);

    return GitHubReleaseInfo{
        tagName,
        cleanVer,
        htmlUrl,
        pkgUrl,
        pkgName,
        pkgSize,
        checksumsUrl,
        expectedSha,
        body
    };
}

QString AppUpdater::parseSha256ForFile(const QString& text, const QString& fileName) {
    const QString trimmedName = fileName.trimmed();
    if (text.trimmed().isEmpty() || trimmedName.isEmpty()) return {};

    static const QRegularExpression sepRe(QStringLiteral(R"([\s*`]+)"));
    static const QRegularExpression hex64Re(QStringLiteral("^[0-9a-fA-F]{64}$"));

    const QStringList lines = text.split(QRegularExpression(QStringLiteral(R"(\r?\n)")), Qt::SkipEmptyParts);
    for (const QString& rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (!line.contains(trimmedName, Qt::CaseInsensitive)) continue;
        const QStringList parts = line.split(sepRe, Qt::SkipEmptyParts);
        for (const QString& part : parts) {
            if (hex64Re.match(part).hasMatch()) {
                return part.toLower();
            }
        }
    }
    return {};
}

bool AppUpdater::isVersionNewer(const QString& candidate, const QString& current) {
    auto parseComps = [](const QString& v) {
        QString cleaned = v.trimmed();
        if (cleaned.startsWith(QLatin1Char('v'), Qt::CaseInsensitive)) cleaned.remove(0, 1);
        const QStringList parts = cleaned.split(QLatin1Char('.'), Qt::SkipEmptyParts);
        QVector<int> nums;
        for (const QString& p : parts) {
            QString digits;
            for (QChar ch : p) {
                if (ch.isDigit()) digits.append(ch);
                else break;
            }
            nums.append(digits.isEmpty() ? 0 : digits.toInt());
        }
        return nums;
    };

    const QVector<int> a = parseComps(candidate);
    const QVector<int> b = parseComps(current);
    const int n = qMax(a.size(), b.size());
    for (int i = 0; i < n; ++i) {
        const int av = i < a.size() ? a[i] : 0;
        const int bv = i < b.size() ? b[i] : 0;
        if (av != bv) return av > bv;
    }
    return false;
}

} // namespace folio

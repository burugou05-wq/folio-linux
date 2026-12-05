#pragma once

#include "core/ArtworkModels.hpp"

#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>

#include <atomic>
#include <optional>

namespace folio {

enum class XLinkKindType {
    Post,
    DirectMedia,
    PixivArtwork,
    PixivDirectMedia
};

struct XLinkKind {
    XLinkKindType type = XLinkKindType::Post;
    QString screenName;
    QString statusId;
    QString illustId;
    QString canonicalUrl;
    QUrl directUrl;

    bool operator==(const XLinkKind& other) const = default;
};

struct XDownloadResult {
    QStringList imagePaths;
    QString suggestedTitle;
    QString suggestedArtist;
    std::optional<WorkKind> suggestedWorkKind;
    std::optional<ArtworkMediaKind> suggestedMediaKind;
    QStringList suggestedTags;
    std::optional<SourceLink> sourceLink;
    QString note;
    QString stagingDirectory;
};

struct ResolvedXPost {
    QVector<QUrl> mediaUrls;
    QString artist;
    QString suggestedTitle;
    QString canonicalUrl;
    QString note;
};

struct ResolvedPixivIllust {
    QVector<QVector<QUrl>> pageUrlCandidates;
    QString artist;
    QString suggestedTitle;
    std::optional<WorkKind> suggestedWorkKind;
    ArtworkMediaKind suggestedMediaKind = ArtworkMediaKind::Illustration;
    QStringList suggestedTags;
    QString canonicalUrl;
    QString note;
    int pageCount = 1;
    bool isRestricted = false;
};

enum class XDownloadErrorCode {
    None,
    EmptyInput,
    UnsupportedUrl,
    PostNotFoundOrRestricted,
    PixivRestrictedOrLoginRequired,
    PixivRestrictedWithAccountSettings,
    PixivFetchFailed,
    NoImagesInPost,
    DownloadFailed,
    Cancelled
};

struct XDownloadOutcome {
    bool ok = false;
    XDownloadErrorCode errorCode = XDownloadErrorCode::None;
    QString errorMessage;
    std::optional<XDownloadResult> result;
};

class XMediaDownloader {
public:
    static QVector<QUrl> extractUrls(const QString& text);
    static std::optional<XLinkKind> classify(const QUrl& url);
    static bool containsSupportedUrl(const QString& text);
    static QVector<QUrl> preferredOriginalMediaCandidates(const QUrl& url);

    static std::optional<ResolvedXPost> parseFxTwitterJson(
        const QByteArray& data,
        const QString& fallbackUrl,
        const QString& statusId);

    static std::optional<ResolvedXPost> parseVxTwitterJson(
        const QByteArray& data,
        const QString& fallbackUrl,
        const QString& statusId);

    static std::optional<ResolvedPixivIllust> parsePixivIllustJson(
        const QByteArray& data,
        const QString& illustId,
        const QString& canonicalUrl);

    static QVector<QVector<QUrl>> parsePixivPagesJson(const QByteArray& data);

    static QString stripHtmlTags(const QString& html);
    static QString detectImageExtension(const QByteArray& data, const QString& contentType, const QUrl& url);

    XDownloadOutcome download(
        const QString& input,
        const QString& pixivCookieHeader = {},
        std::atomic<bool>* cancelFlag = nullptr) const;

private:
    static QString formatArtistHandle(const QString& screenName, const QString& fallbackName);
    static QString buildSuggestedTitle(const QString& rawText, const QString& fallback);
    static QString extractPixivErrorMessage(const QByteArray& data);
};

} // namespace folio

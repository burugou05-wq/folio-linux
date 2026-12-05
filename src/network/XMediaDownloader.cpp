#include "network/XMediaDownloader.hpp"
#include "network/HttpClient.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrlQuery>

namespace folio {

namespace {

constexpr const char* kPixivUserAgent =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36";
constexpr const char* kFolioUserAgent = "Folio-Linux/1.0.0";

QString leadingDigits(const QString& raw) {
    QString out;
    for (QChar ch : raw) {
        if (ch.isDigit()) {
            out.append(ch);
        } else {
            break;
        }
    }
    return out;
}

} // namespace

QVector<QUrl> XMediaDownloader::extractUrls(const QString& text) {
    QVector<QUrl> detected;
    static const QRegularExpression urlRe(QStringLiteral(R"re(https?://[^\s,<>()"'\]]+)re"),
                                          QRegularExpression::CaseInsensitiveOption);
    auto it = urlRe.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        const QUrl u = QUrl::fromUserInput(m.captured(0));
        if (u.isValid() && !u.host().isEmpty()) {
            detected.append(u);
        }
    }
    if (!detected.isEmpty()) {
        return detected;
    }

    static const QRegularExpression sepRe(QStringLiteral(R"([\s,]+)"));
    const QStringList parts = text.split(sepRe, Qt::SkipEmptyParts);
    for (const QString& raw : parts) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty()) continue;
        const QString normalized = trimmed.contains(QStringLiteral("://"))
            ? trimmed
            : QStringLiteral("https://") + trimmed;
        const QUrl u = QUrl::fromUserInput(normalized);
        if (u.isValid() && !u.host().isEmpty()) {
            detected.append(u);
        }
    }
    return detected;
}

std::optional<XLinkKind> XMediaDownloader::classify(const QUrl& url) {
    const QString host = url.host().toLower();
    if (host.isEmpty()) return std::nullopt;
    const QString cleanHost = host.startsWith(QStringLiteral("www.")) ? host.mid(4) : host;

    if (cleanHost == QStringLiteral("pbs.twimg.com") || cleanHost.endsWith(QStringLiteral(".twimg.com"))) {
        const QString p = url.path();
        if (p.contains(QStringLiteral("/media/")) || p.contains(QStringLiteral("/ext_tw_video_thumb/"))) {
            XLinkKind k;
            k.type = XLinkKindType::DirectMedia;
            k.directUrl = url;
            return k;
        }
        return std::nullopt;
    }

    if (cleanHost == QStringLiteral("i.pximg.net") || cleanHost.endsWith(QStringLiteral(".pximg.net"))) {
        XLinkKind k;
        k.type = XLinkKindType::PixivDirectMedia;
        k.directUrl = url;
        return k;
    }

    if (cleanHost == QStringLiteral("pixiv.net") || cleanHost == QStringLiteral("touch.pixiv.net")) {
        const QStringList segments = url.path().split(QLatin1Char('/'), Qt::SkipEmptyParts);
        const int artIdx = segments.indexOf(QStringLiteral("artworks"));
        if (artIdx >= 0 && artIdx + 1 < segments.size()) {
            const QString id = leadingDigits(segments.at(artIdx + 1));
            if (!id.isEmpty()) {
                XLinkKind k;
                k.type = XLinkKindType::PixivArtwork;
                k.illustId = id;
                k.canonicalUrl = QStringLiteral("https://www.pixiv.net/artworks/%1").arg(id);
                return k;
            }
        }
        if (segments.size() >= 2 && segments.first() == QStringLiteral("i")) {
            const QString id = leadingDigits(segments.at(1));
            if (!id.isEmpty()) {
                XLinkKind k;
                k.type = XLinkKindType::PixivArtwork;
                k.illustId = id;
                k.canonicalUrl = QStringLiteral("https://www.pixiv.net/artworks/%1").arg(id);
                return k;
            }
        }
        if (url.path().contains(QStringLiteral("member_illust.php"))) {
            const QUrlQuery q(url);
            const QString id = leadingDigits(q.queryItemValue(QStringLiteral("illust_id")));
            if (!id.isEmpty()) {
                XLinkKind k;
                k.type = XLinkKindType::PixivArtwork;
                k.illustId = id;
                k.canonicalUrl = QStringLiteral("https://www.pixiv.net/artworks/%1").arg(id);
                return k;
            }
        }
        return std::nullopt;
    }

    static const QStringList supportedHosts = {
        QStringLiteral("x.com"),
        QStringLiteral("twitter.com"),
        QStringLiteral("mobile.twitter.com"),
        QStringLiteral("mobile.x.com"),
        QStringLiteral("fxtwitter.com"),
        QStringLiteral("vxtwitter.com"),
        QStringLiteral("fixupx.com"),
        QStringLiteral("fixvx.com")
    };
    if (!supportedHosts.contains(cleanHost)) {
        return std::nullopt;
    }

    const QStringList segments = url.path().split(QLatin1Char('/'), Qt::SkipEmptyParts);
    const int statusIdx = segments.indexOf(QStringLiteral("status"));
    if (statusIdx >= 0 && statusIdx + 1 < segments.size()) {
        const QString statusId = leadingDigits(segments.at(statusIdx + 1));
        if (statusId.isEmpty()) return std::nullopt;

        QString screenName;
        if (statusIdx >= 1 && segments.at(statusIdx - 1) != QStringLiteral("web")) {
            screenName = segments.at(statusIdx - 1);
        }
        const QString canonicalUser = screenName.isEmpty() ? QStringLiteral("i") : screenName;

        XLinkKind k;
        k.type = XLinkKindType::Post;
        k.screenName = screenName;
        k.statusId = statusId;
        k.canonicalUrl = QStringLiteral("https://x.com/%1/status/%2").arg(canonicalUser, statusId);
        return k;
    }

    return std::nullopt;
}

bool XMediaDownloader::containsSupportedUrl(const QString& text) {
    const auto urls = extractUrls(text);
    for (const QUrl& u : urls) {
        if (classify(u).has_value()) {
            return true;
        }
    }
    return false;
}

QVector<QUrl> XMediaDownloader::preferredOriginalMediaCandidates(const QUrl& url) {
    QVector<QUrl> candidates;
    QUrl baseUrl = url;
    static const QRegularExpression colonSuffixRe(QStringLiteral(":[a-zA-Z]+$"));
    const QString path = url.path();
    const auto m = colonSuffixRe.match(path);
    if (m.hasMatch()) {
        QUrl stripped = url;
        stripped.setPath(path.left(m.capturedStart()));
        baseUrl = stripped;
    }

    auto buildWithName = [&baseUrl](const QString& val) {
        QUrl copy = baseUrl;
        QUrlQuery q(copy);
        q.removeAllQueryItems(QStringLiteral("name"));
        q.addQueryItem(QStringLiteral("name"), val);
        copy.setQuery(q);
        return copy;
    };

    candidates.append(buildWithName(QStringLiteral("orig")));
    candidates.append(buildWithName(QStringLiteral("large")));
    if (!candidates.contains(url)) {
        candidates.append(url);
    }
    return candidates;
}

QString XMediaDownloader::formatArtistHandle(const QString& screenName, const QString& fallbackName) {
    QString cleaned = screenName.trimmed();
    while (cleaned.startsWith(QLatin1Char('@'))) {
        cleaned.remove(0, 1);
    }
    cleaned = cleaned.trimmed();
    if (!cleaned.isEmpty()) {
        return QStringLiteral("@") + cleaned;
    }
    return fallbackName.trimmed();
}

QString XMediaDownloader::buildSuggestedTitle(const QString& rawText, const QString& fallback) {
    static const QRegularExpression tcoRe(QStringLiteral(R"(https?://t\.co/\S+)"));
    QString stripped = rawText;
    stripped.remove(tcoRe);
    stripped = stripped.trimmed();

    const QStringList lines = stripped.split(QRegularExpression(QStringLiteral(R"(\r?\n)")), Qt::SkipEmptyParts);
    QString firstLine;
    for (const QString& line : lines) {
        const QString t = line.trimmed();
        if (!t.isEmpty()) {
            firstLine = t;
            break;
        }
    }
    if (firstLine.isEmpty()) {
        return fallback;
    }
    if (firstLine.size() > 48) {
        return firstLine.left(48);
    }
    return firstLine;
}

std::optional<ResolvedXPost> XMediaDownloader::parseFxTwitterJson(
    const QByteArray& data,
    const QString& fallbackUrl,
    const QString& statusId) {
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) return std::nullopt;
    const QJsonObject root = doc.object();
    if (!root.value(QStringLiteral("tweet")).isObject()) return std::nullopt;
    const QJsonObject tweet = root.value(QStringLiteral("tweet")).toObject();

    const QJsonObject author = tweet.value(QStringLiteral("author")).toObject();
    const QString authorName = author.value(QStringLiteral("name")).toString().trimmed();
    const QString screenName = author.value(QStringLiteral("screen_name")).toString().trimmed();
    const QString artist = formatArtistHandle(screenName, authorName);

    const QString rawText = tweet.value(QStringLiteral("text")).toString();
    const QString canonical = tweet.value(QStringLiteral("url")).toString().isEmpty()
        ? fallbackUrl
        : tweet.value(QStringLiteral("url")).toString();

    QVector<QUrl> mediaUrls;
    const QJsonObject media = tweet.value(QStringLiteral("media")).toObject();
    for (const QJsonValue& v : media.value(QStringLiteral("photos")).toArray()) {
        const QString urlStr = v.toObject().value(QStringLiteral("url")).toString();
        const QUrl u(urlStr);
        if (u.isValid() && !urlStr.isEmpty()) {
            mediaUrls.append(u);
        }
    }
    if (mediaUrls.isEmpty()) {
        for (const QJsonValue& v : media.value(QStringLiteral("all")).toArray()) {
            const QJsonObject item = v.toObject();
            const QString type = item.value(QStringLiteral("type")).toString().toLower();
            if (type == QStringLiteral("photo") || type == QStringLiteral("image")) {
                const QString urlStr = item.value(QStringLiteral("url")).toString();
                const QUrl u(urlStr);
                if (u.isValid() && !urlStr.isEmpty()) {
                    mediaUrls.append(u);
                }
            }
        }
    }

    ResolvedXPost post;
    post.mediaUrls = mediaUrls;
    post.artist = artist;
    post.suggestedTitle = buildSuggestedTitle(rawText, QStringLiteral("X_%1").arg(statusId));
    post.canonicalUrl = canonical;
    post.note = rawText.trimmed();
    return post;
}

std::optional<ResolvedXPost> XMediaDownloader::parseVxTwitterJson(
    const QByteArray& data,
    const QString& fallbackUrl,
    const QString& statusId) {
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) return std::nullopt;
    const QJsonObject root = doc.object();
    if (!root.contains(QStringLiteral("tweetID")) || root.value(QStringLiteral("tweetID")).isNull()) {
        return std::nullopt;
    }

    const QString userName = root.value(QStringLiteral("user_name")).toString().trimmed();
    const QString screenName = root.value(QStringLiteral("user_screen_name")).toString().trimmed();
    const QString artist = formatArtistHandle(screenName, userName);

    const QString rawText = root.value(QStringLiteral("text")).toString();
    QString tweetUrl = root.value(QStringLiteral("tweetURL")).toString();
    if (tweetUrl.isEmpty()) {
        tweetUrl = fallbackUrl;
    } else {
        tweetUrl.replace(QStringLiteral("https://twitter.com/"), QStringLiteral("https://x.com/"));
    }

    QVector<QUrl> mediaUrls;
    for (const QJsonValue& v : root.value(QStringLiteral("media_extended")).toArray()) {
        const QJsonObject item = v.toObject();
        const QString type = item.value(QStringLiteral("type")).toString().toLower();
        if (type == QStringLiteral("image") || type == QStringLiteral("photo")) {
            const QString urlStr = item.value(QStringLiteral("url")).toString();
            const QUrl u(urlStr);
            if (u.isValid() && !urlStr.isEmpty()) {
                mediaUrls.append(u);
            }
        }
    }
    if (mediaUrls.isEmpty()) {
        for (const QJsonValue& v : root.value(QStringLiteral("mediaURLs")).toArray()) {
            const QString urlStr = v.toString();
            const QUrl u(urlStr);
            if (u.isValid() && !urlStr.isEmpty() && !u.path().toLower().endsWith(QStringLiteral(".mp4"))) {
                mediaUrls.append(u);
            }
        }
    }

    ResolvedXPost post;
    post.mediaUrls = mediaUrls;
    post.artist = artist;
    post.suggestedTitle = buildSuggestedTitle(rawText, QStringLiteral("X_%1").arg(statusId));
    post.canonicalUrl = tweetUrl;
    post.note = rawText.trimmed();
    return post;
}

QString XMediaDownloader::extractPixivErrorMessage(const QByteArray& data) {
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) return {};
    const QJsonObject root = doc.object();
    if (!root.value(QStringLiteral("error")).toBool(false)) {
        return {};
    }
    const QString msg = root.value(QStringLiteral("message")).toString().trimmed();
    return msg.isEmpty() ? QStringLiteral("非公開・削除済み、またはアクセス制限されています") : msg;
}

std::optional<ResolvedPixivIllust> XMediaDownloader::parsePixivIllustJson(
    const QByteArray& data,
    const QString& illustId,
    const QString& canonicalUrl) {
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) return std::nullopt;
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("error")).toBool(false)) return std::nullopt;
    if (!root.value(QStringLiteral("body")).isObject()) return std::nullopt;
    const QJsonObject body = root.value(QStringLiteral("body")).toObject();

    const int illustType = body.value(QStringLiteral("illustType")).toInt(0);
    QString rawTitle = body.value(QStringLiteral("title")).toString().trimmed();
    if (rawTitle.isEmpty()) {
        rawTitle = body.value(QStringLiteral("illustTitle")).toString().trimmed();
    }
    const QString userName = body.value(QStringLiteral("userName")).toString().trimmed();
    const QString rawDesc = body.value(QStringLiteral("description")).toString();
    const int pageCount = body.value(QStringLiteral("pageCount")).toInt(1);

    QVector<QUrl> candidateUrls;
    const QJsonObject urlsObj = body.value(QStringLiteral("urls")).toObject();
    if (const QString orig = urlsObj.value(QStringLiteral("original")).toString(); !orig.isEmpty()) {
        const QUrl u(orig);
        if (u.isValid()) candidateUrls.append(u);
    }
    if (const QString reg = urlsObj.value(QStringLiteral("regular")).toString(); !reg.isEmpty()) {
        const QUrl u(reg);
        if (u.isValid() && !candidateUrls.contains(u)) candidateUrls.append(u);
    }

    const bool isRestricted = candidateUrls.isEmpty();

    QStringList rawTags;
    const QJsonObject tagsContainer = body.value(QStringLiteral("tags")).toObject();
    for (const QJsonValue& v : tagsContainer.value(QStringLiteral("tags")).toArray()) {
        const QString tag = v.toObject().value(QStringLiteral("tag")).toString().trimmed();
        if (!tag.isEmpty()) {
            rawTags.append(tag);
        }
    }

    bool isOriginal = false;
    bool isMangaTag = false;
    QStringList filteredTags;
    for (const QString& tag : rawTags) {
        const QString lower = tag.toLower();
        if (tag == QStringLiteral("オリジナル") || lower == QStringLiteral("original")) {
            isOriginal = true;
            continue;
        }
        if (tag == QStringLiteral("漫画") || tag == QStringLiteral("マンガ") || lower == QStringLiteral("manga")) {
            isMangaTag = true;
        }
        if (Artwork::isReservedMediaTag(tag) || lower == QStringLiteral("r-18") || lower == QStringLiteral("r-18g")) {
            continue;
        }
        if (filteredTags.size() < 8) {
            filteredTags.append(tag);
        }
    }

    const bool isManga = (illustType == 1) || (pageCount > 1) || isMangaTag;

    ResolvedPixivIllust res;
    if (!candidateUrls.isEmpty()) {
        res.pageUrlCandidates.append(candidateUrls);
    }
    res.artist = userName;
    res.suggestedTitle = rawTitle.isEmpty() ? QStringLiteral("pixiv_%1").arg(illustId) : rawTitle;
    if (isOriginal) {
        res.suggestedWorkKind = WorkKind::Original;
    }
    res.suggestedMediaKind = isManga ? ArtworkMediaKind::Manga : ArtworkMediaKind::Illustration;
    res.suggestedTags = filteredTags;
    res.canonicalUrl = canonicalUrl;
    res.note = stripHtmlTags(rawDesc);
    res.pageCount = pageCount;
    res.isRestricted = isRestricted;
    return res;
}

QVector<QVector<QUrl>> XMediaDownloader::parsePixivPagesJson(const QByteArray& data) {
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) return {};
    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("error")).toBool(false)) return {};
    const QJsonArray pages = root.value(QStringLiteral("body")).toArray();

    QVector<QVector<QUrl>> result;
    for (const QJsonValue& v : pages) {
        const QJsonObject urls = v.toObject().value(QStringLiteral("urls")).toObject();
        QVector<QUrl> candidates;
        if (const QString orig = urls.value(QStringLiteral("original")).toString(); !orig.isEmpty()) {
            const QUrl u(orig);
            if (u.isValid()) candidates.append(u);
        }
        if (const QString reg = urls.value(QStringLiteral("regular")).toString(); !reg.isEmpty()) {
            const QUrl u(reg);
            if (u.isValid() && !candidates.contains(u)) candidates.append(u);
        }
        if (!candidates.isEmpty()) {
            result.append(candidates);
        }
    }
    return result;
}

QString XMediaDownloader::stripHtmlTags(const QString& html) {
    if (html.isEmpty()) return {};
    static const QRegularExpression brRe(QStringLiteral(R"(<br\s*/?>)"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tagRe(QStringLiteral("<[^>]+>"));
    QString out = html;
    out.replace(brRe, QStringLiteral("\n"));
    out.remove(tagRe);
    out.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    out.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    out.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    out.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    out.replace(QStringLiteral("&#039;"), QStringLiteral("'"));
    out.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
    return out.trimmed();
}

QString XMediaDownloader::detectImageExtension(
    const QByteArray& data,
    const QString& contentType,
    const QUrl& url) {
    if (data.size() >= 8 && data.startsWith("\x89PNG\r\n\x1a\n")) {
        return QStringLiteral("png");
    }
    if (data.size() >= 3 && static_cast<unsigned char>(data[0]) == 0xFF
        && static_cast<unsigned char>(data[1]) == 0xD8
        && static_cast<unsigned char>(data[2]) == 0xFF) {
        return QStringLiteral("jpg");
    }
    if (data.size() >= 12 && data.startsWith("RIFF") && data.mid(8, 4) == "WEBP") {
        return QStringLiteral("webp");
    }
    if (data.size() >= 6 && (data.startsWith("GIF87a") || data.startsWith("GIF89a"))) {
        return QStringLiteral("gif");
    }
    if (data.size() >= 12 && data.mid(4, 4) == "ftyp") {
        const QByteArray brand = data.mid(8, 4);
        if (brand == "avif" || brand == "avis") return QStringLiteral("avif");
        if (brand == "heic" || brand == "heix" || brand == "mif1" || brand == "msf1") return QStringLiteral("heic");
    }
    if (data.size() >= 4 && (data.startsWith("II*\0") || data.startsWith("MM\0*"))) {
        return QStringLiteral("tiff");
    }
    if (data.size() >= 2 && data.startsWith("BM")) {
        return QStringLiteral("bmp");
    }

    const QString mime = contentType.section(QLatin1Char(';'), 0, 0).trimmed().toLower();
    if (mime == QStringLiteral("image/png")) return QStringLiteral("png");
    if (mime == QStringLiteral("image/jpeg")) return QStringLiteral("jpg");
    if (mime == QStringLiteral("image/webp")) return QStringLiteral("webp");
    if (mime == QStringLiteral("image/gif")) return QStringLiteral("gif");
    if (mime == QStringLiteral("image/avif")) return QStringLiteral("avif");
    if (mime == QStringLiteral("image/heic")) return QStringLiteral("heic");
    if (mime == QStringLiteral("image/heif")) return QStringLiteral("heif");

    const QUrlQuery q(url);
    const QString format = q.queryItemValue(QStringLiteral("format")).toLower();
    if (QStringList{QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), QStringLiteral("webp"), QStringLiteral("gif")}.contains(format)) {
        return format;
    }
    const QString ext = QFileInfo(url.path()).suffix().toLower();
    if (QStringList{QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), QStringLiteral("webp"), QStringLiteral("gif")}.contains(ext)) {
        return ext;
    }
    return {};
}

XDownloadOutcome XMediaDownloader::download(
    const QString& input,
    const QString& pixivCookieHeader,
    std::atomic<bool>* cancelFlag) const {
    auto fail = [](XDownloadErrorCode code, const QString& msg) -> XDownloadOutcome {
        XDownloadOutcome o;
        o.ok = false;
        o.errorCode = code;
        o.errorMessage = msg;
        return o;
    };

    const QVector<QUrl> urls = extractUrls(input);
    if (urls.isEmpty()) {
        return fail(XDownloadErrorCode::EmptyInput, QStringLiteral("X または pixiv の投稿 URL・画像 URL を入力してください。"));
    }

    QVector<XLinkKind> classified;
    for (const QUrl& u : urls) {
        if (auto k = classify(u)) {
            classified.append(*k);
        }
    }
    if (classified.isEmpty()) {
        return fail(XDownloadErrorCode::UnsupportedUrl,
                    QStringLiteral("対応していない URL です。x.com / twitter.com / pixiv.net の作品リンク、または pbs.twimg.com / i.pximg.net の画像リンクを入力してください。"));
    }

    const QString tempRoot = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString stagingDir = QDir(tempRoot).filePath(QStringLiteral("FolioXImport-%1").arg(FolioUuid::create()));
    if (!QDir().mkpath(stagingDir)) {
        return fail(XDownloadErrorCode::DownloadFailed, QStringLiteral("一時フォルダの作成に失敗しました。"));
    }

    auto cleanupAndFail = [&](XDownloadErrorCode code, const QString& msg) -> XDownloadOutcome {
        QDir(stagingDir).removeRecursively();
        return fail(code, msg);
    };

    auto downloadImageCandidates = [&](
        const QVector<QUrl>& candidates,
        int index,
        const QString& referer,
        const QString& cookieHeader,
        const QString& prefix,
        QString* outError) -> QString {
        QString lastErr = QStringLiteral("HTTPエラー");
        for (const QUrl& candidate : candidates) {
            if (cancelFlag && cancelFlag->load()) {
                lastErr = QStringLiteral("キャンセルされました");
                break;
            }
            QVector<QPair<QByteArray, QByteArray>> headers;
            headers.append({"User-Agent", referer.isEmpty() ? QByteArray(kFolioUserAgent) : QByteArray(kPixivUserAgent)});
            if (!referer.isEmpty()) {
                headers.append({"Referer", referer.toUtf8()});
            }
            if (!cookieHeader.trimmed().isEmpty()) {
                headers.append({"Cookie", cookieHeader.trimmed().toUtf8()});
            }

            const HttpResponse resp = HttpClient::request(QStringLiteral("GET"), candidate, headers, {}, 25000, cancelFlag);
            if (resp.aborted) {
                lastErr = QStringLiteral("キャンセルされました");
                break;
            }
            if (resp.statusCode < 200 || resp.statusCode >= 300 || resp.body.isEmpty()) {
                lastErr = resp.errorString.isEmpty() ? QStringLiteral("HTTP %1").arg(resp.statusCode) : resp.errorString;
                continue;
            }
            const QString ext = detectImageExtension(resp.body, resp.contentType, candidate);
            if (ext.isEmpty()) {
                lastErr = QStringLiteral("画像データとして認識できませんでした");
                continue;
            }

            const QString fileName = QStringLiteral("%1_%2.%3")
                .arg(prefix)
                .arg(index, 2, 10, QLatin1Char('0'))
                .arg(ext);
            const QString filePath = QDir(stagingDir).filePath(fileName);
            QSaveFile out(filePath);
            if (!out.open(QIODevice::WriteOnly) || out.write(resp.body) != resp.body.size() || !out.commit()) {
                out.cancelWriting();
                lastErr = out.errorString();
                continue;
            }
            return filePath;
        }
        if (outError) *outError = lastErr;
        return {};
    };

    // 1. Pixiv artwork URL
    for (const XLinkKind& k : classified) {
        if (k.type != XLinkKindType::PixivArtwork) continue;

        QVector<QPair<QByteArray, QByteArray>> headers = {
            {"User-Agent", kPixivUserAgent},
            {"Accept", "application/json"},
            {"Accept-Language", "ja,en-US;q=0.9,en;q=0.8"},
            {"Referer", "https://www.pixiv.net/"}
        };
        if (!pixivCookieHeader.trimmed().isEmpty()) {
            headers.append({"Cookie", pixivCookieHeader.trimmed().toUtf8()});
        }

        const QUrl illustUrl(QStringLiteral("https://www.pixiv.net/ajax/illust/%1").arg(k.illustId));
        const HttpResponse illustResp = HttpClient::request(QStringLiteral("GET"), illustUrl, headers, {}, 15000, cancelFlag);
        if (illustResp.aborted) {
            return cleanupAndFail(XDownloadErrorCode::Cancelled, QStringLiteral("キャンセルされました。"));
        }

        const QString pixivErr = extractPixivErrorMessage(illustResp.body);
        if (!pixivErr.isEmpty()) {
            if (illustResp.statusCode == 401 || illustResp.statusCode == 403) {
                return cleanupAndFail(XDownloadErrorCode::PixivFetchFailed,
                    QStringLiteral("pixiv 作品を取得できませんでした（HTTP %1: %2 — 再ログインをお試しください）。")
                        .arg(illustResp.statusCode).arg(pixivErr));
            }
            return cleanupAndFail(XDownloadErrorCode::PixivFetchFailed,
                QStringLiteral("pixiv 作品を取得できませんでした（%1）。").arg(pixivErr));
        }

        if (illustResp.statusCode < 200 || illustResp.statusCode >= 300) {
            if (illustResp.statusCode == 401 || illustResp.statusCode == 403) {
                return cleanupAndFail(XDownloadErrorCode::PixivFetchFailed,
                    QStringLiteral("pixiv 作品を取得できませんでした（HTTP %1 アクセス拒否 — 再ログインをお試しください）。")
                        .arg(illustResp.statusCode));
            }
            if (illustResp.statusCode == 404) {
                return cleanupAndFail(XDownloadErrorCode::PixivFetchFailed,
                    QStringLiteral("pixiv 作品が見つかりませんでした (404)。"));
            }
            return cleanupAndFail(XDownloadErrorCode::PixivFetchFailed,
                QStringLiteral("pixiv 作品を取得できませんでした（HTTP %1）。").arg(illustResp.statusCode));
        }

        auto parsed = parsePixivIllustJson(illustResp.body, k.illustId, k.canonicalUrl);
        if (!parsed.has_value()) {
            return cleanupAndFail(XDownloadErrorCode::PixivFetchFailed,
                QStringLiteral("pixiv 作品データの解析に失敗しました。"));
        }
        if (parsed->isRestricted) {
            if (!pixivCookieHeader.trimmed().isEmpty()) {
                return cleanupAndFail(XDownloadErrorCode::PixivRestrictedWithAccountSettings,
                    QStringLiteral("この pixiv 作品は現在のアカウント設定（R-18 表示設定が OFF 等）または非公開・削除済みのため取得できません。"));
            }
            return cleanupAndFail(XDownloadErrorCode::PixivRestrictedOrLoginRequired,
                QStringLiteral("年齢制限（R-18等）またはログインが必要な pixiv 作品のため、未ログイン状態では画像を取得できません。「pixiv にログイン」してからお試しください。"));
        }

        if (parsed->pageCount > 1) {
            const QUrl pagesUrl(QStringLiteral("https://www.pixiv.net/ajax/illust/%1/pages").arg(k.illustId));
            QVector<QPair<QByteArray, QByteArray>> pagesHeaders = headers;
            for (auto& h : pagesHeaders) {
                if (h.first == "Referer") h.second = k.canonicalUrl.toUtf8();
            }
            const HttpResponse pagesResp = HttpClient::request(QStringLiteral("GET"), pagesUrl, pagesHeaders, {}, 15000, cancelFlag);
            if (pagesResp.statusCode >= 200 && pagesResp.statusCode < 300) {
                const auto pagesCands = parsePixivPagesJson(pagesResp.body);
                if (!pagesCands.isEmpty()) {
                    parsed->pageUrlCandidates = pagesCands;
                }
            }
        }

        if (parsed->pageUrlCandidates.isEmpty()) {
            return cleanupAndFail(XDownloadErrorCode::NoImagesInPost,
                QStringLiteral("この作品にはダウンロードできる画像が含まれていませんでした。"));
        }

        QStringList downloadedFiles;
        for (int i = 0; i < parsed->pageUrlCandidates.size(); ++i) {
            QString err;
            const QString file = downloadImageCandidates(
                parsed->pageUrlCandidates.at(i),
                i + 1,
                QStringLiteral("https://www.pixiv.net/"),
                pixivCookieHeader,
                QStringLiteral("pixiv_%1").arg(k.illustId),
                &err);
            if (cancelFlag && cancelFlag->load()) {
                return cleanupAndFail(XDownloadErrorCode::Cancelled, QStringLiteral("キャンセルされました。"));
            }
            if (file.isEmpty()) {
                return cleanupAndFail(XDownloadErrorCode::DownloadFailed,
                    QStringLiteral("画像のダウンロードに失敗しました: %1").arg(err));
            }
            downloadedFiles.append(file);
        }

        XDownloadResult res;
        res.imagePaths = downloadedFiles;
        res.suggestedTitle = parsed->suggestedTitle;
        res.suggestedArtist = parsed->artist;
        res.suggestedWorkKind = parsed->suggestedWorkKind;
        res.suggestedMediaKind = parsed->suggestedMediaKind;
        res.suggestedTags = parsed->suggestedTags;
        res.sourceLink = SourceLink{FolioUuid::create(), parsed->canonicalUrl, QStringLiteral("pixiv")};
        res.note = parsed->note;
        res.stagingDirectory = stagingDir;
        return XDownloadOutcome{true, XDownloadErrorCode::None, {}, res};
    }

    // 2. X Post URL
    for (const XLinkKind& k : classified) {
        if (k.type != XLinkKindType::Post) continue;
        const QString userSeg = k.screenName.isEmpty() ? QStringLiteral("i") : k.screenName;
        const QVector<QPair<QByteArray, QByteArray>> jsonHeaders = {
            {"User-Agent", kFolioUserAgent},
            {"Accept", "application/json"}
        };

        std::optional<ResolvedXPost> post;
        const QUrl fxUrl(QStringLiteral("https://api.fxtwitter.com/%1/status/%2").arg(userSeg, k.statusId));
        const HttpResponse fxResp = HttpClient::request(QStringLiteral("GET"), fxUrl, jsonHeaders, {}, 15000, cancelFlag);
        if (fxResp.aborted) {
            return cleanupAndFail(XDownloadErrorCode::Cancelled, QStringLiteral("キャンセルされました。"));
        }
        if (fxResp.statusCode >= 200 && fxResp.statusCode < 300) {
            post = parseFxTwitterJson(fxResp.body, k.canonicalUrl, k.statusId);
        }

        if (!post.has_value()) {
            const QUrl vxUrl(QStringLiteral("https://api.vxtwitter.com/%1/status/%2").arg(userSeg, k.statusId));
            const HttpResponse vxResp = HttpClient::request(QStringLiteral("GET"), vxUrl, jsonHeaders, {}, 15000, cancelFlag);
            if (vxResp.aborted) {
                return cleanupAndFail(XDownloadErrorCode::Cancelled, QStringLiteral("キャンセルされました。"));
            }
            if (vxResp.statusCode >= 200 && vxResp.statusCode < 300) {
                post = parseVxTwitterJson(vxResp.body, k.canonicalUrl, k.statusId);
            }
        }

        if (!post.has_value()) {
            return cleanupAndFail(XDownloadErrorCode::PostNotFoundOrRestricted,
                QStringLiteral("投稿を取得できませんでした。非公開アカウント・年齢制限・削除済み、または一時的な通信エラーの可能性があります。"));
        }
        if (post->mediaUrls.isEmpty()) {
            return cleanupAndFail(XDownloadErrorCode::NoImagesInPost,
                QStringLiteral("この投稿にはダウンロードできる画像が含まれていませんでした。"));
        }

        QStringList downloadedFiles;
        for (int i = 0; i < post->mediaUrls.size(); ++i) {
            QString err;
            const QString file = downloadImageCandidates(
                preferredOriginalMediaCandidates(post->mediaUrls.at(i)),
                i + 1,
                {},
                {},
                QStringLiteral("x_image"),
                &err);
            if (cancelFlag && cancelFlag->load()) {
                return cleanupAndFail(XDownloadErrorCode::Cancelled, QStringLiteral("キャンセルされました。"));
            }
            if (file.isEmpty()) {
                return cleanupAndFail(XDownloadErrorCode::DownloadFailed,
                    QStringLiteral("画像のダウンロードに失敗しました: %1").arg(err));
            }
            downloadedFiles.append(file);
        }

        XDownloadResult res;
        res.imagePaths = downloadedFiles;
        res.suggestedTitle = post->suggestedTitle;
        res.suggestedArtist = post->artist;
        res.suggestedMediaKind = downloadedFiles.size() > 1 ? ArtworkMediaKind::Manga : ArtworkMediaKind::Illustration;
        res.sourceLink = SourceLink{FolioUuid::create(), post->canonicalUrl, QStringLiteral("X")};
        res.note = post->note;
        res.stagingDirectory = stagingDir;
        return XDownloadOutcome{true, XDownloadErrorCode::None, {}, res};
    }

    // 3. Direct pximg.net links
    QVector<QUrl> pixivDirect;
    for (const XLinkKind& k : classified) {
        if (k.type == XLinkKindType::PixivDirectMedia) {
            pixivDirect.append(k.directUrl);
        }
    }
    if (!pixivDirect.isEmpty()) {
        QStringList downloadedFiles;
        for (int i = 0; i < pixivDirect.size(); ++i) {
            QString err;
            const QString file = downloadImageCandidates(
                {pixivDirect.at(i)},
                i + 1,
                QStringLiteral("https://www.pixiv.net/"),
                pixivCookieHeader,
                QStringLiteral("pixiv_image"),
                &err);
            if (cancelFlag && cancelFlag->load()) {
                return cleanupAndFail(XDownloadErrorCode::Cancelled, QStringLiteral("キャンセルされました。"));
            }
            if (file.isEmpty()) {
                return cleanupAndFail(XDownloadErrorCode::DownloadFailed,
                    QStringLiteral("画像のダウンロードに失敗しました: %1").arg(err));
            }
            downloadedFiles.append(file);
        }
        XDownloadResult res;
        res.imagePaths = downloadedFiles;
        res.suggestedTitle = QFileInfo(downloadedFiles.first()).completeBaseName();
        res.suggestedMediaKind = downloadedFiles.size() > 1 ? ArtworkMediaKind::Manga : ArtworkMediaKind::Illustration;
        res.sourceLink = SourceLink{FolioUuid::create(), pixivDirect.first().toString(), QStringLiteral("pixiv")};
        res.stagingDirectory = stagingDir;
        return XDownloadOutcome{true, XDownloadErrorCode::None, {}, res};
    }

    // 4. Direct pbs.twimg.com links
    QVector<QUrl> xDirect;
    for (const XLinkKind& k : classified) {
        if (k.type == XLinkKindType::DirectMedia) {
            xDirect.append(k.directUrl);
        }
    }
    if (xDirect.isEmpty()) {
        return cleanupAndFail(XDownloadErrorCode::UnsupportedUrl, QStringLiteral("対応していない URL です。"));
    }

    QStringList downloadedFiles;
    for (int i = 0; i < xDirect.size(); ++i) {
        QString err;
        const QString file = downloadImageCandidates(
            preferredOriginalMediaCandidates(xDirect.at(i)),
            i + 1,
            {},
            {},
            QStringLiteral("x_image"),
            &err);
        if (cancelFlag && cancelFlag->load()) {
            return cleanupAndFail(XDownloadErrorCode::Cancelled, QStringLiteral("キャンセルされました。"));
        }
        if (file.isEmpty()) {
            return cleanupAndFail(XDownloadErrorCode::DownloadFailed,
                QStringLiteral("画像のダウンロードに失敗しました: %1").arg(err));
        }
        downloadedFiles.append(file);
    }

    XDownloadResult res;
    res.imagePaths = downloadedFiles;
    res.suggestedTitle = QFileInfo(downloadedFiles.first()).completeBaseName();
    res.suggestedMediaKind = downloadedFiles.size() > 1 ? ArtworkMediaKind::Manga : ArtworkMediaKind::Illustration;
    res.sourceLink = SourceLink{FolioUuid::create(), xDirect.first().toString(), QStringLiteral("X")};
    res.stagingDirectory = stagingDir;
    return XDownloadOutcome{true, XDownloadErrorCode::None, {}, res};
}

} // namespace folio

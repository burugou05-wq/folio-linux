#include "ai/ColorProfileExtractor.hpp"
#include "ai/SemanticSearchEngine.hpp"
#include "ai/SentencePieceFallback.hpp"
#include "core/ArtworkModels.hpp"
#include "core/NaturalSort.hpp"
#include "core/SuggestionHelper.hpp"
#include "core/ViewerGestureHelper.hpp"
#include "network/GoogleDriveClient.hpp"
#include "network/PixivAuthService.hpp"
#include "network/XMediaDownloader.hpp"
#include "storage/LibraryStorage.hpp"
#include "storage/SqliteCacheStore.hpp"
#include "storage/ThumbnailCache.hpp"
#include "store/LibraryStore.hpp"
#include "sync/LibrarySyncEngine.hpp"
#include "sync/SyncErrorFormatter.hpp"
#include "updater/AppUpdater.hpp"

#include <QBuffer>
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <cstring>

using namespace folio;

namespace {

QByteArray makeSolidPngBytes(int width, int height, const QColor& color) {
    QImage img(width, height, QImage::Format_RGBA8888);
    img.fill(color);
    QByteArray out;
    QBuffer buf(&out);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return out;
}

bool writeSolidImageFile(const QString& path, int width, int height, const QColor& color) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QImage img(width, height, QImage::Format_RGBA8888);
    img.fill(color);
    return img.save(path, "PNG");
}

// Minimal protobuf helpers to construct an in-memory SentencePiece ModelProto fixture.
QByteArray pbVarint(quint64 v) {
    QByteArray out;
    while (v >= 0x80) {
        out.append(static_cast<char>((v & 0x7Fu) | 0x80u));
        v >>= 7;
    }
    out.append(static_cast<char>(v));
    return out;
}

QByteArray pbTag(int fieldNumber, int wireType) {
    return pbVarint(static_cast<quint64>((fieldNumber << 3) | wireType));
}

QByteArray pbBytes(int fieldNumber, const QByteArray& payload) {
    return pbTag(fieldNumber, 2) + pbVarint(static_cast<quint64>(payload.size())) + payload;
}

QByteArray pbFloat(int fieldNumber, float value) {
    quint32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    QByteArray raw(4, Qt::Uninitialized);
    raw[0] = static_cast<char>(bits & 0xFFu);
    raw[1] = static_cast<char>((bits >> 8) & 0xFFu);
    raw[2] = static_cast<char>((bits >> 16) & 0xFFu);
    raw[3] = static_cast<char>((bits >> 24) & 0xFFu);
    return pbTag(fieldNumber, 5) + raw;
}

QByteArray buildSampleSentencePieceModel() {
    auto makePiece = [](const QByteArray& pieceUtf8, float score, int type) {
        QByteArray msg = pbBytes(1, pieceUtf8);
        msg += pbFloat(2, score);
        msg += pbTag(3, 0) + pbVarint(static_cast<quint64>(type));
        return pbBytes(1, msg);
    };

    QByteArray model;
    model += makePiece("<unk>", 0.0f, 2);
    model += makePiece("<s>", 0.0f, 3);
    model += makePiece("</s>", 0.0f, 3);
    model += makePiece("\xE2\x96\x81", -2.5f, 1);         // "▁"
    model += makePiece("\xE2\x96\x81青", -1.2f, 1);       // "▁青"
    model += makePiece("\xE2\x96\x81空", -1.1f, 1);       // "▁空"
    model += makePiece("青", -3.0f, 1);
    model += makePiece("空", -3.0f, 1);

    // NormalizerSpec (field 3): add_dummy_prefix (field 3 = 1), remove_extra_whitespaces (field 4 = 1),
    // escape_whitespaces (field 5 = 1), name (field 1 = "nfkc")
    QByteArray norm;
    norm += pbBytes(1, "nfkc");
    norm += pbTag(3, 0) + pbVarint(1);
    norm += pbTag(4, 0) + pbVarint(1);
    norm += pbTag(5, 0) + pbVarint(1);
    model += pbBytes(3, norm);
    return model;
}

class MockDriveTransport : public IGoogleDriveTransport {
public:
    DriveRootStructure structure{
        QStringLiteral("root-1"),
        QStringLiteral("artworks-1"),
        QStringLiteral("tombstones-1"),
        QString()
    };
    QMap<QString, DriveFile> filesById;
    QMap<QString, QByteArray> contentsById;
    int nextSeq = 1;

    MockDriveTransport() {
        DriveFile root;
        root.id = structure.rootFolderId;
        root.name = QStringLiteral("Folio");
        root.mimeType = QString::fromLatin1(GoogleDriveClient::FolderMimeType);
        filesById.insert(root.id, root);

        DriveFile artworks;
        artworks.id = structure.artworksFolderId;
        artworks.name = QStringLiteral("Artworks");
        artworks.mimeType = QString::fromLatin1(GoogleDriveClient::FolderMimeType);
        artworks.parents = {structure.rootFolderId};
        filesById.insert(artworks.id, artworks);

        DriveFile tombstones;
        tombstones.id = structure.tombstonesFolderId;
        tombstones.name = QStringLiteral("Tombstones");
        tombstones.mimeType = QString::fromLatin1(GoogleDriveClient::FolderMimeType);
        tombstones.parents = {structure.rootFolderId};
        filesById.insert(tombstones.id, tombstones);
    }

    std::optional<DriveRootStructure> ensureRootStructure(
        const QString&,
        const QString&,
        const QString&,
        DriveCallResult* statusOut) override {
        if (statusOut) *statusOut = {true, false, 200, {}};
        return structure;
    }

    std::optional<QVector<DriveFile>> listFolioFiles(DriveCallResult* statusOut) override {
        if (statusOut) *statusOut = {true, false, 200, {}};
        QVector<DriveFile> out;
        for (const auto& f : filesById) {
            if (!f.trashed) out.append(f);
        }
        return out;
    }

    std::optional<DriveFile> createFolder(
        const QString& name,
        const QString& parentId,
        const QMap<QString, QString>& appProperties,
        DriveCallResult* statusOut) override {
        DriveFile f;
        f.id = QStringLiteral("folder-%1").arg(nextSeq++);
        f.name = name;
        f.mimeType = QString::fromLatin1(GoogleDriveClient::FolderMimeType);
        f.parents = {parentId};
        f.appProperties = appProperties;
        f.modifiedTime = QDateTime::currentDateTimeUtc();
        filesById.insert(f.id, f);
        if (statusOut) *statusOut = {true, false, 200, {}};
        return f;
    }

    std::optional<DriveFile> uploadFile(
        const QString& name,
        const QString& mimeType,
        const QString& parentId,
        const QByteArray& data,
        const QMap<QString, QString>& appProperties,
        const QString& existingFileId,
        DriveCallResult* statusOut) override {
        DriveFile f;
        if (!existingFileId.isEmpty() && filesById.contains(existingFileId)) {
            f = filesById.value(existingFileId);
        } else {
            f.id = QStringLiteral("file-%1").arg(nextSeq++);
            f.parents = {parentId};
        }
        f.name = name;
        f.mimeType = mimeType;
        f.sizeBytes = data.size();
        f.appProperties = appProperties;
        f.modifiedTime = QDateTime::currentDateTimeUtc();
        filesById.insert(f.id, f);
        contentsById.insert(f.id, data);
        if (statusOut) *statusOut = {true, false, 200, {}};
        return f;
    }

    std::optional<QByteArray> downloadData(const QString& fileId, DriveCallResult* statusOut) override {
        if (!contentsById.contains(fileId)) {
            if (statusOut) *statusOut = {false, false, 404, QStringLiteral("Not Found")};
            return std::nullopt;
        }
        if (statusOut) *statusOut = {true, false, 200, {}};
        return contentsById.value(fileId);
    }

    bool trashFile(const QString& fileId, DriveCallResult* statusOut) override {
        if (filesById.contains(fileId)) {
            filesById[fileId].trashed = true;
        }
        if (statusOut) *statusOut = {true, false, 200, {}};
        return true;
    }
};

} // namespace

class FolioTest : public QObject {
    Q_OBJECT

private slots:
    void testUuidAndDateCodec();
    void testPortableArtworkJsonCompatibility();
    void testNaturalSortAndSuggestionHelper();
    void testViewerGestureHelper();
    void testLibraryStorageAndSqliteCache();
    void testXMediaDownloaderParsers();
    void testLibrarySyncEngineThreeWay();
    void testColorProfileSemanticSearchAndSentencePiece();
    void testAppUpdaterAndLibraryStore();
    void testIncrementalModelsTrashAndUndo();
    void testFieldSearchSyntax();
};

void FolioTest::testUuidAndDateCodec() {
    const QString lower = QStringLiteral("a1b2c3d4-e5f6-4789-abcd-ef0123456789");
    const QString norm = FolioUuid::normalize(lower);
    QCOMPARE(norm, QStringLiteral("A1B2C3D4-E5F6-4789-ABCD-EF0123456789"));
    QVERIFY(FolioUuid::isValid(norm));
    QVERIFY(!FolioUuid::isValid(QStringLiteral("not-a-uuid")));

    const QDateTime dt = QDateTime::fromString(QStringLiteral("2026-12-05T10:20:30.123Z"), Qt::ISODateWithMs);
    QVERIFY(dt.isValid());
    const QString iso = FolioDateCodec::toIsoString(dt);
    QVERIFY(iso.endsWith(QLatin1Char('Z')));
    const QDateTime parsedMs = FolioDateCodec::fromIsoString(iso);
    const QDateTime parsedSec = FolioDateCodec::fromIsoString(QStringLiteral("2026-12-05T10:20:30Z"));
    QVERIFY(parsedMs.isValid());
    QVERIFY(parsedSec.isValid());
    QCOMPARE(parsedMs.toMSecsSinceEpoch(), dt.toMSecsSinceEpoch());
}

void FolioTest::testPortableArtworkJsonCompatibility() {
    Artwork art;
    art.id = FolioUuid::normalize(QStringLiteral("11111111-2222-4333-8444-555555555555"));
    art.title = QStringLiteral("夜明けのスケッチ");
    art.artist = QStringLiteral("TestArtist");
    art.workKind = WorkKind::Derivative;
    art.sourceSeries = QStringLiteral("OriginalSeries");
    art.characters = {QStringLiteral("アリス"), QStringLiteral("ボブ")};
    art.tags = {QStringLiteral("風景")};
    art.setMediaKind(ArtworkMediaKind::Manga);
    art.isFavorite = true;
    art.note = QStringLiteral("Memo line");
    art.createdAt = QDateTime::fromString(QStringLiteral("2026-12-05T08:00:00Z"), Qt::ISODate);
    art.updatedAt = QDateTime::fromString(QStringLiteral("2026-12-05T09:00:00Z"), Qt::ISODate);

    ArtworkPage p1;
    p1.id = FolioUuid::create();
    p1.relativePath = QStringLiteral("Artworks/%1/page_01.png").arg(art.id);
    p1.originalFileName = QStringLiteral("page_01.png");
    p1.pixelWidth = 1200;
    p1.pixelHeight = 1600;
    p1.fileSizeBytes = 1024;
    art.pages.append(p1);

    SourceLink link;
    link.id = FolioUuid::create();
    link.urlString = QStringLiteral("https://www.pixiv.net/artworks/123456789");
    link.label = QStringLiteral("pixiv");
    art.sourceLinks.append(link);

    QCOMPARE(art.mediaKind(), ArtworkMediaKind::Manga);
    QVERIFY(art.tags.contains(QStringLiteral("漫画")));
    QCOMPARE(art.userVisibleTags(), QStringList({QStringLiteral("風景")}));
    QCOMPARE(link.platformName(), QStringLiteral("pixiv"));

    const PortableArtwork portable = PortableArtwork::fromArtwork(art);
    const QJsonObject json = portable.toJson();
    QCOMPARE(json.value(QStringLiteral("schemaVersion")).toInt(), 1);
    QCOMPARE(json.value(QStringLiteral("id")).toString(), art.id);
    QCOMPARE(json.value(QStringLiteral("workKind")).toString(), QStringLiteral("derivative"));

    const auto decoded = PortableArtwork::fromJson(json);
    QVERIFY(decoded.has_value());
    const Artwork roundTripped = decoded->toArtwork();
    QCOMPARE(roundTripped.id, art.id);
    QCOMPARE(roundTripped.title, art.title);
    QCOMPARE(roundTripped.artist, art.artist);
    QCOMPARE(roundTripped.workKind, WorkKind::Derivative);
    QCOMPARE(roundTripped.mediaKind(), ArtworkMediaKind::Manga);
    QCOMPARE(roundTripped.characters, art.characters);
    QCOMPARE(roundTripped.pages.size(), 1);
    QCOMPARE(roundTripped.sourceLinks.size(), 1);

    SyncManifest manifest;
    const QJsonObject manifestJson = manifest.toJson();
    QCOMPARE(manifestJson.value(QStringLiteral("lastDevicePlatform")).toString(), QStringLiteral("linux"));

    ArtworkTombstone tomb{1, art.id, art.updatedAt, QStringLiteral("LINUX-DEV-1")};
    const auto tombDecoded = ArtworkTombstone::fromJson(tomb.toJson());
    QVERIFY(tombDecoded.has_value());
    QCOMPARE(tombDecoded->artworkId, art.id);
    QCOMPARE(tombDecoded->deletedByDeviceId, QStringLiteral("LINUX-DEV-1"));
}

void FolioTest::testNaturalSortAndSuggestionHelper() {
    QStringList names = {
        QStringLiteral("page10.png"),
        QStringLiteral("page2.png"),
        QStringLiteral("page1.png"),
        QStringLiteral("page20.png")
    };
    std::sort(names.begin(), names.end(), NaturalSort::lessThan);
    QCOMPARE(names, QStringList({
        QStringLiteral("page1.png"),
        QStringLiteral("page2.png"),
        QStringLiteral("page10.png"),
        QStringLiteral("page20.png")
    }));

    QCOMPARE(SuggestionHelper::extractActiveQuery(QStringLiteral("風景, 夜空")), QStringLiteral("夜空"));
    QCOMPARE(SuggestionHelper::stripActiveQuery(QStringLiteral("風景, 夜空")), QStringLiteral("風景, "));
    QCOMPARE(SuggestionHelper::stripActiveQuery(QStringLiteral("空")), QString());

    const QStringList candidates = {
        QStringLiteral("空色"),
        QStringLiteral("星空"),
        QStringLiteral("夜空"),
        QStringLiteral("空気"),
        QStringLiteral("森")
    };
    const QSet<QString> exclude = {QStringLiteral("星空")};
    const QStringList filtered = SuggestionHelper::filterSuggestions(candidates, QStringLiteral("空"), exclude, 8);
    QVERIFY(!filtered.contains(QStringLiteral("星空")));
    QVERIFY(!filtered.contains(QStringLiteral("森")));
    QCOMPARE(filtered.first(), QStringLiteral("空色"));
}

void FolioTest::testViewerGestureHelper() {
    QCOMPARE(ViewerGestureHelper::clampZoom(0.1), ViewerGestureHelper::MinZoomScale);
    QCOMPARE(ViewerGestureHelper::clampZoom(99.0), ViewerGestureHelper::MaxZoomScale);
    QVERIFY(ViewerGestureHelper::computeWheelZoomScale(1.0, 120.0) > 1.0);
    QVERIFY(ViewerGestureHelper::computeWheelZoomScale(1.5, -120.0) < 1.5);

    QCOMPARE(ViewerGestureHelper::computeSwipePageTurnDirection(-80.0, 10.0, 1.0), 1);
    QCOMPARE(ViewerGestureHelper::computeSwipePageTurnDirection(80.0, -5.0, 1.0), -1);
    QCOMPARE(ViewerGestureHelper::computeSwipePageTurnDirection(-80.0, 5.0, 2.0), 0);
    QCOMPARE(ViewerGestureHelper::computeSwipePageTurnDirection(-30.0, 0.0, 1.0), 0);
}

void FolioTest::testLibraryStorageAndSqliteCache() {
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    const QString srcRoot = tmpDir.filePath(QStringLiteral("incoming"));
    QVERIFY(writeSolidImageFile(srcRoot + QStringLiteral("/p10.png"), 64, 64, Qt::blue));
    QVERIFY(writeSolidImageFile(srcRoot + QStringLiteral("/sub/p2.png"), 64, 64, Qt::red));
    QVERIFY(writeSolidImageFile(srcRoot + QStringLiteral("/p1.png"), 64, 64, Qt::green));

    const QStringList expanded = LibraryStorage::expandImagePathsFromLocalPaths({srcRoot});
    QCOMPARE(expanded.size(), 3);
    QCOMPARE(QFileInfo(expanded.at(0)).fileName(), QStringLiteral("p1.png"));
    QCOMPARE(QFileInfo(expanded.at(1)).fileName(), QStringLiteral("p2.png"));
    QCOMPARE(QFileInfo(expanded.at(2)).fileName(), QStringLiteral("p10.png"));

    LibraryStorage storage(tmpDir.filePath(QStringLiteral("library")));
    QString err;
    QVERIFY2(storage.ensureDirectories(&err), qPrintable(err));

    const QString artId = FolioUuid::create();
    const auto pageOpt = storage.importImageFile(expanded.at(0), artId, &err);
    QVERIFY2(pageOpt.has_value(), qPrintable(err));
    QCOMPARE(pageOpt->pixelWidth, 64);
    QCOMPARE(pageOpt->pixelHeight, 64);
    QVERIFY(QFileInfo::exists(storage.filePathForPage(*pageOpt)));

    Artwork art;
    art.id = artId;
    art.title = QStringLiteral("SQLite & Storage Test");
    art.createdAt = QDateTime::currentDateTimeUtc();
    art.updatedAt = art.createdAt;
    art.pages.append(*pageOpt);

    VisualAnalysis va;
    va.labels = {QStringLiteral("イラスト"), QStringLiteral("自然・風景")};
    va.colorTags = {QStringLiteral("緑"), QStringLiteral("鮮やか")};
    va.averageBrightness = 0.6;
    va.averageSaturation = 0.9;
    va.featureVector = {0.5f, 0.5f, -0.5f, 0.5f};
    va.modelId = QStringLiteral("clip-test");
    va.analyzedAt = art.createdAt;
    art.visualAnalysis = va;

    QVERIFY2(storage.saveArtworks({art}, &err), qPrintable(err));

    const QVector<Artwork> reloaded = storage.loadArtworks(&err);
    QVERIFY2(err.isEmpty(), qPrintable(err));
    QCOMPARE(reloaded.size(), 1);
    QCOMPARE(reloaded.first().title, art.title);
    QVERIFY(reloaded.first().visualAnalysis.has_value());
    QCOMPARE(reloaded.first().visualAnalysis->colorTags, va.colorTags);
    QCOMPARE(reloaded.first().visualAnalysis->labels, va.labels);
    QCOMPARE(reloaded.first().visualAnalysis->featureVector.size(), 4);
    QVERIFY(qFuzzyCompare(reloaded.first().visualAnalysis->featureVector.at(2), -0.5f));

    // ThumbnailCache decode & bounded thumbnail sizing
    const QImage decoded = ThumbnailCache::decodeImage(storage.filePathForPage(*pageOpt), 32);
    QVERIFY(!decoded.isNull());
    QCOMPARE(decoded.width(), 32);
    QCOMPARE(decoded.height(), 32);
}

void FolioTest::testXMediaDownloaderParsers() {
    const QString text = QStringLiteral("Check https://x.com/artist_one/status/1899999999999999999 and https://www.pixiv.net/artworks/98765432");
    const QVector<QUrl> urls = XMediaDownloader::extractUrls(text);
    QCOMPARE(urls.size(), 2);
    QVERIFY(XMediaDownloader::containsSupportedUrl(text));

    const auto xKind = XMediaDownloader::classify(urls.at(0));
    QVERIFY(xKind.has_value());
    QCOMPARE(xKind->type, XLinkKindType::Post);
    QCOMPARE(xKind->screenName, QStringLiteral("artist_one"));
    QCOMPARE(xKind->statusId, QStringLiteral("1899999999999999999"));

    const auto pxKind = XMediaDownloader::classify(urls.at(1));
    QVERIFY(pxKind.has_value());
    QCOMPARE(pxKind->type, XLinkKindType::PixivArtwork);
    QCOMPARE(pxKind->illustId, QStringLiteral("98765432"));

    const QByteArray fxJson = R"({
      "tweet": {
        "url": "https://x.com/artist_one/status/1899999999999999999",
        "text": "Morning illustration https://t.co/abcde",
        "author": {"name": "Alice", "screen_name": "artist_one"},
        "media": {
          "photos": [
            {"url": "https://pbs.twimg.com/media/AbcDefGhI?format=jpg&name=large"}
          ]
        }
      }
    })";
    const auto resolvedFx = XMediaDownloader::parseFxTwitterJson(
        fxJson, QStringLiteral("https://x.com/artist_one/status/1899999999999999999"), QStringLiteral("1899999999999999999"));
    QVERIFY(resolvedFx.has_value());
    QCOMPARE(resolvedFx->mediaUrls.size(), 1);
    QCOMPARE(resolvedFx->artist, QStringLiteral("@artist_one"));
    QVERIFY(resolvedFx->suggestedTitle.contains(QStringLiteral("Morning illustration")));

    const QByteArray vxJson = R"({
      "tweetID": "12345",
      "tweetURL": "https://twitter.com/bob/status/12345",
      "user_name": "Bob",
      "user_screen_name": "bob",
      "text": "Sample sketch",
      "media_extended": [
        {"type": "image", "url": "https://pbs.twimg.com/media/Sample123.png"}
      ]
    })";
    const auto resolvedVx = XMediaDownloader::parseVxTwitterJson(
        vxJson, QStringLiteral("https://x.com/bob/status/12345"), QStringLiteral("12345"));
    QVERIFY(resolvedVx.has_value());
    QCOMPARE(resolvedVx->mediaUrls.size(), 1);
    QCOMPARE(resolvedVx->artist, QStringLiteral("@bob"));

    const QByteArray pixivJson = R"({
      "error": false,
      "body": {
        "illustId": "98765432",
        "illustTitle": "Starry Harbor",
        "userName": "PixivCreator",
        "illustType": 1,
        "pageCount": 2,
        "restrict": 0,
        "xRestrict": 0,
        "description": "Original <b>manga</b> sample",
        "urls": {
          "original": "https://i.pximg.net/img-original/img/2026/12/05/00/00/00/98765432_p0.png",
          "regular": "https://i.pximg.net/img-master/img/2026/12/05/00/00/00/98765432_p0_master1200.jpg"
        },
        "tags": {
          "tags": [
            {"tag": "オリジナル"},
            {"tag": "風景"}
          ]
        }
      }
    })";
    const auto resolvedPixiv = XMediaDownloader::parsePixivIllustJson(
        pixivJson, QStringLiteral("98765432"), QStringLiteral("https://www.pixiv.net/artworks/98765432"));
    QVERIFY(resolvedPixiv.has_value());
    QCOMPARE(resolvedPixiv->suggestedTitle, QStringLiteral("Starry Harbor"));
    QCOMPARE(resolvedPixiv->artist, QStringLiteral("PixivCreator"));
    QCOMPARE(resolvedPixiv->suggestedWorkKind, WorkKind::Original);
    QCOMPARE(resolvedPixiv->suggestedMediaKind, ArtworkMediaKind::Manga);
    QVERIFY(resolvedPixiv->suggestedTags.contains(QStringLiteral("風景")));

    const QByteArray pngMagic("\x89PNG\r\n\x1a\n", 8);
    QCOMPARE(XMediaDownloader::detectImageExtension(pngMagic, {}, QUrl(QStringLiteral("https://example.com/a"))), QStringLiteral("png"));
}

void FolioTest::testLibrarySyncEngineThreeWay() {
    QTemporaryDir dirA;
    QTemporaryDir dirB;
    QVERIFY(dirA.isValid() && dirB.isValid());

    LibraryStorage storageA(dirA.path());
    LibraryStorage storageB(dirB.path());
    QVERIFY(storageA.ensureDirectories());
    QVERIFY(storageB.ensureDirectories());

    const QString srcImg = dirA.filePath(QStringLiteral("art.png"));
    QVERIFY(writeSolidImageFile(srcImg, 48, 48, Qt::cyan));

    Artwork localA;
    localA.id = FolioUuid::create();
    localA.title = QStringLiteral("Cloud Synced Piece");
    localA.artist = QStringLiteral("CreatorA");
    localA.createdAt = QDateTime::fromString(QStringLiteral("2026-12-05T10:00:00Z"), Qt::ISODate);
    localA.updatedAt = localA.createdAt;
    const auto importedA = storageA.importImageFile(srcImg, localA.id);
    QVERIFY(importedA.has_value());
    localA.pages.append(*importedA);

    MockDriveTransport transport;
    LibrarySyncEngine engine(transport);

    // 1. Device A uploads localA
    SyncState stateA;
    stateA.deviceId = QStringLiteral("DEVICE-LINUX-A");
    const SyncExecutionResult resA1 = engine.sync({localA}, stateA, storageA);
    QVERIFY2(resA1.ok, qPrintable(resA1.errorMessage));
    QCOMPARE(resA1.summary.uploadedCount, 1);
    QCOMPARE(resA1.artworks.size(), 1);

    // 2. Device B pulls localA from MockDriveTransport
    SyncState stateB;
    stateB.deviceId = QStringLiteral("DEVICE-MAC-B");
    const SyncExecutionResult resB1 = engine.sync({}, stateB, storageB);
    QVERIFY2(resB1.ok, qPrintable(resB1.errorMessage));
    QCOMPARE(resB1.summary.downloadedCount, 1);
    QCOMPARE(resB1.artworks.size(), 1);
    QCOMPARE(resB1.artworks.first().title, QStringLiteral("Cloud Synced Piece"));
    QVERIFY(QFileInfo::exists(storageB.filePathForPage(resB1.artworks.first().pages.first())));

    // 3. Device A deletes localA -> marks pendingDeletion -> pushes Tombstone & trashes remote
    SyncState stateA2 = resA1.syncState;
    stateA2.markPendingDeletion(localA.id, QDateTime::currentDateTimeUtc());
    const SyncExecutionResult resA2 = engine.sync({}, stateA2, storageA);
    QVERIFY2(resA2.ok, qPrintable(resA2.errorMessage));
    QCOMPARE(resA2.summary.deletedRemotelyCount, 1);

    // 4. Device B syncs again -> sees Tombstone and deletes locally
    const SyncExecutionResult resB2 = engine.sync(resB1.artworks, resB1.syncState, storageB);
    QVERIFY2(resB2.ok, qPrintable(resB2.errorMessage));
    QCOMPARE(resB2.summary.deletedLocallyCount, 1);
    QCOMPARE(resB2.artworks.size(), 0);
}

void FolioTest::testColorProfileSemanticSearchAndSentencePiece() {
    QImage blueSky(64, 64, QImage::Format_RGBA8888);
    blueSky.fill(QColor(18, 42, 160));
    const ColorProfile profile = ColorProfileExtractor::extract(blueSky);
    QVERIFY(profile.tags.contains(QStringLiteral("青")));
    QVERIFY(profile.brightness < 0.7);

    // Build two artworks with synthetic L2-normalized CLIP vectors & metadata
    Artwork nightArt;
    nightArt.id = FolioUuid::create();
    nightArt.title = QStringLiteral("星降る夜");
    nightArt.artist = QStringLiteral("Hoshi");
    nightArt.tags = {QStringLiteral("夜空"), QStringLiteral("星")};
    VisualAnalysis vaNight;
    vaNight.colorTags = {QStringLiteral("青"), QStringLiteral("暗い")};
    vaNight.featureVector = {0.8f, 0.6f, 0.0f};
    nightArt.visualAnalysis = vaNight;

    Artwork sunnyArt;
    sunnyArt.id = FolioUuid::create();
    sunnyArt.title = QStringLiteral("ひまわり畑");
    sunnyArt.artist = QStringLiteral("Natsu");
    sunnyArt.tags = {QStringLiteral("昼"), QStringLiteral("花")};
    VisualAnalysis vaSunny;
    vaSunny.colorTags = {QStringLiteral("黄"), QStringLiteral("明るい")};
    vaSunny.featureVector = {0.0f, 0.0f, 1.0f};
    sunnyArt.visualAnalysis = vaSunny;

    Artwork relatedNight;
    relatedNight.id = FolioUuid::create();
    relatedNight.title = QStringLiteral("月夜の散歩");
    VisualAnalysis vaRel;
    vaRel.featureVector = {0.78f, 0.625f, 0.0f};
    relatedNight.visualAnalysis = vaRel;

    SemanticSearchEngine search;
    const QVector<ArtworkSearchResult> hits = search.unifiedSearch(
        QStringLiteral("青 夜空"), {nightArt, sunnyArt, relatedNight});
    QVERIFY(!hits.isEmpty());
    QCOMPARE(hits.first().artwork.id, nightArt.id);

    const QVector<ArtworkSearchResult> simHits = search.findVisuallySimilar(
        nightArt, {nightArt, sunnyArt, relatedNight});
    QVERIFY(!simHits.isEmpty());
    QCOMPARE(simHits.first().artwork.id, relatedNight.id);

    // Test built-in SentencePiece Unigram Viterbi tokenizer
    SentencePieceFallback sp;
    QVERIFY(sp.loadFromBytes(buildSampleSentencePieceModel()));
    QVERIFY(sp.isLoaded());
    const QVector<int> ids = sp.encode(QStringLiteral("青 空"));
    // "青" + "▁空" (dummy prefix yields "▁青" = 4, "▁空" = 5)
    QCOMPARE(ids, QVector<int>({4, 5}));
}

void FolioTest::testAppUpdaterAndLibraryStore() {
    const QJsonObject winOAuthObj = QJsonDocument::fromJson(R"({
      "clientId": "sample-client.apps.googleusercontent.com",
      "clientSecret": "sample-secret",
      "autoSyncEnabled": false
    })").object();
    const GoogleSyncConfig winCfg = GoogleSyncConfig::fromJson(winOAuthObj);
    QCOMPARE(winCfg.clientID, QStringLiteral("sample-client.apps.googleusercontent.com"));
    QCOMPARE(winCfg.clientSecret, QStringLiteral("sample-secret"));
    QCOMPARE(winCfg.autoSyncEnabled, false);

    QVERIFY(AppUpdater::isVersionNewer(QStringLiteral("1.2.0"), QStringLiteral("1.1.10")));
    QVERIFY(!AppUpdater::isVersionNewer(QStringLiteral("1.1.10"), QStringLiteral("1.1.10")));
    QVERIFY(!AppUpdater::isVersionNewer(QStringLiteral("1.1.9"), QStringLiteral("1.1.10")));

    const QByteArray relJson = R"({
      "tag_name": "v1.2.0",
      "html_url": "https://github.com/burugou05-wq/folio-linux/releases/tag/v1.2.0",
      "draft": false,
      "prerelease": false,
      "body": "Release notes\n`0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef  folio-linux-1.2.0-linux-x86_64.tar.zst`",
      "assets": [
        {
          "name": "folio-linux-1.2.0-linux-x86_64.tar.zst",
          "size": 12345678,
          "browser_download_url": "https://example.com/folio-linux-1.2.0-linux-x86_64.tar.zst"
        },
        {
          "name": "SHA256SUMS.txt",
          "size": 128,
          "browser_download_url": "https://example.com/SHA256SUMS.txt"
        }
      ]
    })";
    const auto rel = AppUpdater::parseLatestReleaseJson(relJson, QStringLiteral("x86_64"));
    QVERIFY(rel.has_value());
    QCOMPARE(rel->version, QStringLiteral("1.2.0"));
    QCOMPARE(rel->packageFileName, QStringLiteral("folio-linux-1.2.0-linux-x86_64.tar.zst"));
    QCOMPARE(rel->expectedSha256, QStringLiteral("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));

    // pacman packages and foreign-arch assets must never be picked as portable updates
    const QByteArray mixedJson = R"({
      "tag_name": "v1.3.0",
      "html_url": "https://github.com/burugou05-wq/folio-linux/releases/tag/v1.3.0",
      "assets": [
        {"name": "folio-linux-1.3.0-linux-x86_64.tar.zst", "size": 10, "browser_download_url": "https://example.com/portable-x86_64.tar.zst"},
        {"name": "folio-linux-1.3.0-1-x86_64.pkg.tar.zst", "size": 20, "browser_download_url": "https://example.com/pkg-x86_64.pkg.tar.zst"},
        {"name": "folio-linux-1.3.0-linux-aarch64.tar.zst", "size": 30, "browser_download_url": "https://example.com/portable-aarch64.tar.zst"}
      ]
    })";
    const auto relX86 = AppUpdater::parseLatestReleaseJson(mixedJson, QStringLiteral("x86_64"));
    QVERIFY(relX86.has_value());
    QCOMPARE(relX86->packageFileName, QStringLiteral("folio-linux-1.3.0-linux-x86_64.tar.zst"));
    const auto relArm = AppUpdater::parseLatestReleaseJson(mixedJson, QStringLiteral("arm64"));
    QVERIFY(relArm.has_value());
    QCOMPARE(relArm->packageFileName, QStringLiteral("folio-linux-1.3.0-linux-aarch64.tar.zst"));
    const QByteArray pkgOnlyJson = R"({
      "tag_name": "v1.3.0",
      "html_url": "https://github.com/burugou05-wq/folio-linux/releases/tag/v1.3.0",
      "assets": [
        {"name": "folio-linux-1.3.0-1-x86_64.pkg.tar.zst", "size": 20, "browser_download_url": "https://example.com/pkg.pkg.tar.zst"}
      ]
    })";
    const auto relPkgOnly = AppUpdater::parseLatestReleaseJson(pkgOnlyJson, QStringLiteral("x86_64"));
    QVERIFY(relPkgOnly.has_value());
    QVERIFY(relPkgOnly->packageFileName.isEmpty());

    // End-to-end LibraryStore test in isolated temp directory
    QTemporaryDir storeDir;
    QVERIFY(storeDir.isValid());
    const QString imgPath1 = storeDir.filePath(QStringLiteral("sample1.png"));
    const QString imgPath2 = storeDir.filePath(QStringLiteral("sample2.png"));
    QVERIFY(writeSolidImageFile(imgPath1, 32, 32, Qt::magenta));
    QVERIFY(writeSolidImageFile(imgPath2, 32, 32, Qt::yellow));

    LibraryStore store(storeDir.filePath(QStringLiteral("folio-data")));
    QVERIFY(store.prepareImportFromUrls({QUrl::fromLocalFile(imgPath1), QUrl::fromLocalFile(imgPath2)}));
    QCOMPARE(store.pendingImportPaths().size(), 2);

    const bool committed = store.commitPendingImport(
        true,
        QStringLiteral("MultiPage Entry"),
        QStringLiteral("CreatorStore"),
        QStringLiteral("derivative"),
        QStringLiteral("manga"),
        QStringLiteral("SeriesX"),
        {QStringLiteral("CharA")},
        {QStringLiteral("TagOne")},
        QStringLiteral("https://x.com/CreatorStore/status/1"),
        QStringLiteral("X"),
        QStringLiteral("Initial note"));
    QVERIFY(committed);
    QCOMPARE(store.totalArtworkCount(), 1);
    QCOMPARE(store.multiPageCount(), 1);
    QCOMPARE(store.derivativeCount(), 1);

    const QString artId = store.artworks().first().id;
    store.openArtwork(artId);
    QVERIFY(store.hasSelectedArtwork());
    store.toggleFavorite(artId);
    QCOMPARE(store.favoritesCount(), 1);

    store.addTagToSelected(QStringLiteral("TagTwo"));
    store.moveSelectedPage(0, 1);
    QCOMPARE(store.selectedArtworkPagesVariant().size(), 2);

    store.navigateToFilter(QStringLiteral("artist"), QStringLiteral("CreatorStore"));
    QCOMPARE(store.filteredArtworkCount(), 1);
    QVERIFY(store.canGoBack());
    store.goBack();
    QVERIFY(store.canGoForward());

    store.deleteArtwork(artId);
    QCOMPARE(store.totalArtworkCount(), 0);
}

void FolioTest::testIncrementalModelsTrashAndUndo() {
    QTemporaryDir storeDir;
    QVERIFY(storeDir.isValid());
    QList<QUrl> urls;
    for (int i = 0; i < 3; ++i) {
        const QString p = storeDir.filePath(QStringLiteral("img%1.png").arg(i));
        QVERIFY(writeSolidImageFile(p, 24, 24, QColor(40 * i, 80, 120)));
        urls.append(QUrl::fromLocalFile(p));
    }

    LibraryStore store(storeDir.filePath(QStringLiteral("data")));
    QCOMPARE(store.storage().rootDir(), storeDir.filePath(QStringLiteral("data")));

    // Appending to a pending import must keep existing paths (no replacement)
    QVERIFY(store.prepareImportFromUrls({urls.at(0)}));
    QVERIFY(store.appendPendingImportFromUrls({urls.at(1), urls.at(0)}));
    QCOMPARE(store.pendingImportPaths().size(), 2);
    QVERIFY(store.commitPendingImport(false, {}, QStringLiteral("A"), QStringLiteral("original"),
        QStringLiteral("illustration"), {}, {}, {QStringLiteral("t1")}, {}, {}, {}));
    QCOMPARE(store.totalArtworkCount(), 2);
    QCOMPARE(store.allTagsVariant().size(), 1);

    QVERIFY(store.prepareImportFromUrls({urls.at(2)}));
    QVERIFY(store.commitPendingImport(true, QStringLiteral("Third"), QStringLiteral("B"), QStringLiteral("original"),
        QStringLiteral("illustration"), {}, {}, {}, {}, {}, {}));
    QCOMPARE(store.totalArtworkCount(), 3);
    store.closeArtwork();

    // Opening/closing artworks and toggling favorites must not reset the grid model
    ArtworkListModel* model = store.filteredModel();
    QSignalSpy resetSpy(model, &QAbstractItemModel::modelReset);
    QSignalSpy dataSpy(model, &QAbstractItemModel::dataChanged);
    const QString firstId = model->artworkIdAt(0);
    store.openArtwork(firstId);
    store.closeArtwork();
    store.toggleFavorite(firstId);
    QCOMPARE(resetSpy.count(), 0);
    QVERIFY(dataSpy.count() >= 1);
    QCOMPARE(model->artworkIdAt(0), firstId);
    QCOMPARE(store.favoritesCount(), 1);

    // Undo restores the previous favorite state
    QVERIFY(store.canUndo());
    QVERIFY(store.undo());
    QCOMPARE(store.favoritesCount(), 0);

    // Page model: removal is undoable and diff-updated
    store.openArtwork(firstId);
    store.appendPagesFromUrls({urls.at(2)}, firstId);
    ArtworkPageListModel* pages = store.selectedPagesModel();
    QCOMPARE(pages->count(), 2);
    QSignalSpy pageResetSpy(pages, &QAbstractItemModel::modelReset);
    const QString removedPageId = pages->pageIdAt(1);
    store.removeSelectedPage(removedPageId);
    QCOMPARE(pages->count(), 1);
    QVERIFY(store.undo());
    QCOMPARE(pages->count(), 2);
    QCOMPARE(pages->pageIdAt(1), removedPageId);
    QCOMPARE(pageResetSpy.count(), 0);
    QVERIFY(QFileInfo::exists(store.storage().filePathForPage(store.artworks().at(0).pages.last())));

    // Delete moves to trash; undo and restore bring it back with files intact
    store.deleteArtwork(firstId);
    QCOMPARE(store.totalArtworkCount(), 2);
    QCOMPARE(store.trashCount(), 1);
    QVERIFY(store.undo());
    QCOMPARE(store.totalArtworkCount(), 3);
    QCOMPARE(store.trashCount(), 0);
    QVERIFY(QFileInfo::exists(store.storage().filePathForPage(store.artworks().at(0).pages.first())));

    store.deleteArtwork(firstId);
    QCOMPARE(store.trashCount(), 1);
    store.restoreFromTrash(firstId);
    QCOMPARE(store.trashCount(), 0);
    QCOMPARE(store.totalArtworkCount(), 3);

    // Batch delete + undo, then permanent removal via emptyTrash
    QStringList allIds;
    for (const auto& a : store.artworks()) allIds.append(a.id);
    store.batchDeleteArtworks(allIds.mid(0, 2));
    QCOMPARE(store.totalArtworkCount(), 1);
    QCOMPARE(store.trashCount(), 2);
    QVERIFY(store.undo());
    QCOMPARE(store.totalArtworkCount(), 3);
    QCOMPARE(store.trashCount(), 0);

    store.batchEditMetadata(allIds, QStringLiteral("Batched"), true, {}, false, {}, false, {}, false, {QStringLiteral("bt")}, {});
    for (const auto& a : store.artworks()) {
        QCOMPARE(a.artist, QStringLiteral("Batched"));
        QVERIFY(a.tags.contains(QStringLiteral("bt")));
    }

    store.deleteArtwork(allIds.last());
    store.emptyTrash();
    QCOMPARE(store.trashCount(), 0);
    QCOMPARE(store.totalArtworkCount(), 2);

    // Trash persists across reloads
    store.deleteArtwork(store.artworks().first().id);
    LibraryStore reloaded(storeDir.filePath(QStringLiteral("data")));
    QCOMPARE(reloaded.trashCount(), 1);
    QCOMPARE(reloaded.totalArtworkCount(), 1);
}

void FolioTest::testFieldSearchSyntax() {
    const auto parsed = SemanticSearchEngine::parseQuery(QStringLiteral("tag:風景 artist:\"Alice B\" 夜"));
    QCOMPARE(parsed.fieldFilters.size(), 2);
    QCOMPARE(parsed.fieldFilters.at(0).field, QStringLiteral("tag"));
    QCOMPARE(parsed.fieldFilters.at(1).value, QStringLiteral("alice b"));
    QCOMPARE(parsed.freeText, QStringLiteral("夜"));

    Artwork a;
    a.id = FolioUuid::create();
    a.title = QStringLiteral("夜の港");
    a.artist = QStringLiteral("Alice B");
    a.tags = {QStringLiteral("風景")};
    Artwork b;
    b.id = FolioUuid::create();
    b.title = QStringLiteral("夜の森");
    b.artist = QStringLiteral("Bob");
    b.tags = {QStringLiteral("風景")};

    SemanticSearchEngine engine;
    const auto onlyField = engine.unifiedSearch(QStringLiteral("tag:風景"), {a, b});
    QCOMPARE(onlyField.size(), 2);
    const auto combined = engine.unifiedSearch(QStringLiteral("artist:alice 夜"), {a, b});
    QCOMPARE(combined.size(), 1);
    QCOMPARE(combined.first().artwork.id, a.id);
}

QTEST_MAIN(FolioTest)
#include "test_main.moc"

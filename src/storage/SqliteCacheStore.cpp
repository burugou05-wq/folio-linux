#include "storage/SqliteCacheStore.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMutexLocker>

#include <sqlite3.h>

namespace folio {

SqliteCacheStore::SqliteCacheStore(QString dbPath)
    : m_dbPath(std::move(dbPath)) {}

sqlite3* SqliteCacheStore::openConnection(QString* errorOut) const {
    sqlite3* db = nullptr;
    const QByteArray utf8Path = m_dbPath.toUtf8();
    const int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX;
    if (sqlite3_open_v2(utf8Path.constData(), &db, flags, nullptr) != SQLITE_OK || !db) {
        if (errorOut) {
            *errorOut = db ? QString::fromUtf8(sqlite3_errmsg(db)) : QStringLiteral("sqlite3_open_v2 failed");
        }
        if (db) {
            sqlite3_close(db);
        }
        return nullptr;
    }
    sqlite3_busy_timeout(db, 3000);
    return db;
}

bool SqliteCacheStore::execSql(sqlite3* db, const char* sql, QString* errorOut) const {
    char* errMsg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &errMsg) != SQLITE_OK) {
        if (errorOut) {
            *errorOut = errMsg ? QString::fromUtf8(errMsg) : QString::fromUtf8(sqlite3_errmsg(db));
        }
        if (errMsg) {
            sqlite3_free(errMsg);
        }
        return false;
    }
    return true;
}

bool SqliteCacheStore::initialize(QString* errorOut) {
    QMutexLocker locker(&m_mutex);
    if (m_initialized) {
        return true;
    }

    const QFileInfo fi(m_dbPath);
    QDir().mkpath(fi.absolutePath());

    sqlite3* db = openConnection(errorOut);
    if (!db) {
        return false;
    }

    const char* schemaSQL = R"SQL(
        PRAGMA journal_mode=WAL;
        PRAGMA synchronous=NORMAL;
        CREATE TABLE IF NOT EXISTS visual_analysis (
            artwork_id TEXT PRIMARY KEY,
            labels_json TEXT NOT NULL,
            color_tags_json TEXT NOT NULL,
            avg_brightness REAL NOT NULL,
            avg_saturation REAL NOT NULL,
            feature_print BLOB,
            model_id TEXT NOT NULL DEFAULT '',
            analyzed_at TEXT NOT NULL
        );
    )SQL";

    const bool ok = execSql(db, schemaSQL, errorOut);
    if (ok) {
        // Ensure model_id column exists if upgrading from older schema
        sqlite3_exec(db, "ALTER TABLE visual_analysis ADD COLUMN model_id TEXT NOT NULL DEFAULT '';", nullptr, nullptr, nullptr);
        m_initialized = true;
    }
    sqlite3_close(db);
    return ok;
}

QMap<QString, VisualAnalysis> SqliteCacheStore::loadAllVisualAnalyses(QString* errorOut) {
    if (!initialize(errorOut)) {
        return {};
    }
    QMutexLocker locker(&m_mutex);

    sqlite3* db = openConnection(errorOut);
    if (!db) {
        return {};
    }

    const char* sql =
        "SELECT artwork_id, labels_json, color_tags_json, avg_brightness, avg_saturation, "
        "feature_print, model_id, analyzed_at FROM visual_analysis;";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK || !stmt) {
        if (errorOut) *errorOut = QString::fromUtf8(sqlite3_errmsg(db));
        sqlite3_close(db);
        return {};
    }

    QMap<QString, VisualAnalysis> result;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char* idTxt = sqlite3_column_text(stmt, 0);
        if (!idTxt) continue;
        const QString idStr = FolioUuid::normalize(QString::fromUtf8(reinterpret_cast<const char*>(idTxt)));
        if (idStr.isEmpty()) continue;

        VisualAnalysis analysis;
        if (const unsigned char* lblTxt = sqlite3_column_text(stmt, 1)) {
            const QJsonArray arr = QJsonDocument::fromJson(QByteArray(reinterpret_cast<const char*>(lblTxt))).array();
            for (const QJsonValue& v : arr) {
                if (!v.toString().isEmpty()) analysis.labels.append(v.toString());
            }
        }
        if (const unsigned char* colTxt = sqlite3_column_text(stmt, 2)) {
            const QJsonArray arr = QJsonDocument::fromJson(QByteArray(reinterpret_cast<const char*>(colTxt))).array();
            for (const QJsonValue& v : arr) {
                if (!v.toString().isEmpty()) analysis.colorTags.append(v.toString());
            }
        }
        analysis.averageBrightness = sqlite3_column_double(stmt, 3);
        analysis.averageSaturation = sqlite3_column_double(stmt, 4);

        if (sqlite3_column_type(stmt, 5) != SQLITE_NULL) {
            const int byteCount = sqlite3_column_bytes(stmt, 5);
            const void* blob = sqlite3_column_blob(stmt, 5);
            if (byteCount > 0 && blob) {
                const QByteArray raw(reinterpret_cast<const char*>(blob), byteCount);
                analysis.featureVector = VisualAnalysis::vectorFromBlob(raw);
            }
        }

        if (const unsigned char* modelTxt = sqlite3_column_text(stmt, 6)) {
            analysis.modelId = QString::fromUtf8(reinterpret_cast<const char*>(modelTxt));
        }

        if (const unsigned char* dateTxt = sqlite3_column_text(stmt, 7)) {
            analysis.analyzedAt = FolioDateCodec::fromIsoString(
                QString::fromUtf8(reinterpret_cast<const char*>(dateTxt)));
        }
        if (!analysis.analyzedAt.isValid()) {
            analysis.analyzedAt = QDateTime::currentDateTimeUtc();
        }

        result.insert(idStr, analysis);
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return result;
}

bool SqliteCacheStore::upsertWithDb(
    sqlite3* db,
    const QString& normalizedId,
    const VisualAnalysis& analysis,
    QString* errorOut) const {
    const char* sql = R"SQL(
        INSERT INTO visual_analysis (
            artwork_id, labels_json, color_tags_json, avg_brightness, avg_saturation, feature_print, model_id, analyzed_at
        ) VALUES (?, ?, ?, ?, ?, ?, ?, ?)
        ON CONFLICT(artwork_id) DO UPDATE SET
            labels_json = excluded.labels_json,
            color_tags_json = excluded.color_tags_json,
            avg_brightness = excluded.avg_brightness,
            avg_saturation = excluded.avg_saturation,
            feature_print = excluded.feature_print,
            model_id = excluded.model_id,
            analyzed_at = excluded.analyzed_at;
    )SQL";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK || !stmt) {
        if (errorOut) *errorOut = QString::fromUtf8(sqlite3_errmsg(db));
        return false;
    }

    QJsonArray lblArr;
    for (const QString& s : analysis.labels) lblArr.append(s);
    const QByteArray lblJson = QJsonDocument(lblArr).toJson(QJsonDocument::Compact);

    QJsonArray colArr;
    for (const QString& s : analysis.colorTags) colArr.append(s);
    const QByteArray colJson = QJsonDocument(colArr).toJson(QJsonDocument::Compact);

    const QByteArray idUtf8 = normalizedId.toUtf8();
    const QByteArray blob = analysis.featureBlob();
    const QByteArray modelUtf8 = analysis.modelId.toUtf8();
    const QByteArray dateUtf8 = FolioDateCodec::toIsoString(analysis.analyzedAt).toUtf8();

    sqlite3_bind_text(stmt, 1, idUtf8.constData(), idUtf8.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, lblJson.constData(), lblJson.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, colJson.constData(), colJson.size(), SQLITE_TRANSIENT);
    sqlite3_bind_double(stmt, 4, analysis.averageBrightness);
    sqlite3_bind_double(stmt, 5, analysis.averageSaturation);
    if (!blob.isEmpty()) {
        sqlite3_bind_blob(stmt, 6, blob.constData(), blob.size(), SQLITE_TRANSIENT);
    } else {
        sqlite3_bind_null(stmt, 6);
    }
    sqlite3_bind_text(stmt, 7, modelUtf8.constData(), modelUtf8.size(), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 8, dateUtf8.constData(), dateUtf8.size(), SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok && errorOut) {
        *errorOut = QString::fromUtf8(sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
    return ok;
}

bool SqliteCacheStore::upsertVisualAnalysis(const QString& artworkId, const VisualAnalysis& analysis, QString* errorOut) {
    const QString normId = FolioUuid::normalize(artworkId);
    if (normId.isEmpty() || !initialize(errorOut)) {
        return false;
    }
    QMutexLocker locker(&m_mutex);
    sqlite3* db = openConnection(errorOut);
    if (!db) return false;

    const bool ok = upsertWithDb(db, normId, analysis, errorOut);
    sqlite3_close(db);
    return ok;
}

bool SqliteCacheStore::removeVisualAnalysis(const QString& artworkId, QString* errorOut) {
    const QString normId = FolioUuid::normalize(artworkId);
    if (normId.isEmpty() || !initialize(errorOut)) {
        return false;
    }
    QMutexLocker locker(&m_mutex);
    sqlite3* db = openConnection(errorOut);
    if (!db) return false;

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, "DELETE FROM visual_analysis WHERE artwork_id = ?;", -1, &stmt, nullptr) != SQLITE_OK || !stmt) {
        if (errorOut) *errorOut = QString::fromUtf8(sqlite3_errmsg(db));
        sqlite3_close(db);
        return false;
    }
    const QByteArray idUtf8 = normId.toUtf8();
    sqlite3_bind_text(stmt, 1, idUtf8.constData(), idUtf8.size(), SQLITE_TRANSIENT);
    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok && errorOut) *errorOut = QString::fromUtf8(sqlite3_errmsg(db));
    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return ok;
}

bool SqliteCacheStore::syncVisualAnalyses(const QVector<Artwork>& artworks, QString* errorOut) {
    if (!initialize(errorOut)) {
        return false;
    }
    QMutexLocker locker(&m_mutex);
    sqlite3* db = openConnection(errorOut);
    if (!db) return false;

    if (!execSql(db, "BEGIN IMMEDIATE TRANSACTION;", errorOut)) {
        sqlite3_close(db);
        return false;
    }

    QSet<QString> validIds;
    bool ok = true;
    for (const Artwork& art : artworks) {
        const QString idStr = FolioUuid::normalize(art.id);
        if (idStr.isEmpty()) continue;
        validIds.insert(idStr);
        if (art.visualAnalysis.has_value()) {
            if (!upsertWithDb(db, idStr, *art.visualAnalysis, errorOut)) {
                ok = false;
                break;
            }
        }
    }

    if (ok) {
        sqlite3_stmt* selStmt = nullptr;
        QStringList staleIds;
        if (sqlite3_prepare_v2(db, "SELECT artwork_id FROM visual_analysis;", -1, &selStmt, nullptr) == SQLITE_OK && selStmt) {
            while (sqlite3_step(selStmt) == SQLITE_ROW) {
                if (const unsigned char* ptr = sqlite3_column_text(selStmt, 0)) {
                    const QString existing = QString::fromUtf8(reinterpret_cast<const char*>(ptr));
                    if (!validIds.contains(existing)) {
                        staleIds.append(existing);
                    }
                }
            }
            sqlite3_finalize(selStmt);
        }

        for (const QString& stale : staleIds) {
            sqlite3_stmt* delStmt = nullptr;
            if (sqlite3_prepare_v2(db, "DELETE FROM visual_analysis WHERE artwork_id = ?;", -1, &delStmt, nullptr) == SQLITE_OK && delStmt) {
                const QByteArray utf8 = stale.toUtf8();
                sqlite3_bind_text(delStmt, 1, utf8.constData(), utf8.size(), SQLITE_TRANSIENT);
                sqlite3_step(delStmt);
                sqlite3_finalize(delStmt);
            }
        }
    }

    if (ok) {
        ok = execSql(db, "COMMIT;", errorOut);
    } else {
        execSql(db, "ROLLBACK;", nullptr);
    }

    sqlite3_close(db);
    return ok;
}

} // namespace folio

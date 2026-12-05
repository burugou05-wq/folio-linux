#pragma once

#include "core/ArtworkModels.hpp"

#include <QMap>
#include <QMutex>
#include <QString>
#include <QVector>

struct sqlite3;

namespace folio {

class SqliteCacheStore {
public:
    explicit SqliteCacheStore(QString dbPath);

    QString dbPath() const { return m_dbPath; }

    bool initialize(QString* errorOut = nullptr);
    QMap<QString, VisualAnalysis> loadAllVisualAnalyses(QString* errorOut = nullptr);
    bool upsertVisualAnalysis(const QString& artworkId, const VisualAnalysis& analysis, QString* errorOut = nullptr);
    bool removeVisualAnalysis(const QString& artworkId, QString* errorOut = nullptr);
    bool syncVisualAnalyses(const QVector<Artwork>& artworks, QString* errorOut = nullptr);

private:
    QString m_dbPath;
    QMutex m_mutex;
    bool m_initialized = false;

    sqlite3* openConnection(QString* errorOut) const;
    bool execSql(sqlite3* db, const char* sql, QString* errorOut) const;
    bool upsertWithDb(sqlite3* db, const QString& normalizedId, const VisualAnalysis& analysis, QString* errorOut) const;
};

} // namespace folio

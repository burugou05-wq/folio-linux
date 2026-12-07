#pragma once

#include "core/ArtworkModels.hpp"

#include <QMap>
#include <QString>
#include <QVector>

namespace folio {

class OnnxVisualAnalyzer;

class SemanticSearchEngine {
public:
    QVector<ArtworkSearchResult> search(
        const QString& query,
        const QVector<Artwork>& artworks,
        SearchMode mode,
        const QVector<float>& queryEmbedding = {}) const;

    QVector<ArtworkSearchResult> unifiedSearch(
        const QString& query,
        const QVector<Artwork>& artworks,
        const QVector<float>& queryEmbedding = {}) const;

    QVector<ArtworkSearchResult> unifiedSearchWithAnalyzer(
        const QString& query,
        const QVector<Artwork>& artworks,
        OnnxVisualAnalyzer* analyzer) const;

    QVector<ArtworkSearchResult> findVisuallySimilar(
        const Artwork& target,
        const QVector<Artwork>& artworks,
        int limit = 24) const;

    static QMap<QString, double> expandTokens(const QString& query);

    struct ParsedQuery {
        struct FieldFilter {
            QString field; // "tag" | "artist" | "character" | "series" | "title" | "note" | "color"
            QString value;
        };
        QVector<FieldFilter> fieldFilters;
        QString freeText;
    };

    static ParsedQuery parseQuery(const QString& query);
    static QVector<Artwork> filterByFieldFilters(
        const QVector<Artwork>& artworks,
        const QVector<ParsedQuery::FieldFilter>& filters,
        QStringList* filterLabelsOut = nullptr);

private:
    static QVector<ArtworkSearchResult> textSearch(const QString& query, const QVector<Artwork>& artworks);
    static QVector<ArtworkSearchResult> aiSearch(
        const QString& query,
        const QVector<Artwork>& artworks,
        const QVector<float>& queryEmbedding);
};

} // namespace folio

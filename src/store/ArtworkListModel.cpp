#include "store/ArtworkListModel.hpp"

#include <QDir>
#include <QSet>
#include <QUrl>

namespace folio {

namespace {

QString buildMatchReasonText(const ArtworkSearchResult& res) {
    return res.matchReasons.mid(0, 2).join(QStringLiteral("・"));
}

QString buildCoverPath(const Artwork& art) {
    const ArtworkPage* cover = art.coverPage();
    return cover ? cover->relativePath : QString();
}

} // namespace

ArtworkListModel::ArtworkListModel(QObject* parent)
    : QAbstractListModel(parent) {}

int ArtworkListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(m_results.size());
}

QHash<int, QByteArray> ArtworkListModel::roleNames() const {
    return {
        {ArtworkIdRole, "artworkId"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {SourceSeriesRole, "sourceSeries"},
        {WorkKindRole, "workKind"},
        {MediaKindRole, "mediaKind"},
        {PageCountRole, "pageCount"},
        {IsFavoriteRole, "isFavorite"},
        {CoverImageUrlRole, "coverImageUrl"},
        {MatchReasonTextRole, "matchReasonText"}
    };
}

QVariant ArtworkListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_results.size()) {
        return {};
    }
    const ArtworkSearchResult& res = m_results.at(index.row());
    const Artwork& art = res.artwork;

    switch (role) {
    case ArtworkIdRole:
        return art.id;
    case TitleRole:
        return art.displayTitle();
    case ArtistRole:
        return art.displayArtist();
    case SourceSeriesRole:
        return art.workKind == WorkKind::Derivative ? art.sourceSeries : QString();
    case WorkKindRole:
        return workKindToJson(art.workKind);
    case MediaKindRole:
        return art.mediaKind() == ArtworkMediaKind::Manga ? QStringLiteral("manga") : QStringLiteral("illustration");
    case PageCountRole:
        return art.pageCount();
    case IsFavoriteRole:
        return art.isFavorite;
    case CoverImageUrlRole: {
        const ArtworkPage* cover = art.coverPage();
        if (!cover) return QString();
        QString rel = cover->relativePath;
        rel.replace(QLatin1Char('\\'), QLatin1Char('/'));
        while (rel.startsWith(QLatin1Char('/'))) rel.remove(0, 1);
        const QString absPath = QDir(m_rootDataDir).filePath(rel);
        const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(absPath));
        return QStringLiteral("image://folio/thumb/520/%1").arg(encoded);
    }
    case MatchReasonTextRole:
        return buildMatchReasonText(res);
    default:
        return {};
    }
}

void ArtworkListModel::setItems(QVector<ArtworkSearchResult> results, QString rootDataDir) {
    const bool rootChanged = (m_rootDataDir != rootDataDir);
    m_rootDataDir = std::move(rootDataDir);

    if (m_results.isEmpty() && results.isEmpty()) {
        return;
    }
    if (m_results.isEmpty()) {
        beginInsertRows({}, 0, static_cast<int>(results.size()) - 1);
        m_results = std::move(results);
        endInsertRows();
        return;
    }
    if (results.isEmpty()) {
        beginRemoveRows({}, 0, static_cast<int>(m_results.size()) - 1);
        m_results.clear();
        endRemoveRows();
        return;
    }

    QSet<QString> nextIds;
    nextIds.reserve(results.size());
    for (const auto& r : results) {
        nextIds.insert(r.artwork.id);
    }

    // 1. Remove rows not present in the new results (backwards in contiguous ranges)
    int idx = static_cast<int>(m_results.size()) - 1;
    while (idx >= 0) {
        if (!nextIds.contains(m_results.at(idx).artwork.id)) {
            int start = idx;
            while (start > 0 && !nextIds.contains(m_results.at(start - 1).artwork.id)) {
                --start;
            }
            beginRemoveRows({}, start, idx);
            m_results.remove(start, idx - start + 1);
            endRemoveRows();
            idx = start - 1;
        } else {
            --idx;
        }
    }

    // 2. Reorder, insert new rows, and update changed roles in place
    for (int i = 0; i < results.size(); ++i) {
        const ArtworkSearchResult& target = results.at(i);
        const QString& targetId = target.artwork.id;

        int foundIdx = -1;
        for (int j = i; j < m_results.size(); ++j) {
            if (m_results.at(j).artwork.id == targetId) {
                foundIdx = j;
                break;
            }
        }

        if (foundIdx < 0) {
            beginInsertRows({}, i, i);
            m_results.insert(i, target);
            endInsertRows();
            continue;
        }

        if (foundIdx > i) {
            beginMoveRows({}, foundIdx, foundIdx, {}, i);
            m_results.move(foundIdx, i);
            endMoveRows();
        }

        const ArtworkSearchResult& prev = m_results.at(i);
        QList<int> changedRoles;
        if (prev.artwork.displayTitle() != target.artwork.displayTitle()) changedRoles.append(TitleRole);
        if (prev.artwork.displayArtist() != target.artwork.displayArtist()) changedRoles.append(ArtistRole);
        const QString prevSeries = prev.artwork.workKind == WorkKind::Derivative ? prev.artwork.sourceSeries : QString();
        const QString nextSeries = target.artwork.workKind == WorkKind::Derivative ? target.artwork.sourceSeries : QString();
        if (prevSeries != nextSeries) changedRoles.append(SourceSeriesRole);
        if (prev.artwork.workKind != target.artwork.workKind) changedRoles.append(WorkKindRole);
        if (prev.artwork.mediaKind() != target.artwork.mediaKind()) changedRoles.append(MediaKindRole);
        if (prev.artwork.pageCount() != target.artwork.pageCount()) changedRoles.append(PageCountRole);
        if (prev.artwork.isFavorite != target.artwork.isFavorite) changedRoles.append(IsFavoriteRole);
        if (rootChanged || buildCoverPath(prev.artwork) != buildCoverPath(target.artwork)) changedRoles.append(CoverImageUrlRole);
        if (buildMatchReasonText(prev) != buildMatchReasonText(target)) changedRoles.append(MatchReasonTextRole);

        m_results[i] = target;
        if (!changedRoles.isEmpty()) {
            const QModelIndex mi = index(i, 0);
            emit dataChanged(mi, mi, changedRoles);
        }
    }
}

int ArtworkListModel::indexOfArtworkId(const QString& artworkId) const {
    const QString norm = FolioUuid::normalize(artworkId);
    if (norm.isEmpty()) return -1;
    for (int i = 0; i < m_results.size(); ++i) {
        if (FolioUuid::normalize(m_results.at(i).artwork.id) == norm) {
            return i;
        }
    }
    return -1;
}

QString ArtworkListModel::artworkIdAt(int row) const {
    if (row < 0 || row >= m_results.size()) return {};
    return m_results.at(row).artwork.id;
}

QStringList ArtworkListModel::artworkIdsInRange(int fromRow, int toRow) const {
    if (m_results.isEmpty()) return {};
    const int lo = qBound(0, qMin(fromRow, toRow), static_cast<int>(m_results.size()) - 1);
    const int hi = qBound(0, qMax(fromRow, toRow), static_cast<int>(m_results.size()) - 1);
    QStringList ids;
    ids.reserve(hi - lo + 1);
    for (int i = lo; i <= hi; ++i) {
        ids.append(m_results.at(i).artwork.id);
    }
    return ids;
}

QStringList ArtworkListModel::allArtworkIds() const {
    QStringList ids;
    ids.reserve(m_results.size());
    for (const auto& r : m_results) {
        ids.append(r.artwork.id);
    }
    return ids;
}

} // namespace folio

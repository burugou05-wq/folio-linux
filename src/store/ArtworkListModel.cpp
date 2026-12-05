#include "store/ArtworkListModel.hpp"

#include <QDir>
#include <QUrl>

namespace folio {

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
        return res.matchReasons.mid(0, 2).join(QStringLiteral("・"));
    default:
        return {};
    }
}

void ArtworkListModel::setItems(QVector<ArtworkSearchResult> results, QString rootDataDir) {
    beginResetModel();
    m_results = std::move(results);
    m_rootDataDir = std::move(rootDataDir);
    endResetModel();
}

} // namespace folio

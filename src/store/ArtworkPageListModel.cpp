#include "store/ArtworkPageListModel.hpp"
#include "storage/LibraryStorage.hpp"

#include <QSet>
#include <QUrl>

namespace folio {

ArtworkPageListModel::ArtworkPageListModel(QObject* parent)
    : QAbstractListModel(parent) {}

int ArtworkPageListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(m_pages.size());
}

QHash<int, QByteArray> ArtworkPageListModel::roleNames() const {
    return {
        {PageIdRole, "pageId"},
        {PageIndexRole, "pageIndex"},
        {OriginalFileNameRole, "originalFileName"},
        {PixelWidthRole, "pixelWidth"},
        {PixelHeightRole, "pixelHeight"},
        {FileSizeBytesRole, "fileSizeBytes"},
        {ThumbUrlRole, "thumbUrl"},
        {FullUrlRole, "fullUrl"}
    };
}

QVariant ArtworkPageListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_pages.size()) {
        return {};
    }
    const int row = index.row();
    const ArtworkPage& p = m_pages.at(row);
    const QString& absPath = m_absPaths.at(row);

    switch (role) {
    case PageIdRole:
        return p.id;
    case PageIndexRole:
        return row;
    case OriginalFileNameRole:
        return p.originalFileName;
    case PixelWidthRole:
        return p.pixelWidth;
    case PixelHeightRole:
        return p.pixelHeight;
    case FileSizeBytesRole:
        return p.fileSizeBytes;
    case ThumbUrlRole: {
        const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(absPath));
        return QStringLiteral("image://folio/thumb/180/%1").arg(encoded);
    }
    case FullUrlRole: {
        const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(absPath));
        return QStringLiteral("image://folio/full/%1").arg(encoded);
    }
    default:
        return {};
    }
}

void ArtworkPageListModel::clear() {
    if (m_artworkId.isEmpty() && m_pages.isEmpty()) {
        return;
    }
    beginResetModel();
    m_artworkId.clear();
    m_pages.clear();
    m_absPaths.clear();
    endResetModel();
    bumpRevision();
}

void ArtworkPageListModel::setPages(const QString& artworkId, const QVector<ArtworkPage>& pages, const LibraryStorage& storage) {
    if (artworkId.isEmpty()) {
        clear();
        return;
    }
    const QString prevId = m_artworkId;
    const QVector<ArtworkPage> prevPages = m_pages;
    struct RevisionGuard {
        ArtworkPageListModel* self;
        const QString& prevId;
        const QVector<ArtworkPage>& prevPages;
        ~RevisionGuard() {
            if (self->m_artworkId != prevId || self->m_pages != prevPages) self->bumpRevision();
        }
    } guard{this, prevId, prevPages};

    QStringList nextAbsPaths;
    nextAbsPaths.reserve(pages.size());
    for (const ArtworkPage& p : pages) {
        nextAbsPaths.append(storage.filePathForPage(p));
    }

    if (m_artworkId != artworkId) {
        beginResetModel();
        m_artworkId = artworkId;
        m_pages = pages;
        m_absPaths = std::move(nextAbsPaths);
        endResetModel();
        return;
    }

    if (m_pages == pages && m_absPaths == nextAbsPaths) {
        return;
    }

    if (m_pages.isEmpty() && !pages.isEmpty()) {
        beginInsertRows({}, 0, static_cast<int>(pages.size()) - 1);
        m_pages = pages;
        m_absPaths = std::move(nextAbsPaths);
        endInsertRows();
        return;
    }
    if (pages.isEmpty()) {
        beginRemoveRows({}, 0, static_cast<int>(m_pages.size()) - 1);
        m_pages.clear();
        m_absPaths.clear();
        endRemoveRows();
        return;
    }

    QSet<QString> nextIds;
    nextIds.reserve(pages.size());
    for (const auto& p : pages) nextIds.insert(p.id);

    // 1. Remove removed pages
    int idx = static_cast<int>(m_pages.size()) - 1;
    while (idx >= 0) {
        if (!nextIds.contains(m_pages.at(idx).id)) {
            int start = idx;
            while (start > 0 && !nextIds.contains(m_pages.at(start - 1).id)) {
                --start;
            }
            beginRemoveRows({}, start, idx);
            m_pages.remove(start, idx - start + 1);
            m_absPaths.remove(start, idx - start + 1);
            endRemoveRows();
            idx = start - 1;
        } else {
            --idx;
        }
    }

    // 2. Move, insert, and update shifted PageIndexRole
    for (int i = 0; i < pages.size(); ++i) {
        const ArtworkPage& target = pages.at(i);
        const QString& targetPath = nextAbsPaths.at(i);

        int foundIdx = -1;
        for (int j = i; j < m_pages.size(); ++j) {
            if (m_pages.at(j).id == target.id) {
                foundIdx = j;
                break;
            }
        }

        if (foundIdx < 0) {
            beginInsertRows({}, i, i);
            m_pages.insert(i, target);
            m_absPaths.insert(i, targetPath);
            endInsertRows();
            continue;
        }

        if (foundIdx > i) {
            beginMoveRows({}, foundIdx, foundIdx, {}, i);
            m_pages.move(foundIdx, i);
            m_absPaths.move(foundIdx, i);
            endMoveRows();
        }

        QList<int> changedRoles;
        if (m_pages.at(i) != target) {
            changedRoles = {OriginalFileNameRole, PixelWidthRole, PixelHeightRole, FileSizeBytesRole, ThumbUrlRole, FullUrlRole};
        }
        changedRoles.append(PageIndexRole);
        m_pages[i] = target;
        m_absPaths[i] = targetPath;
        const QModelIndex mi = index(i, 0);
        emit dataChanged(mi, mi, changedRoles);
    }
}

QString ArtworkPageListModel::fullUrlAt(int row) const {
    if (row < 0 || row >= m_absPaths.size()) return {};
    const QString encoded = QString::fromUtf8(QUrl::toPercentEncoding(m_absPaths.at(row)));
    return QStringLiteral("image://folio/full/%1").arg(encoded);
}

QString ArtworkPageListModel::pageIdAt(int row) const {
    if (row < 0 || row >= m_pages.size()) return {};
    return m_pages.at(row).id;
}

void ArtworkPageListModel::bumpRevision() {
    ++m_revision;
    emit revisionChanged();
}

} // namespace folio

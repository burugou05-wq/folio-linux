#pragma once

#include "core/ArtworkModels.hpp"

#include <QAbstractListModel>
#include <QVector>

namespace folio {

class LibraryStorage;

class ArtworkPageListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY revisionChanged)
    Q_PROPERTY(int revision READ revision NOTIFY revisionChanged)

public:
    enum Roles {
        PageIdRole = Qt::UserRole + 1,
        PageIndexRole,
        OriginalFileNameRole,
        PixelWidthRole,
        PixelHeightRole,
        FileSizeBytesRole,
        ThumbUrlRole,
        FullUrlRole
    };

    explicit ArtworkPageListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setPages(const QString& artworkId, const QVector<ArtworkPage>& pages, const LibraryStorage& storage);
    void clear();

    int count() const { return static_cast<int>(m_pages.size()); }
    int revision() const { return m_revision; }
    Q_INVOKABLE QString fullUrlAt(int row) const;
    Q_INVOKABLE QString pageIdAt(int row) const;

signals:
    void revisionChanged();

private:
    int m_revision = 0;
    void bumpRevision();
    QString m_artworkId;
    QVector<ArtworkPage> m_pages;
    QStringList m_absPaths;
};

} // namespace folio

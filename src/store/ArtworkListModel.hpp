#pragma once

#include "core/ArtworkModels.hpp"

#include <QAbstractListModel>
#include <QVector>

namespace folio {

class ArtworkListModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Roles {
        ArtworkIdRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        SourceSeriesRole,
        WorkKindRole,
        MediaKindRole,
        PageCountRole,
        IsFavoriteRole,
        CoverImageUrlRole,
        MatchReasonTextRole
    };

    explicit ArtworkListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setItems(QVector<ArtworkSearchResult> results, QString rootDataDir);

    Q_INVOKABLE int indexOfArtworkId(const QString& artworkId) const;
    Q_INVOKABLE QString artworkIdAt(int row) const;
    Q_INVOKABLE QStringList artworkIdsInRange(int fromRow, int toRow) const;
    Q_INVOKABLE QStringList allArtworkIds() const;

private:
    QVector<ArtworkSearchResult> m_results;
    QString m_rootDataDir;
};

} // namespace folio

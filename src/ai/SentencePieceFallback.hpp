#pragma once

#include <QHash>
#include <QString>
#include <QVector>

namespace folio {

/// Zero-dependency SentencePiece Unigram Viterbi tokenizer supporting ModelProto (`spiece.model`).
class SentencePieceFallback {
public:
    bool load(const QString& modelPath);
    bool loadFromBytes(const QByteArray& bytes);
    bool isLoaded() const { return !m_pieces.isEmpty(); }

    QVector<int> encode(const QString& text) const;

private:
    struct Piece {
        QString text;
        float score = 0.0f;
        int type = 1; // 1=NORMAL, 2=UNKNOWN, 3=CONTROL, 4=USER_DEFINED, 6=BYTE
    };

    QVector<Piece> m_pieces;
    QHash<QString, int> m_pieceToId;
    int m_unkId = 0;
    int m_maxPieceLen = 1;
    bool m_addDummyPrefix = true;
    bool m_escapeWhitespaces = true;
    bool m_removeExtraWhitespaces = true;
    QString m_normalizationRule = QStringLiteral("nfkc");
};

} // namespace folio

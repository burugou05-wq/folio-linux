#include "ai/SentencePieceFallback.hpp"

#include <QFile>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace folio {

namespace {

bool readVarint(const char* data, int len, int& pos, quint64& out) {
    out = 0;
    int shift = 0;
    while (pos < len && shift < 64) {
        const quint8 byte = static_cast<quint8>(data[pos++]);
        out |= static_cast<quint64>(byte & 0x7F) << shift;
        if ((byte & 0x80) == 0) {
            return true;
        }
        shift += 7;
    }
    return false;
}

bool skipField(const char* data, int len, int& pos, int wireType) {
    quint64 v = 0;
    switch (wireType) {
    case 0:
        return readVarint(data, len, pos, v);
    case 1:
        if (pos + 8 > len) return false;
        pos += 8;
        return true;
    case 2: {
        if (!readVarint(data, len, pos, v)) return false;
        if (v > static_cast<quint64>(len - pos)) return false;
        pos += static_cast<int>(v);
        return true;
    }
    case 5:
        if (pos + 4 > len) return false;
        pos += 4;
        return true;
    default:
        return false;
    }
}

bool parseSentencePieceMsg(const char* data, int len, QString& pieceOut, float& scoreOut, int& typeOut) {
    int pos = 0;
    pieceOut.clear();
    scoreOut = 0.0f;
    typeOut = 1;

    while (pos < len) {
        quint64 tag = 0;
        if (!readVarint(data, len, pos, tag)) return false;
        const int fieldNum = static_cast<int>(tag >> 3);
        const int wireType = static_cast<int>(tag & 0x7);

        if (fieldNum == 1 && wireType == 2) {
            quint64 strLen = 0;
            if (!readVarint(data, len, pos, strLen) || strLen > static_cast<quint64>(len - pos)) return false;
            pieceOut = QString::fromUtf8(data + pos, static_cast<int>(strLen));
            pos += static_cast<int>(strLen);
        } else if (fieldNum == 2 && wireType == 5) {
            if (pos + 4 > len) return false;
            std::memcpy(&scoreOut, data + pos, 4);
            pos += 4;
        } else if (fieldNum == 3 && wireType == 0) {
            quint64 t = 0;
            if (!readVarint(data, len, pos, t)) return false;
            typeOut = static_cast<int>(t);
        } else {
            if (!skipField(data, len, pos, wireType)) return false;
        }
    }
    return true;
}

void parseNormalizerSpec(
    const char* data,
    int len,
    QString& nameOut,
    bool& addDummyPrefixOut,
    bool& removeExtraWsOut,
    bool& escapeWsOut) {
    int pos = 0;
    while (pos < len) {
        quint64 tag = 0;
        if (!readVarint(data, len, pos, tag)) return;
        const int fieldNum = static_cast<int>(tag >> 3);
        const int wireType = static_cast<int>(tag & 0x7);

        if (fieldNum == 1 && wireType == 2) {
            quint64 sLen = 0;
            if (!readVarint(data, len, pos, sLen) || sLen > static_cast<quint64>(len - pos)) return;
            nameOut = QString::fromUtf8(data + pos, static_cast<int>(sLen));
            pos += static_cast<int>(sLen);
        } else if (fieldNum == 3 && wireType == 0) {
            quint64 b = 0;
            if (!readVarint(data, len, pos, b)) return;
            addDummyPrefixOut = (b != 0);
        } else if (fieldNum == 4 && wireType == 0) {
            quint64 b = 0;
            if (!readVarint(data, len, pos, b)) return;
            removeExtraWsOut = (b != 0);
        } else if (fieldNum == 5 && wireType == 0) {
            quint64 b = 0;
            if (!readVarint(data, len, pos, b)) return;
            escapeWsOut = (b != 0);
        } else {
            if (!skipField(data, len, pos, wireType)) return;
        }
    }
}

void parseTrainerSpec(const char* data, int len, int& unkIdOut) {
    int pos = 0;
    while (pos < len) {
        quint64 tag = 0;
        if (!readVarint(data, len, pos, tag)) return;
        const int fieldNum = static_cast<int>(tag >> 3);
        const int wireType = static_cast<int>(tag & 0x7);
        if (fieldNum == 40 && wireType == 0) {
            quint64 v = 0;
            if (!readVarint(data, len, pos, v)) return;
            unkIdOut = static_cast<int>(v);
        } else {
            if (!skipField(data, len, pos, wireType)) return;
        }
    }
}

} // namespace

bool SentencePieceFallback::load(const QString& modelPath) {
    QFile file(modelPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    return loadFromBytes(file.readAll());
}

bool SentencePieceFallback::loadFromBytes(const QByteArray& bytes) {
    m_pieces.clear();
    m_pieceToId.clear();
    m_unkId = 0;
    m_maxPieceLen = 1;
    m_addDummyPrefix = true;
    m_escapeWhitespaces = true;
    m_removeExtraWhitespaces = true;
    m_normalizationRule = QStringLiteral("nfkc");

    const char* data = bytes.constData();
    const int len = bytes.size();
    int pos = 0;

    while (pos < len) {
        quint64 tag = 0;
        if (!readVarint(data, len, pos, tag)) {
            m_pieces.clear();
            return false;
        }
        const int fieldNum = static_cast<int>(tag >> 3);
        const int wireType = static_cast<int>(tag & 0x7);

        if (fieldNum == 1 && wireType == 2) {
            quint64 msgLen = 0;
            if (!readVarint(data, len, pos, msgLen) || msgLen > static_cast<quint64>(len - pos)) {
                m_pieces.clear();
                return false;
            }
            Piece p;
            if (!parseSentencePieceMsg(data + pos, static_cast<int>(msgLen), p.text, p.score, p.type)) {
                m_pieces.clear();
                return false;
            }
            const int id = static_cast<int>(m_pieces.size());
            if (p.type == 2) {
                m_unkId = id;
            }
            if (p.type == 1 || p.type == 4) {
                m_pieceToId.insert(p.text, id);
                if (p.text.size() > m_maxPieceLen) {
                    m_maxPieceLen = p.text.size();
                }
            }
            m_pieces.append(p);
            pos += static_cast<int>(msgLen);
        } else if (fieldNum == 2 && wireType == 2) {
            quint64 msgLen = 0;
            if (!readVarint(data, len, pos, msgLen) || msgLen > static_cast<quint64>(len - pos)) break;
            parseTrainerSpec(data + pos, static_cast<int>(msgLen), m_unkId);
            pos += static_cast<int>(msgLen);
        } else if (fieldNum == 3 && wireType == 2) {
            quint64 msgLen = 0;
            if (!readVarint(data, len, pos, msgLen) || msgLen > static_cast<quint64>(len - pos)) break;
            parseNormalizerSpec(data + pos, static_cast<int>(msgLen),
                m_normalizationRule, m_addDummyPrefix, m_removeExtraWhitespaces, m_escapeWhitespaces);
            pos += static_cast<int>(msgLen);
        } else {
            if (!skipField(data, len, pos, wireType)) break;
        }
    }

    return !m_pieces.isEmpty();
}

QVector<int> SentencePieceFallback::encode(const QString& text) const {
    if (m_pieces.isEmpty() || text.isEmpty()) {
        return {};
    }

    QString normalized = text;
    if (m_normalizationRule.contains(QStringLiteral("nfkc"), Qt::CaseInsensitive)) {
        normalized = normalized.normalized(QString::NormalizationForm_KC);
    } else if (m_normalizationRule.contains(QStringLiteral("nfd"), Qt::CaseInsensitive)) {
        normalized = normalized.normalized(QString::NormalizationForm_D);
    }

    if (m_removeExtraWhitespaces) {
        normalized = normalized.trimmed();
        static const QRegularExpression multiWsRe(QStringLiteral(R"(\s+)"));
        normalized.replace(multiWsRe, QStringLiteral(" "));
    }

    if (normalized.isEmpty()) {
        return {};
    }

    if (m_addDummyPrefix && !normalized.startsWith(QLatin1Char(' '))) {
        normalized.prepend(QLatin1Char(' '));
    }
    if (m_escapeWhitespaces) {
        normalized.replace(QLatin1Char(' '), QChar(0x2581)); // '▁'
    }

    const int n = normalized.size();
    constexpr double NegInf = -1e18;
    constexpr double kUnkPenalty = -10.0;

    QVector<double> bestScore(n + 1, NegInf);
    QVector<int> bestId(n + 1, -1);
    QVector<int> bestPrev(n + 1, -1);
    bestScore[0] = 0.0;

    for (int i = 0; i < n; ++i) {
        if (bestScore[i] <= NegInf / 2.0) continue;

        bool matchedAny = false;
        const int maxLen = std::min(m_maxPieceLen, n - i);
        for (int len = 1; len <= maxLen; ++len) {
            const QString sub = normalized.mid(i, len);
            auto it = m_pieceToId.constFind(sub);
            if (it != m_pieceToId.constEnd()) {
                matchedAny = true;
                const int id = it.value();
                const double cand = bestScore[i] + static_cast<double>(m_pieces[id].score);
                if (cand > bestScore[i + len]) {
                    bestScore[i + len] = cand;
                    bestId[i + len] = id;
                    bestPrev[i + len] = i;
                }
            }
        }

        // Single-character UNK fallback if needed
        const int step = (normalized[i].isHighSurrogate() && i + 1 < n && normalized[i + 1].isLowSurrogate()) ? 2 : 1;
        if (!matchedAny) {
            const double minScore = m_pieces.value(m_unkId).score;
            const double cand = bestScore[i] + static_cast<double>(minScore) + kUnkPenalty;
            if (cand > bestScore[i + step]) {
                bestScore[i + step] = cand;
                bestId[i + step] = m_unkId;
                bestPrev[i + step] = i;
            }
        }
    }

    QVector<int> revIds;
    int cur = n;
    while (cur > 0) {
        const int id = bestId[cur];
        const int prev = bestPrev[cur];
        if (prev < 0 || id < 0) break;
        if (!(id == m_unkId && !revIds.isEmpty() && revIds.last() == m_unkId)) {
            revIds.append(id);
        }
        cur = prev;
    }

    std::reverse(revIds.begin(), revIds.end());
    return revIds;
}

} // namespace folio

#include "core/SuggestionHelper.hpp"

namespace folio {

static int lastDelimiterIndex(const QString& rawInput) {
    const int comma = rawInput.lastIndexOf(QLatin1Char(','));
    const int jpComma = rawInput.lastIndexOf(QChar(0x3001)); // '、'
    return qMax(comma, jpComma);
}

QString SuggestionHelper::extractActiveQuery(const QString& rawInput) {
    const QString trimmedAll = rawInput.trimmed();
    if (trimmedAll.isEmpty()) {
        return {};
    }
    const int idx = lastDelimiterIndex(rawInput);
    if (idx >= 0) {
        return rawInput.mid(idx + 1).trimmed();
    }
    return trimmedAll;
}

QString SuggestionHelper::stripActiveQuery(const QString& rawInput) {
    if (rawInput.isEmpty()) {
        return {};
    }
    const int idx = lastDelimiterIndex(rawInput);
    if (idx < 0) {
        return {};
    }
    const QString prefix = rawInput.left(idx).trimmed();
    return prefix.isEmpty() ? QString() : (prefix + QStringLiteral(", "));
}

QStringList SuggestionHelper::filterSuggestions(
    const QStringList& candidates,
    const QString& query,
    const QSet<QString>& exclude,
    int limit) {
    if (limit <= 0) {
        return {};
    }
    const QString trimmedQuery = query.trimmed();
    const QString loweredQuery = trimmedQuery.toLower();
    QSet<QString> seen;

    if (loweredQuery.isEmpty()) {
        QStringList top;
        top.reserve(limit);
        for (const QString& raw : candidates) {
            const QString candidate = raw.trimmed();
            if (candidate.isEmpty() || exclude.contains(candidate) || seen.contains(candidate)) {
                continue;
            }
            seen.insert(candidate);
            top.append(candidate);
            if (top.size() >= limit) {
                break;
            }
        }
        return top;
    }

    QStringList prefixMatches;
    QStringList containsMatches;

    for (const QString& raw : candidates) {
        const QString candidate = raw.trimmed();
        if (candidate.isEmpty() || exclude.contains(candidate) || seen.contains(candidate)) {
            continue;
        }
        seen.insert(candidate);
        const QString loweredCandidate = candidate.toLower();
        if (loweredCandidate.startsWith(loweredQuery)) {
            prefixMatches.append(candidate);
            if (prefixMatches.size() >= limit) {
                break;
            }
        } else if (loweredCandidate.contains(loweredQuery)) {
            containsMatches.append(candidate);
        }
    }

    if (prefixMatches.size() >= limit) {
        return prefixMatches.mid(0, limit);
    }

    const int remaining = limit - static_cast<int>(prefixMatches.size());
    prefixMatches.append(containsMatches.mid(0, remaining));
    return prefixMatches;
}

} // namespace folio

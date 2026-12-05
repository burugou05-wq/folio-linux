#include "core/NaturalSort.hpp"

#include <algorithm>

namespace folio {

int NaturalSort::compare(const QString& lhs, const QString& rhs) {
    qsizetype i = 0;
    qsizetype j = 0;
    const qsizetype n = lhs.size();
    const qsizetype m = rhs.size();

    while (i < n && j < m) {
        const QChar ca = lhs.at(i);
        const QChar cb = rhs.at(j);

        if (ca.isDigit() && cb.isDigit()) {
            const qsizetype startA = i;
            while (i < n && lhs.at(i).isDigit()) ++i;
            const qsizetype startB = j;
            while (j < m && rhs.at(j).isDigit()) ++j;

            qsizetype nzA = startA;
            while (nzA < i && lhs.at(nzA) == QLatin1Char('0')) ++nzA;
            qsizetype nzB = startB;
            while (nzB < j && rhs.at(nzB) == QLatin1Char('0')) ++nzB;

            const qsizetype sigLenA = i - nzA;
            const qsizetype sigLenB = j - nzB;
            if (sigLenA != sigLenB) {
                return sigLenA < sigLenB ? -1 : 1;
            }

            for (qsizetype k = 0; k < sigLenA; ++k) {
                const int da = lhs.at(nzA + k).digitValue();
                const int db = rhs.at(nzB + k).digitValue();
                if (da != db) {
                    return da < db ? -1 : 1;
                }
            }

            const qsizetype lenA = i - startA;
            const qsizetype lenB = j - startB;
            if (lenA != lenB) {
                return lenA < lenB ? -1 : 1;
            }
            continue;
        }

        const QChar fa = ca.toCaseFolded();
        const QChar fb = cb.toCaseFolded();
        if (fa != fb) {
            return fa < fb ? -1 : 1;
        }
        ++i;
        ++j;
    }

    if (i == n && j == m) {
        // Deterministic case-sensitive tie-breaker when case-folded forms are identical
        const int exact = QString::compare(lhs, rhs, Qt::CaseSensitive);
        return exact < 0 ? -1 : (exact > 0 ? 1 : 0);
    }
    return i == n ? -1 : 1;
}

bool NaturalSort::lessThan(const QString& lhs, const QString& rhs) {
    return compare(lhs, rhs) < 0;
}

} // namespace folio

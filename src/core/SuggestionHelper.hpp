#pragma once

#include <QSet>
#include <QString>
#include <QStringList>

namespace folio {

class SuggestionHelper {
public:
    static QString extractActiveQuery(const QString& rawInput);
    static QString stripActiveQuery(const QString& rawInput);
    static QStringList filterSuggestions(
        const QStringList& candidates,
        const QString& query,
        const QSet<QString>& exclude = {},
        int limit = 8);
};

} // namespace folio

#pragma once

#include <QString>

namespace folio {

class SyncErrorFormatter {
public:
    static QString formatHttpStatus(int statusCode, const QString& detail);
    static QString formatRawMessage(const QString& message);
};

} // namespace folio

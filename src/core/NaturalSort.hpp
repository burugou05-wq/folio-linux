#pragma once

#include <QString>

namespace folio {

class NaturalSort {
public:
    static int compare(const QString& lhs, const QString& rhs);
    static bool lessThan(const QString& lhs, const QString& rhs);
};

} // namespace folio

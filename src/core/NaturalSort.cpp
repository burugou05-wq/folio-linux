#include "core/NaturalSort.hpp"

#include <QCollator>

namespace folio {

int NaturalSort::compare(const QString& lhs, const QString& rhs) {
    static thread_local QCollator collator = []() {
        QCollator c;
        c.setNumericMode(true);
        c.setCaseSensitivity(Qt::CaseInsensitive);
        return c;
    }();
    return collator.compare(lhs, rhs);
}

bool NaturalSort::lessThan(const QString& lhs, const QString& rhs) {
    return compare(lhs, rhs) < 0;
}

} // namespace folio

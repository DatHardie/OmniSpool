#include "OsdOpenPrintTag.h"

#include <cmath>
#include <utility>

namespace osd::openprinttag {

osc::opt::Spec toSpec(const Rows &rows)
{
    osc::opt::Spec spec;
    for (int i = 0; i < rows.fieldCount; ++i) {
        const FieldRow &r = rows.fields[i];
        osc::opt::Field f;
        f.key = r.key;
        f.name = r.name;
        f.type = r.type;
        f.recommended = r.recommended;
        f.maxLength = r.maxLength;
        if (!std::isnan(r.min))
            f.min = r.min;
        if (!std::isnan(r.max))
            f.max = r.max;
        f.enumName = r.enumName;
        spec.fields[static_cast<int>(r.region)].push_back(std::move(f));
    }
    for (int i = 0; i < rows.itemCount; ++i) {
        const ItemRow &r = rows.items[i];
        osc::opt::Item item;
        item.key = r.key;
        item.name = r.name;
        for (const char *implied : r.implies) {
            if (implied)
                item.implies.emplace_back(implied);
        }
        spec.enums[r.list].push_back(std::move(item));
    }
    return spec;
}

const osc::opt::Spec &shipped()
{
    static const osc::opt::Spec spec = toSpec(shippedRows());
    return spec;
}

} // namespace osd::openprinttag

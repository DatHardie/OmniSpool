#ifndef OSC_TIGERSOURCE_H
#define OSC_TIGERSOURCE_H

#include "OscFeatures.h"
#include "OscFiles.h"
#include "OscTigerDb.h"
#include "OscTree.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <utility>

#if OSC_DATA_PROJECTS
// The original files: database/ of the TigerTag-RFID-Guide
namespace osc::tigerdb {

enum class Source { Files, Materials, Aspects, Brands };
inline constexpr Source Sources[] = {Source::Files, Source::Materials, Source::Aspects, Source::Brands};
const char *sourceName(Source source); // below database/
// Its rows, sorted by id; false: nothing usable
// Leaves out unusable rows, but no brand file
bool addRows(Source source, const Tree::Value &root, Tables *out);

// Products of a brand file, in one pass
class ProductReader
{
public:
    // Valid during the call; false: enough
    using Take = std::function<bool(const Product &)>;

    ProductReader(std::uint16_t brand, Take take) : m_take(std::move(take)) { m_product.data.brand = brand; }

    // Any piece of JSON; false: damaged, or enough
    bool feed(const char *data, std::size_t size);
    bool isComplete() const { return m_state == State::End; }
    // A product, perhaps a filament, was not usable
    bool hasUnreadable() const { return m_unreadable; }

private:
    enum class State { Start, First, Element, After, End, Enough, Bad };

    std::size_t run(const char *data, const char *end);
    std::size_t runRest();
    bool readProduct();

    Take m_take;
    State m_state = State::Start;
    bool m_unreadable = false;
    std::string m_rest;            // an element that goes on
    std::string_view m_values[27]; // of the element, as written
    Product m_product;
    Tree m_tree;
};

// One table; out is empty before the first
// Counts all products of a brand; false: damaged
bool readTable(const Files &files, Source source, Tables *out);
// All of them; from a UI: readTable() instead
bool readTables(const Files &files, Tables *out);
// Whole brand file: 3.6 MB at most
// false: not there, or damaged after some products
bool eachProduct(const Files &files, const BrandFile &file, const ProductReader::Take &take);

} // namespace osc::tigerdb
#endif // OSC_DATA_PROJECTS

#endif // OSC_TIGERSOURCE_H

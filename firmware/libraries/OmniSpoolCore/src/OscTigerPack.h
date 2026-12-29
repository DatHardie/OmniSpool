#ifndef OSC_TIGERPACK_H
#define OSC_TIGERPACK_H

#include "OscDataLoader.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#if OSC_DATA_BRANCH
namespace osc::tigerdb {

// All TigerTag files in one, tools/pack_data.py
// Saves each as it comes, the index last
class PackReader
{
public:
    explicit PackReader(database::Loader::Store store) : m_store(std::move(store)) {}

    // false: damaged or not saved
    bool feed(std::string_view data);
    bool notSaved() const { return m_notSaved; }
    // Only the index is not saved yet
    bool isComplete() const { return m_isIndex && m_left == 0; }

private:
    bool saved(bool ok);
    bool begin(); // the file of m_line
    bool saveIndex();

    database::Loader::Store m_store;
    std::string m_line;     // the head, or name and size
    bool m_started = false; // the head is there
    bool m_inFile = false, m_isIndex = false, m_notSaved = false;
    std::string m_index;
    std::size_t m_left = 0; // of the file
};

} // namespace osc::tigerdb
#endif // OSC_DATA_BRANCH

#endif // OSC_TIGERPACK_H

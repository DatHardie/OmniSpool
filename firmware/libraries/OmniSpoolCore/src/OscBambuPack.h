#ifndef OSC_BAMBUPACK_H
#define OSC_BAMBUPACK_H

#include "OscBambu.h"

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

// All Bambu Lab dumps in one file, tools/parsers/bambu.py
// Head, index as JSON, dumps sorted by UID
// Keys that follow from the UID are 00
namespace osc::bambu {

struct PackHead
{
    static constexpr std::size_t Size = 36;

    std::string date; // of the source
    std::size_t indexSize = 0, count = 0;

    // {"materials": {material: {"type / color": [UID, ...]}}}
    static constexpr std::size_t indexAt() { return Size; }
    std::size_t dumpAt(std::size_t number) const { return Size + indexSize + number * DumpSize; }

    static constexpr std::size_t DumpSize = std::size_t(Dump::BlockCount * Dump::BlockSize);
};
// false: no such file
bool parsePackHead(std::string_view start, PackHead *out);

#if OSC_DATA_PROJECTS
// Start of the file; date: 20 characters
std::string packHead(const std::string &date, const std::string &index, std::size_t count);
#endif

// Part of the file; false: not readable
using ReadAt = std::function<bool(std::size_t at, std::size_t size, Bytes *out)>;
// Kept: not readable
Found findInPack(const PackHead &head, const ReadAt &read, const std::string &uid, Dump *dump);

} // namespace osc::bambu

#endif // OSC_BAMBUPACK_H

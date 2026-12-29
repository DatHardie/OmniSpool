#include "OscBambuPack.h"

#include <cstdint>

namespace osc::bambu {
namespace {

constexpr std::string_view Magic = "OSBAMBU1";
constexpr std::size_t DateSize = 20, UidSize = 4;
constexpr std::size_t MaxIndex = 1024 * 1024, MaxDumps = 65535;

std::size_t number(std::string_view bytes)
{
    std::uint32_t value = 0;
    for (std::size_t i = 4; i-- > 0;)
        value = value << 8 | static_cast<unsigned char>(bytes[i]);
    return value;
}

} // namespace

bool parsePackHead(std::string_view start, PackHead *out)
{
    if (start.size() < PackHead::Size || start.substr(0, Magic.size()) != Magic)
        return false;
    out->date = std::string(start.substr(Magic.size(), DateSize));
    out->indexSize = number(start.substr(Magic.size() + DateSize, 4));
    out->count = number(start.substr(Magic.size() + DateSize + 4, 4));
    return out->indexSize <= MaxIndex && out->count <= MaxDumps;
}

#if OSC_DATA_PROJECTS
std::string packHead(const std::string &date, const std::string &index, std::size_t count)
{
    std::string out = std::string(Magic) + date;
    for (const std::size_t n : {index.size(), count}) {
        for (int shift = 0; shift < 32; shift += 8)
            out += char(n >> shift & 0xFF);
    }
    return out + index;
}
#endif // OSC_DATA_PROJECTS

Found findInPack(const PackHead &head, const ReadAt &read, const std::string &uid, Dump *dump)
{
    Bytes wanted;
    if (!isCloneUid(uid) || !fromHex(uid, &wanted))
        return Found::None;
    std::size_t from = 0, to = head.count;
    while (from < to) {
        const std::size_t middle = from + (to - from) / 2;
        Bytes here;
        if (!read(head.dumpAt(middle), UidSize, &here) || here.size() != UidSize)
            return Found::Kept;
        // Bytes compare unsigned in std::string
        const int order = here.compare(wanted);
        if (order == 0) {
            Dump found;
            found.uid = toHex(wanted);
            if (!read(head.dumpAt(middle), PackHead::DumpSize, &found.data) || !found.isValid())
                return Found::Kept;
            *dump = std::move(found);
            return Found::Dump;
        }
        order < 0 ? from = middle + 1 : to = middle;
    }
    return Found::None;
}

} // namespace osc::bambu

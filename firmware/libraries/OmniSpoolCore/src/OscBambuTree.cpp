#include "OscBambuTree.h"

#if OSC_DATA_PROJECTS
#include "OscBambu.h"

#include <algorithm>

namespace osc::bambu {
namespace {

constexpr std::size_t FoldersPerStep = 256;
constexpr std::size_t MaxFolders = 65535, MaxUids = 65535, MaxNames = 256 * 1024;
constexpr std::string_view End = "-dump.bin";
constexpr std::size_t DumpSize = std::size_t(Dump::BlockCount * Dump::BlockSize);

// "0308411C" or "1E3F3072 - 250g"; false: another name
bool uidFrom(std::string_view folder, std::uint32_t *uid)
{
    *uid = 0;
    if (folder.size() < 8 || (folder.size() > 8 && folder[8] != ' '))
        return false;
    for (const char c : folder.substr(0, 8)) {
        const int digit = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
        if (digit < 0)
            return false;
        *uid = *uid << 4 | std::uint32_t(digit);
    }
    return true;
}

} // namespace

DumpTree::Step DumpTree::step()
{
    const std::vector<std::string> &folders = m_files.folders();
    m_failed = m_failed || folders.size() > MaxFolders;
    for (std::size_t i = 0; i < FoldersPerStep && m_next < folders.size() && !m_failed; ++i)
        m_failed = !addFolder(folders[m_next++]);
    if (!m_failed && m_next < folders.size())
        return Step::More;
    m_known = {};
    m_failed = m_failed || m_uids.empty();
    return m_failed ? Step::Failed : Step::Done;
}

bool DumpTree::addFolder(const std::string &path)
{
    std::string_view names[3], rest = path;
    for (std::string_view &name : names) {
        const std::size_t slash = rest.find('/');
        name = rest.substr(0, slash);
        rest.remove_prefix(slash == std::string_view::npos ? rest.size() : slash + 1);
    }
    if (names[2].empty())
        return true;
    std::uint32_t uid = 0;
    if (uidFrom(rest.substr(rest.rfind('/') + 1), &uid)) // npos + 1: 0
        return addUid(names, uid);
    // Few: the dump tells it
    bool good = true;
    return m_files.each(path, [&](std::string_view name, std::string *content) {
        const bool isDump = name.size() > End.size() && name.substr(name.size() - End.size()) == End && content->size() == DumpSize;
        for (std::size_t i = 0; i < 4 && isDump; ++i)
            uid = uid << 8 | static_cast<unsigned char>((*content)[i]);
        good = !isDump || addUid(names, uid);
        return good;
    }) && good;
}

// false: there already
bool DumpTree::isNew(std::uint32_t uid)
{
    const auto add = [this](std::uint32_t number) {
        std::size_t place = (number * 2654435761U >> 12) & (m_known.size() - 1);
        while (m_known[place] != 0 && m_known[place] != number)
            place = (place + 1) & (m_known.size() - 1);
        const bool free = m_known[place] == 0;
        m_known[place] = number;
        return free;
    };
    // Never more than half full
    if (m_uids.size() >= m_known.size() / 2) {
        m_known.assign(std::max<std::size_t>(m_known.size() * 2, 1024), 0);
        for (const std::uint32_t known : m_uids)
            add(known);
    }
    return add(uid);
}

bool DumpTree::addUid(const std::string_view (&names)[3], std::uint32_t uid)
{
    if (uid == 0 || !isNew(uid))
        return true; // the first path counts
    // A new name also starts all tables below
    std::vector<Node> *const tables[] = {&m_materials, &m_types, &m_colors};
    bool differs = false;
    for (std::size_t i = 0; i < 3; ++i) {
        std::vector<Node> &table = *tables[i];
        differs = differs || table.empty() || names[i] != name(table.back());
        if (!differs)
            continue;
        const std::size_t children = i < 2 ? tables[i + 1]->size() : m_uids.size();
        table.push_back({std::uint32_t(m_names.size()), std::uint32_t(children), 0});
        m_names.append(names[i]).push_back('\0');
        if (i > 0)
            ++tables[i - 1]->back().count;
    }
    m_uids.push_back(uid);
    ++m_colors.back().count;
    return m_names.size() <= MaxNames && m_uids.size() <= MaxUids;
}

std::string DumpTree::uid(std::size_t index) const
{
    Bytes bytes;
    for (int shift = 24; shift >= 0; shift -= 8)
        bytes += static_cast<char>(m_uids[index] >> shift & 0xFF);
    return toHex(bytes);
}

} // namespace osc::bambu
#endif // OSC_DATA_PROJECTS

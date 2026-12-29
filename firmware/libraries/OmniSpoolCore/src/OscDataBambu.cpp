#include "OscDataProjects.h"

#if OSC_DATA_PROJECTS
#include "OscBambuPack.h"
#include "OscSha256.h"
#include "OscTree.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <cstdio>
#include <deque>

// Bambu-Lab-RFID-Library into bambu_dumps.bin
// Step by step as tools/parsers/bambu.py
namespace osc::database {
namespace {

using bambu::Dump;
using bambu::PackHead;

constexpr std::size_t DumpsPerStep = 32;

// Text of Python's json, ASCII only
std::string asciiQuoted(std::string_view text)
{
    std::string out = "\"";
    const auto unit = [&out](unsigned code) {
        char hex[8];
        std::snprintf(hex, sizeof hex, "\\u%04x", code & 0xFFFFU);
        out += hex;
    };
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text[i]);
        if (c == '"' || c == '\\') {
            out += '\\';
            out += char(c);
        } else if (c >= ' ' && c < 0x7F) {
            out += char(c);
        } else if (c < 0x80) {
            unit(c); // names of files, no \n
        } else {
            const std::size_t more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
            char32_t code = c & (0x3F >> more);
            for (std::size_t k = 0; k < more && i + 1 < text.size(); ++k)
                code = code << 6 | (static_cast<unsigned char>(text[++i]) & 0x3F);
            if (code >= 0x10000)
                unit(0xD800 + unsigned((code - 0x10000) >> 10));
            unit(code >= 0x10000 ? 0xDC00 + unsigned(code & 0x3FF) : unsigned(code));
        }
    }
    return out + '"';
}

std::uint32_t numberOf(std::string_view uid)
{
    std::uint32_t n = 0;
    for (std::size_t i = 0; i < 4; ++i)
        n = n << 8 | static_cast<unsigned char>(uid[i]);
    return n;
}

class BambuConverter : public Converter
{
public:
    // <material>/<name>/<color>/[<more>/]*-dump.json, nothing hidden
    bool wants(std::string_view path) const override
    {
        constexpr std::string_view End = "-dump.json";
        if (path.size() < End.size() || path.substr(path.size() - End.size()) != End)
            return false;
        std::size_t folders = 0;
        for (std::size_t slash = path.find('/'), at = 0; slash != std::string_view::npos; slash = path.find('/', at)) {
            if (path[at] == '.')
                return false;
            ++folders;
            at = slash + 1;
        }
        return folders >= 3;
    }

    // Unreadable ones are left out
    bool take(std::string_view path, std::string *content) override
    {
        Dump dump;
        if (!m_tree.parseJson(content) || !read(&dump))
            return true;
        dump.dropDerivedKeys(hmacSha256);
        std::size_t color = 0; // end of the third folder
        for (int i = 0; i < 3; ++i)
            color = path.find('/', color + 1);
        const std::size_t below = path.rfind('/');
        Item item;
        item.color = m_colors.add(path.substr(0, color));
        item.uid = numberOf(dump.data);
        if (item.color == m_names.size()) {
            m_names.push_back(m_texts.keep(path.substr(0, color)));
            m_first.push_back(m_texts.keep(dump.data).data());
        }
        if (below > color)
            item.folder = m_texts.keep(folderKey(path.substr(color + 1, below - color - 1)));
        // Only blocks that differ: a third of all
        std::string blocks(8, '\0');
        const char *first = m_first[item.color];
        for (std::size_t b = 0; b < std::size_t(Dump::BlockCount); ++b) {
            const std::size_t at = b * Dump::BlockSize;
            if (std::memcmp(dump.data.data() + at, first + at, Dump::BlockSize) == 0)
                continue;
            blocks[b / 8] = char(blocks[b / 8] | 1 << b % 8);
            blocks.append(dump.data, at, Dump::BlockSize);
        }
        item.blocks = m_texts.keep(blocks).data();
        m_items.push_back(item);
        return true;
    }

    std::size_t finish(const std::string &date, const std::string &) override
    {
        // In the order of os.walk
        const std::vector<std::uint32_t> places = m_colors.places();
        std::vector<std::uint32_t> walk(m_items.size());
        for (std::size_t i = 0; i < walk.size(); ++i)
            walk[i] = std::uint32_t(i);
        std::sort(walk.begin(), walk.end(), [&](std::uint32_t a, std::uint32_t b) {
            const Item &x = m_items[a], &y = m_items[b];
            const int folder = x.folder.compare(y.folder);
            return x.color != y.color ? places[x.color] < places[y.color] : folder != 0 ? folder < 0 : a < b;
        });
        // The first one of a UID counts
        std::vector<bool> used(walk.size());
        m_order.resize(walk.size());
        for (std::size_t i = 0; i < walk.size(); ++i)
            m_order[i] = std::uint32_t(i); // place in walk
        const auto uidAt = [&](std::uint32_t place) { return m_items[walk[place]].uid; };
        std::sort(m_order.begin(), m_order.end(), [&](std::uint32_t a, std::uint32_t b) {
            return uidAt(a) != uidAt(b) ? uidAt(a) < uidAt(b) : a < b;
        });
        m_order.erase(std::unique(m_order.begin(), m_order.end(),
                                  [&](std::uint32_t a, std::uint32_t b) { return uidAt(a) == uidAt(b); }),
                      m_order.end());
        for (std::uint32_t &place : m_order) {
            used[place] = true;
            place = walk[place];
        }
        m_head = bambu::packHead(date, indexOf(walk, used), m_order.size());
        return m_order.empty() ? 0 : 1 + (m_order.size() + DumpsPerStep - 1) / DumpsPerStep;
    }

    void step(std::size_t number, std::string *out) override
    {
        if (number == 0) {
            *out += m_head;
            m_head = {};
            return;
        }
        const std::size_t end = std::min(number * DumpsPerStep, m_order.size());
        for (std::size_t i = (number - 1) * DumpsPerStep; i < end; ++i) {
            const Item &item = m_items[m_order[i]];
            const std::size_t start = out->size();
            out->append(m_first[item.color], PackHead::DumpSize);
            const char *block = item.blocks + 8;
            for (std::size_t b = 0; b < std::size_t(Dump::BlockCount); ++b) {
                if (!(item.blocks[b / 8] >> b % 8 & 1))
                    continue;
                out->replace(start + b * Dump::BlockSize, Dump::BlockSize, block, Dump::BlockSize);
                block += Dump::BlockSize;
            }
        }
    }

    std::size_t kept() const override { return m_texts.bytes(); }

private:
    struct Item
    {
        std::uint32_t uid = 0, color = 0;
        std::string_view folder;      // below the color, '/' as NUL
        const char *blocks = nullptr; // which, then what differs
    };

    static std::string folderKey(std::string_view path)
    {
        std::string key(path);
        std::replace(key.begin(), key.end(), '/', '\0');
        return key;
    }

    bool read(Dump *dump) const
    {
        const Tree::Value card = m_tree.root()["Card"], blocks = m_tree.root()["blocks"], uid = card["UID"];
        if (!uid.isString() || !bambu::isCloneUid(std::string(uid.text())) || !blocks.isMap())
            return false;
        // One pass and no copies: they are many
        std::array<std::string_view, Dump::BlockCount> found;
        for (Tree::Value v = blocks.first(); v; v = v.next()) {
            const std::string_view key = v.key();
            std::size_t n = key.empty() || key.size() > 2 || (key[0] == '0' && key.size() > 1) ? found.size() : 0;
            for (const char c : key.substr(0, 2))
                n = c >= '0' && c <= '9' ? n * 10 + std::size_t(c - '0') : found.size();
            if (n < found.size())
                found[n] = v.isString() ? v.text() : std::string_view();
        }
        std::string hex;
        hex.reserve(found.size() * 2 * Dump::BlockSize);
        for (const std::string_view block : found) {
            if (block.size() != 2 * Dump::BlockSize)
                return false;
            hex += block;
        }
        dump->uid = uid.text();
        Bytes bytes;
        // The program finds it by block 0
        return fromHex(hex, &dump->data) && fromHex(dump->uid, &bytes) && dump->data.compare(0, 4, bytes) == 0;
    }

    // {"materials":{MATERIAL:{"NAME / COLOR":[UID,...]}}}
    std::string indexOf(const std::vector<std::uint32_t> &walk, const std::vector<bool> &used) const
    {
        std::string out = "{\"materials\":{";
        std::string_view material;
        std::size_t color = m_names.size();
        for (std::size_t i = 0; i < walk.size(); ++i) {
            if (!used[i])
                continue;
            const Item &item = m_items[walk[i]];
            if (item.color != color) {
                const std::string_view name = m_names[item.color];
                const std::size_t a = name.find('/'), b = name.find('/', a + 1);
                if (color != m_names.size())
                    out += material == name.substr(0, a) ? "]," : "]},";
                if (color == m_names.size() || material != name.substr(0, a))
                    out += asciiQuoted(name.substr(0, a)) + ":{";
                material = name.substr(0, a);
                color = item.color;
                out += asciiQuoted(std::string(name.substr(a + 1, b - a - 1)) + " / " + std::string(name.substr(b + 1))) + ":[";
            } else {
                out += ',';
            }
            char uid[12];
            std::snprintf(uid, sizeof uid, "\"%08lX\"", static_cast<unsigned long>(item.uid));
            out += uid;
        }
        return out + "]}}}";
    }

    TextStore m_texts;
    Tree m_tree;
    Folders m_colors;
    std::vector<std::string_view> m_names; // by number of m_colors
    std::vector<const char *> m_first;     // its first dump, whole
    std::deque<Item> m_items;
    std::vector<std::uint32_t> m_order; // by UID
    std::string m_head;                 // with the index
};

} // namespace

std::unique_ptr<Converter> bambuConverter()
{
    return std::make_unique<BambuConverter>();
}

} // namespace osc::database
#endif // OSC_DATA_PROJECTS

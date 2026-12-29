#include "OscGit.h"

#if OSC_DATA_PROJECTS
#include "OscTar.h"

#include <algorithm>
#include <cstdio>
#include <utility>

namespace osc::git {
namespace {

constexpr std::string_view MainRef = "refs/heads/main";

// A line with its length before it
std::string packet(std::string_view text)
{
    char size[8];
    std::snprintf(size, sizeof size, "%04x", unsigned(text.size() + 4));
    return size + std::string(text);
}

int digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

// Four digits; false: none
bool sizeFrom(std::string_view text, std::size_t *out)
{
    std::size_t size = 0;
    for (const char c : text.substr(0, 4)) {
        if (digit(c) < 0)
            return false;
        size = size * 16 + std::size_t(digit(c));
    }
    *out = size;
    return text.size() >= 4;
}

bool idFrom(std::string_view hex, Id *out)
{
    if (hex.size() < 2 * out->size())
        return false;
    for (std::size_t i = 0; i < out->size(); ++i) {
        const int high = digit(hex[2 * i]), low = digit(hex[2 * i + 1]);
        if (high < 0 || low < 0)
            return false;
        (*out)[i] = char(high << 4 | low);
    }
    return true;
}

bool startsWith(std::string_view text, std::string_view start)
{
    return text.substr(0, start.size()) == start;
}

} // namespace

Sha1 idOf(Type type, std::size_t size)
{
    char head[32]; // written from its end
    std::size_t at = sizeof head;
    head[--at] = '\0';
    do
        head[--at] = char('0' + size % 10);
    while ((size /= 10) > 0);
    Sha1 sum;
    sum.add(type == Type::Commit ? "commit " : type == Type::Tree ? "tree " : "blob ");
    sum.add({head + at, sizeof head - at});
    return sum;
}

Id idOf(Type type, std::string_view content)
{
    Sha1 sum = idOf(type, content.size());
    sum.add(content);
    return sum.result();
}

std::string toHex(std::string_view id)
{
    constexpr char Digits[] = "0123456789abcdef";
    std::string hex;
    for (const char c : id) {
        hex += Digits[static_cast<unsigned char>(c) >> 4];
        hex += Digits[c & 15];
    }
    return hex;
}

// ---- Requests

std::string mainRequest()
{
    return packet("command=ls-refs") + "0001" + packet("ref-prefix " + std::string(MainRef)) + "0000";
}

bool mainFrom(std::string_view answer, Id *commit)
{
    std::size_t size = 0;
    while (sizeFrom(answer, &size) && size > 4 && size <= answer.size()) {
        std::string_view line = answer.substr(4, size - 4);
        answer.remove_prefix(size);
        if (line.back() == '\n')
            line.remove_suffix(1);
        // Others may start with the same name
        if (line.size() == 41 + MainRef.size() && line[40] == ' ' && line.substr(41) == MainRef)
            return idFrom(line, commit);
    }
    return false;
}

std::string fetchRequest(const std::vector<std::string_view> &ids, Without without)
{
    std::string body = packet("command=fetch") + "0001" + packet("no-progress");
    if (without != Without::Nothing) // starts at a commit or tree
        body += packet("deepen 1") + packet(without == Without::Blobs ? "filter blob:none" : "filter tree:0");
    body.reserve(body.size() + ids.size() * 50 + 13);
    for (const std::string_view id : ids)
        body += "0032want " + toHex(id) + '\n';
    return body + packet("done\n") + "0000";
}

// ---- Objects

bool parseCommit(std::string_view content, Commit *out)
{
    if (!startsWith(content, "tree ") || !idFrom(content.substr(5), &out->tree))
        return false;
    const std::string_view head = content.substr(0, content.find("\n\n"));
    const std::size_t at = head.find("\ncommitter ");
    if (at == std::string_view::npos)
        return false;
    // committer NAME <MAIL> SECONDS ZONE
    const std::string_view line = head.substr(at + 1, head.find('\n', at + 1) - at - 1);
    std::size_t digits = line.rfind("> ");
    if (digits == std::string_view::npos)
        return false;
    std::int64_t seconds = 0;
    std::size_t count = 0;
    for (digits += 2; digits < line.size() && line[digits] >= '0' && line[digits] <= '9' && count < 11; ++digits, ++count)
        seconds = seconds * 10 + (line[digits] - '0');
    out->date = utcText(seconds);
    return count > 0 && digits < line.size() && line[digits] == ' ';
}

bool eachEntry(std::string_view tree, const std::function<void(const TreeEntry &)> &take)
{
    while (!tree.empty()) {
        const std::size_t blank = tree.find(' '), end = tree.find('\0');
        if (blank == std::string_view::npos || end == std::string_view::npos || blank > end
            || tree.size() - end - 1 < std::tuple_size<Id>::value)
            return false;
        const std::string_view mode = tree.substr(0, blank);
        TreeEntry entry;
        entry.isFolder = mode == "40000";
        entry.name = tree.substr(blank + 1, end - blank - 1);
        entry.id = tree.substr(end + 1, std::tuple_size<Id>::value);
        if (entry.isFolder || startsWith(mode, "100"))
            take(entry);
        tree.remove_prefix(end + 1 + entry.id.size());
    }
    return true;
}

bool applyDelta(std::string_view base, std::string_view delta, std::size_t most, std::string *out)
{
    bool good = true;
    const auto next = [&]() -> unsigned {
        good = good && !delta.empty();
        const unsigned byte = good ? static_cast<unsigned char>(delta[0]) : 0;
        delta.remove_prefix(good ? 1 : 0);
        return byte;
    };
    const auto number = [&] {
        std::uint64_t value = 0;
        unsigned byte = 128;
        for (int bits = 0; byte & 128 && bits < 35; bits += 7) {
            byte = next();
            value |= std::uint64_t(byte & 127) << bits;
        }
        return value;
    };
    const std::uint64_t from = number(), size = number();
    if (!good || from != base.size() || size > most)
        return false;
    out->clear();
    out->reserve(std::size_t(size));
    while (good && !delta.empty()) {
        const unsigned what = next();
        std::string_view piece;
        if (what & 128) { // a part of base
            std::size_t at = 0, count = 0;
            for (int i = 0; i < 4; ++i)
                at |= what >> i & 1 ? std::size_t(next()) << 8 * i : 0;
            for (int i = 0; i < 3; ++i)
                count |= what >> (4 + i) & 1 ? std::size_t(next()) << 8 * i : 0;
            count = count ? count : 0x10000;
            if (at > base.size() || count > base.size() - at)
                return false;
            piece = base.substr(at, count);
        } else { // new bytes
            if (what == 0 || what > delta.size())
                return false;
            piece = delta.substr(0, what);
            delta.remove_prefix(what);
        }
        if (piece.size() > size - out->size())
            return false;
        out->append(piece);
    }
    return good && out->size() == size;
}

// ---- Answer

Answer::Answer(Unpacker *unpacker, std::size_t most, Take take) : m_unpacker(unpacker), m_most(most), m_take(std::move(take)) {}

bool Answer::feed(const char *data, std::size_t size)
{
    while (size > 0 && m_state != State::Bad) {
        std::size_t used = 1;
        if (m_left == 0) { // four digits
            m_line += *data;
            std::size_t next = 0;
            if (m_line.size() == 4) {
                if (!sizeFrom(m_line, &next))
                    m_state = State::Bad;
                m_line.clear();
                m_band = 0;
                m_left = next > 4 ? next - 4 : 0; // less: only a mark
            }
        } else if (m_inPack && m_band == 0) {
            m_band = *data;
            --m_left;
            if (m_band != 1 && m_band != 2) // 3: an error of the server
                m_state = State::Bad;
        } else {
            used = std::min(size, m_left);
            m_left -= used;
            if (!m_inPack) {
                m_line.append(data, used);
                if (m_left == 0 && !line())
                    m_state = State::Bad;
            } else if (m_band == 1 && !pack(data, used)) {
                m_state = State::Bad;
            }
        }
        data += used;
        size -= used;
    }
    return m_state != State::Bad;
}

// Names of sections and their lines
bool Answer::line()
{
    m_inPack = m_line == "packfile\n" || m_line == "packfile";
    const bool good = !startsWith(m_line, "ERR ");
    m_line.clear();
    return good;
}

bool Answer::pack(const char *data, std::size_t size)
{
    while (size > 0 && m_state != State::End) { // then its check sum
        std::size_t used = 1;
        const auto byte = static_cast<unsigned char>(*data);
        switch (m_state) {
        case State::Head: // PACK, version, number of objects
            m_head += *data;
            if (m_head.size() == 12) {
                if (!startsWith(m_head, "PACK"))
                    return false;
                for (std::size_t i = 8; i < 12; ++i)
                    m_objects = m_objects << 8 | static_cast<unsigned char>(m_head[i]);
                m_state = m_objects ? State::Size : State::End;
                m_head.clear();
            }
            break;
        case State::Size: // type, then 4 and more times 7 bits
            if (m_bits == 0) {
                m_object.type = Type(byte >> 4 & 7);
                m_size = byte & 15;
                m_bits = 4;
            } else {
                m_size |= std::uint64_t(byte & 127) << m_bits;
                m_bits += 7;
            }
            if (m_bits > 40 || m_size > m_most)
                return false;
            if (!(byte & 128) && !begin())
                return false;
            break;
        case State::Base:
            m_head += *data;
            if (m_head.size() == m_object.base.size()) {
                std::copy(m_head.begin(), m_head.end(), m_object.base.begin());
                m_head.clear();
                m_state = State::Content;
            }
            break;
        case State::Content:
            if (!m_unpacker->feed(data, size))
                return false;
            used = m_unpacker->isComplete() ? m_unpacker->used() : size;
            if (m_unpacker->isComplete() && !ended())
                return false;
            break;
        case State::End:
        case State::Bad:
            break;
        }
        data += used;
        size -= used;
    }
    return true;
}

bool Answer::begin()
{
    m_bits = 0;
    m_state = m_object.type == Type::Delta ? State::Base : State::Content;
    m_object.content.clear();
    m_object.content.reserve(std::size_t(m_size));
    m_unpacker->start(Unpacker::Format::Zlib, [this](const char *data, std::size_t size) {
        if (size > m_size - m_object.content.size())
            return false;
        m_object.content.append(data, size);
        return true;
    });
    // 4: tag, 6: a delta nobody asked for
    return m_object.type == Type::Commit || m_object.type == Type::Tree || m_object.type == Type::Blob
           || m_object.type == Type::Delta;
}

bool Answer::ended()
{
    m_state = --m_objects ? State::Size : State::End;
    return m_object.content.size() == m_size && m_take(&m_object);
}

} // namespace osc::git
#endif // OSC_DATA_PROJECTS

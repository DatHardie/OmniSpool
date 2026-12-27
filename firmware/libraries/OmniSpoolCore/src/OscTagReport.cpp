#include "OscTagReport.h"

#if OSC_FEATURE_TAG_REPORT

#include "OscMfc.h"
#include "OscNdef.h"
#include "OscProtocol.h"
#include "OscTagKeys.h"
#include "OscType5.h"

#include <algorithm>

namespace osc::tagreport {

namespace {

Text plain(const char *pattern)
{
    return Text("", pattern);
}

std::string hexSpaced(const Bytes &bytes)
{
    const std::string hex = toHex(bytes);
    std::string out;
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        if (i)
            out += ' ';
        out += hex.substr(i, 2);
    }
    return out;
}

// Characters of UTF-8, not bytes
int width(const std::string &text)
{
    int n = 0;
    for (const unsigned char c : text)
        n += (c & 0xC0) != 0x80;
    return n;
}

std::string padRight(const std::string &text, int to)
{
    const int missing = to - width(text);
    return missing > 0 ? text + std::string(std::size_t(missing), ' ') : text;
}

std::string padLeft(const std::string &text, int to)
{
    const int missing = to - width(text);
    return missing > 0 ? std::string(std::size_t(missing), ' ') + text : text;
}

// Bambu and dump keys differ per sector
bool perSector(const tagkeys::Key &key)
{
    return key.source == tagkeys::Source::Bambu || key.source == tagkeys::Source::Dump;
}

Text keyText(const tagkeys::Key &key, bool range)
{
    // Never print a saved password
    if (key.source == tagkeys::Source::Password)
        return tagkeys::sourceName(key.source);
    const Text value = range && perSector(key) ? OSC_TR("taganalysis", "per sector") : plain("%1").arg(toHex(key.key));
    return plain("%1 (%2)").arg(value).arg(tagkeys::sourceName(key.source));
}

bool sameKey(const tagkeys::Key &a, const tagkeys::Key &b)
{
    return a.source == b.source && (a.key == b.key || perSector(a));
}

// Neighbouring sectors that read alike
bool sameRow(const taganalysis::Sector &a, const taganalysis::Sector &b)
{
    return a.opened() == b.opened() && sameKey(a.keyA, b.keyA) && sameKey(a.keyB, b.keyB)
           && a.keyB.isEmpty() == b.keyB.isEmpty() && a.access == b.access;
}

Text accessText(const Bytes &access, const std::string &indent)
{
    mfc::Conditions c;
    if (!mfc::decodeAccess(access, &c))
        return OSC_TR("taganalysis", "invalid");
    Text data;
    if (c[0] == c[1] && c[1] == c[2]) {
        data = mfc::dataAccessText(c[0]);
    } else {
        std::vector<Text> blocks;
        for (int i = 0; i < 3; ++i)
            blocks.push_back(OSC_TR("taganalysis", "block %1: %2").arg(i).arg(mfc::dataAccessText(c[i])));
        data = plain("%1; %2; %3").arg(blocks[0]).arg(blocks[1]).arg(blocks[2]);
    }
    return plain("%1\n%2%3")
        .arg(OSC_TR("taganalysis", "data: %1").arg(data))
        .arg(indent)
        .arg(OSC_TR("taganalysis", "trailer: %1").arg(mfc::trailerAccessText(c[3])));
}

std::vector<std::string> classicTable(const taganalysis::Report &report, const Text::Translator &translate)
{
    const auto show = [&translate](const Text &text) { return text.render(translate); };
    std::vector<std::vector<std::string>> rows;
    std::vector<Bytes> accessSeen;
    for (std::size_t i = 0; i < report.sectors.size();) {
        const taganalysis::Sector &s = report.sectors[i];
        std::size_t last = i;
        while (last + 1 < report.sectors.size() && sameRow(s, report.sectors[last + 1]))
            ++last;
        std::vector<int> range;
        for (std::size_t k = i; k <= last; ++k)
            range.push_back(report.sectors[k].index);
        if (!s.opened()) {
            rows.push_back({taganalysis::sectorList(range), show(OSC_TR("taganalysis", "no known key fits"))});
        } else {
            const bool many = range.size() > 1;
            const std::string keyB = s.keyB.isEmpty() ? show(OSC_TR("taganalysis", "unknown")) : show(keyText(s.keyB, many));
            const std::string access = s.access.empty() ? std::string("-") : toHex(s.access);
            rows.push_back({taganalysis::sectorList(range), show(keyText(s.keyA, many)), keyB, access});
            if (!s.access.empty() && std::find(accessSeen.begin(), accessSeen.end(), s.access) == accessSeen.end())
                accessSeen.push_back(s.access);
        }
        i = last + 1;
    }
    const std::vector<std::string> head{show(OSC_TR("taganalysis", "Sector")), show(OSC_TR("taganalysis", "Key A")),
                                        show(OSC_TR("taganalysis", "Key B")),
                                        show(OSC_TR("taganalysis", "Access bits"))};
    std::vector<int> widths;
    for (std::size_t c = 0; c < head.size(); ++c) {
        int w = width(head[c]);
        for (const std::vector<std::string> &r : rows) {
            if (r.size() == head.size())
                w = std::max(w, width(r[c]));
        }
        widths.push_back(w);
    }
    const auto line = [&widths](const std::vector<std::string> &cells) {
        std::string text;
        for (std::size_t c = 0; c < cells.size(); ++c)
            text += c + 1 < cells.size() ? padRight(cells[c], widths[c] + 2) : cells[c];
        return text;
    };
    std::vector<std::string> out{line(head)};
    for (const std::vector<std::string> &r : rows)
        out.push_back(line(r));
    if (!accessSeen.empty()) {
        out.push_back({});
        out.push_back(show(OSC_TR("taganalysis", "Access bits:")));
        const std::string indent(8, ' ');
        for (const Bytes &a : accessSeen)
            out.push_back(toHex(a) + "  " + show(accessText(a, indent)));
    }
    return out;
}

// Lines of an NDEF message
std::vector<Text> ndefLines(const Bytes &message, bool found)
{
    bool ok = false;
    const std::vector<ndef::Record> records = ndef::decodeMessage(message, &ok);
    if (!found)
        return {OSC_TR("tagreport", "  No NDEF message.")};
    if (!ok)
        return {OSC_TR("tagreport", "  NDEF message (%1 bytes) is empty or damaged.").arg(message.size())};
    std::vector<Text> lines;
    for (const ndef::Record &r : records) {
        lines.push_back(OSC_TR("tagreport", "  NDEF record: TNF %1, type \"%2\", %3 bytes")
                            .arg(r.tnf)
                            .arg(std::string(r.type))
                            .arg(r.payload.size()));
    }
    return lines;
}

void append(std::vector<Text> *lines, const std::vector<Text> &more)
{
    lines->insert(lines->end(), more.begin(), more.end());
}

bool flag(const JsonObject &object, const char *key)
{
    const JsonValue v = jsonValue(object, key);
    return v.kind == JsonValue::Kind::Bool && v.text == "true";
}

} // namespace

std::vector<Field> summary(const taganalysis::Report &report)
{
    using taganalysis::Family;
    if (!report.identity.isValid())
        return {{OSC_TR("taganalysis", "Chip:"), {taganalysis::noTagText()}}};
    std::vector<Field> out{{OSC_TR("taganalysis", "Chip:"), {tagid::describe(report.identity)}}};
    const Text origin = tagid::originWarning(report.identity);
    if (!origin.isEmpty())
        out.front().lines.push_back(origin);
    if (report.family == Family::Classic)
        out.push_back({OSC_TR("taganalysis", "Magic:"), tagid::magicDescriptions(report.identity)});
    Text content = taganalysis::contentName(report.content);
    if (!report.contentDetail.isEmpty())
        content = plain("%1 (%2)").arg(taganalysis::contentName(report.content)).arg(report.contentDetail);
    out.push_back({OSC_TR("taganalysis", "Content:"), {content}});
    if (report.family == Family::Classic) {
        int opened = 0;
        for (const taganalysis::Sector &s : report.sectors)
            opened += s.opened() ? 1 : 0;
        out.push_back({OSC_TR("taganalysis", "Sectors:"),
                       {OSC_TR("taganalysis", "%1 of %2 open with known keys").arg(opened).arg(report.sectors.size())}});
        Text block0 = OSC_TR("taganalysis", "not checked (needs a reader chip that can test it and a "
                                            "known key A of sector 0)");
        if (report.block0Writable == 1) {
            block0 = OSC_TR("taganalysis", "writable (magic tag)");
        } else if (report.block0Writable == 0) {
            block0 = OSC_TR("taganalysis", "not writable (original chip, sealed or write-once tag; a used Gen 2 tag "
                                           "only after a reset)");
        }
        out.push_back({OSC_TR("taganalysis", "Block 0:"), {block0}});
    } else if (report.family == Family::Ntag) {
        if (!report.ntag.isValid()) {
            out.push_back({OSC_TR("taganalysis", "Memory:"), {OSC_TR("taganalysis", "NTAG memory could not be read.")}});
            return out;
        }
        out.push_back({OSC_TR("taganalysis", "Memory:"), {ntag::describe(report.ntag)}});
        if (report.ntag.isPasswordProtected()) {
            Text password = OSC_TR("taganalysis", "set, the stored password fits");
            if (report.ntagPassword.empty())
                password = OSC_TR("taganalysis", "set, not known to OmniSpool");
            else if (report.ntagPassword == tagkeys::factoryPassword())
                password = OSC_TR("taganalysis", "set, the factory password fits");
            out.push_back({OSC_TR("taganalysis", "Password:"), {password}});
        }
        const Bytes cc = ntag::defaultCc(report.ntag.type);
        if (report.ntag.cc != cc) {
            out.push_back({OSC_TR("taganalysis", "CC:"),
                           {OSC_TR("taganalysis", "%1, delivered as %2").arg(toHex(report.ntag.cc)).arg(toHex(cc))}});
        }
    } else if (report.family == Family::Type5) {
        const type5::Memory &m = report.type5;
        if (!m.isRead()) {
            out.push_back({OSC_TR("taganalysis", "Memory:"), {OSC_TR("taganalysis", "The memory could not be read.")}});
            return out;
        }
        std::vector<Text> lines{OSC_TR("taganalysis", "%1 blocks of %2 bytes").arg(m.blocks.size()).arg(m.blockSize)};
        if (const std::vector<int> locked = m.lockedBlocks(); !locked.empty()) {
            //: %1 = block list
            lines.push_back(OSC_TR("taganalysis", "Locked: %1").arg(taganalysis::sectorList(locked)));
        }
        if (const std::vector<int> closed = m.unreadableBlocks(); !closed.empty()) {
            //: %1 = block list
            lines.push_back(OSC_TR("taganalysis", "Not readable: %1").arg(taganalysis::sectorList(closed)));
        }
        out.push_back({OSC_TR("taganalysis", "Memory:"), lines});
        // ICODE SLIX2 PROTECT PAGE, SL2S2602 Table 30
        const type5::NxpInfo &nxp = m.nxp;
        if (nxp.valid) {
            std::vector<Text> pages;
            int last = int(m.blocks.size()) - 1;
            if (type5::isCounterBlock(report.identity.uid, last))
                --last; // no page protects it
            for (const type5::NxpInfo::Page &p : nxp.pages(last)) {
                if (p.first > p.last || (!p.read && !p.write))
                    continue;
                const std::string range = p.first == p.last ? std::to_string(p.first)
                                                            : std::to_string(p.first) + "–" + std::to_string(p.last);
                if (p.read) {
                    //: %1 = block range
                    pages.push_back(OSC_TR("taganalysis", "blocks %1: read and write need a password").arg(range));
                } else {
                    pages.push_back(OSC_TR("taganalysis", "blocks %1: writing needs a password").arg(range));
                }
            }
            if (pages.empty())
                pages.push_back(OSC_TR("taganalysis", "none"));
            if (nxp.protectionLocked())
                pages.push_back(OSC_TR("taganalysis", "locked for good"));
            out.push_back({OSC_TR("taganalysis", "Password:"), pages});
        }
    } else if (report.wrongType()) {
        const Bytes &b = report.wrongTypeBlock0;
        //: %1 = SAK, %2 = ATQA, both hex
        out.push_back({OSC_TR("taganalysis", "Block 0:"),
                       {OSC_TR("taganalysis", "SAK %1 and ATQA %2 make this MIFARE Classic magic tag claim another "
                                              "type, so readers no longer treat it as MIFARE Classic.")
                            .arg(toHex(slice(b, 5, 1)))
                            .arg(toHex(slice(b, 7, 1) + slice(b, 6, 1)))}});
    } else if (report.type2.empty()) {
        out.push_back({OSC_TR("taganalysis", "Memory:"),
                       {OSC_TR("taganalysis", "Analysis of the memory is implemented for MIFARE "
                                              "Classic, NTAG213/215/216 and NFC-V tags.")}});
    }
    return out;
}

Field resetField(const tagreset::Plan &plan)
{
    Field field{OSC_TR("tagreset", "Reset:"), {}};
    if (!plan.possible()) {
        field.lines.push_back(OSC_TR("tagreset", "not possible"));
        append(&field.lines, plan.blockers);
        return field;
    }
    field.lines.push_back(OSC_TR("tagreset", "possible"));
    append(&field.lines, plan.steps);
    append(&field.lines, plan.keeps);
    return field;
}

std::vector<std::string> describe(const taganalysis::Report &report, const std::vector<Field> &extra,
                                  const Text::Translator &translate)
{
    const auto show = [&translate](const Text &text) { return text.render(translate); };
    std::vector<Field> fields = summary(report);
    fields.insert(fields.end(), extra.begin(), extra.end());
    int labelWidth = 0;
    for (const Field &f : fields)
        labelWidth = std::max(labelWidth, width(show(f.label)));
    const std::string title = show(OSC_TR("taganalysis", "Tag %1").arg(report.identity.uid));
    std::string rule;
    for (int i = std::max(3, 40 - width(title)); i > 0; --i)
        rule += "─";
    std::vector<std::string> out{"── " + title + ' ' + rule};
    for (const Field &f : fields) {
        for (std::size_t i = 0; i < f.lines.size(); ++i)
            out.push_back(padRight(i == 0 ? show(f.label) : std::string(), labelWidth + 2) + show(f.lines[i]));
    }
    if (report.family == taganalysis::Family::Classic && !report.sectors.empty()) {
        out.push_back({});
        const std::vector<std::string> table = classicTable(report, translate);
        out.insert(out.end(), table.begin(), table.end());
    }
    return out;
}

Field modesField(const tagid::Identity &identity)
{
    Field field{OSC_TR("tagreport", "Modes:"), {}};
    for (const tagid::ModeFit &fit : tagid::modes(identity)) {
        const Text fits = fit.possible ? OSC_TR("tagreport", "possible") : OSC_TR("tagreport", "not possible");
        // Without a note no empty brackets
        if (fit.note.isEmpty()) {
            field.lines.push_back(plain("%1: %2").arg(tagid::modeName(fit.mode)).arg(fits));
        } else {
            //: %1 = mode, %2 = possible or not, %3 = note
            field.lines.push_back(OSC_TR("tagreport", "%1: %2 (%3)").arg(tagid::modeName(fit.mode)).arg(fits).arg(fit.note));
        }
    }
    return field;
}

std::vector<Text> tagInfoLines(const tagid::Identity &identity)
{
    const Field modes = modesField(identity);
    std::vector<Text> lines{tagid::describe(identity)};
    for (const Text &line : tagid::magicDescriptions(identity))
        lines.push_back(plain("  %1").arg(line));
    lines.push_back(modes.label);
    for (const Text &line : modes.lines)
        lines.push_back(plain("  %1").arg(line));
    return lines;
}

int scanWritable(const std::vector<JsonObject> &sectors)
{
    int writable = 0;
    for (const JsonObject &s : sectors)
        writable += flag(s, SP_KEY_WRITE) ? 1 : 0;
    return writable;
}

std::vector<Text> scanLines(const std::string &uid, const std::string &type, const std::vector<JsonObject> &sectors)
{
    std::vector<Text> lines{OSC_TR("tagreport", "Scan of tag UID %1, type %2:").arg(uid).arg(type)};
    const auto yes = [](bool value) { return value ? OSC_TR("tagreport", "yes") : OSC_TR("tagreport", "NO"); };
    for (const JsonObject &s : sectors) {
        lines.push_back(OSC_TR("tagreport", "  Sector %1: key %2 (%3), read: %4, write: %5")
                            .arg(padLeft(std::to_string(intAt(s, SP_KEY_SECTOR)), 2))
                            .arg(padLeft(stringAt(s, SP_KEY_KEY), 12))
                            .arg(stringAt(s, SP_KEY_SLOT))
                            .arg(yes(flag(s, SP_KEY_READ)))
                            .arg(yes(flag(s, SP_KEY_WRITE))));
    }
    lines.push_back(OSC_TR("tagreport", "%1 of %2 sectors writable.").arg(scanWritable(sectors)).arg(sectors.size()));
    return lines;
}

std::vector<Text> ntagLines(const ntag::TagInfo &tag)
{
    static const char digits[] = "0123456789abcdef";
    std::vector<Text> lines{ntag::describe(tag)};
    lines.push_back(OSC_TR("tagreport", "  Capability container: %1").arg(hexSpaced(tag.cc)));
    lines.push_back(OSC_TR("tagreport", "  Lock bytes (static, dynamic): %1").arg(hexSpaced(tag.lock)));
    //: ACCESS byte bits of the NTAG configuration (datasheet table 10)
    lines.push_back(OSC_TR("tagreport", "  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)")
                        .arg(tag.auth0)
                        .arg(std::string{digits[(tag.access >> 4) & 0x0F], digits[tag.access & 0x0F]})
                        .arg((tag.access >> 7) & 1)
                        .arg((tag.access >> 6) & 1)
                        .arg(tag.access & 7));
    bool found = false;
    const Bytes message = ndef::findTlvMessage(tag.data, &found);
    append(&lines, ndefLines(message, found));
    // Memory by page, from page 4
    for (std::size_t i = 0; i + 4 <= tag.data.size(); i += 16)
        lines.push_back(plain("  %1: %2").arg(padLeft(std::to_string(4 + i / 4), 3)).arg(hexSpaced(slice(tag.data, i, 16))));
    return lines;
}

std::vector<Text> type5Lines(const taganalysis::Report &report)
{
    std::vector<Text> lines{tagid::describe(report.identity)};
    const type5::Memory &memory = report.type5;
    if (!memory.isRead()) {
        lines.push_back(OSC_TR("tagreport", "  The memory could not be read."));
        return lines;
    }
    bool found = false;
    const Bytes message = type5::ndefMessage(memory.data(report.identity.uid), &found);
    append(&lines, ndefLines(message, found));
    for (std::size_t i = 0; i < memory.blocks.size(); ++i) {
        const type5::Block &b = memory.blocks[i];
        Text line = plain("  %1: %2").arg(padLeft(std::to_string(i), 3));
        if (b.data.empty())
            line.arg(OSC_TR("tagreport", "not readable"));
        else
            line.arg(hexSpaced(b.data));
        if (b.locked == 1)
            line = joined({line, OSC_TR("tagreport", "(locked)")});
        if (type5::isCounterBlock(report.identity.uid, int(i)))
            line = joined({line, OSC_TR("tagreport", "(counter)")});
        lines.push_back(line);
    }
    return lines;
}

std::vector<Text> bambuKeyLines(const std::string &uid, const std::vector<std::string> &keys)
{
    std::vector<Text> lines{OSC_TR("tagreport", "Bambu keys (key A) for UID %1:").arg(uid)};
    for (std::size_t i = 0; i < keys.size(); ++i)
        lines.push_back(OSC_TR("tagreport", "  Sector %1: %2").arg(padLeft(std::to_string(i), 2)).arg(keys[i]));
    return lines;
}

} // namespace osc::tagreport

#endif // OSC_FEATURE_TAG_REPORT

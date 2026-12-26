#include "OscTagAnalysis.h"

#include "OscBambu.h"
#include "OscMfc.h"
#include "OscNdef.h"
#include "OscOpenPrintTag.h"
#include "OscOpenPrintTagPlan.h"
#include "OscOpenSpool.h"
#include "OscProtocol.h"

#include <algorithm>
#include <cstddef>

namespace osc::taganalysis {

namespace {

bool allZero(const Bytes &b)
{
    return std::count(b.begin(), b.end(), '\0') == static_cast<std::ptrdiff_t>(b.size());
}

// NDEF message in the MAD sectors
Bytes classicNdef(const Report &report, bool *found)
{
    *found = false;
    const std::vector<Sector> &s = report.sectors;
    const mfc::Mad mad = directoryOf(report);
    if (!mad.ok || mad.ndefSectors.empty())
        return {};
    Bytes area;
    for (int n : mad.ndefSectors) {
        if (n < 0 || size_t(n) >= s.size() || s[size_t(n)].blocks.empty())
            return {};
        area += mfc::dataArea(s[size_t(n)].blocks, mfc::firstBlock(n));
    }
    return ndef::findTlvMessage(area, found);
}

// Content of an NDEF message
Content ndefContent(const Bytes &message, bool found, const JsonParser &parseJson, Text *detail)
{
    if (!found)
        return Content::Unknown;
    if (message.empty())
        return Content::Empty;
    openspool::Data data;
    Text error;
    if (openspool::fromNdefMessage(message, parseJson, &data, &error)) {
        *detail = Text("", "%1, %2, #%3").arg(data.type).arg(data.brand).arg(data.colorHex);
        return Content::OpenSpool;
    }
    return Content::Ndef;
}

bambu::Dump sectorDump(const Report &report)
{
    bambu::Dump dump;
    dump.uid = report.identity.uid;
    for (const Sector &s : report.sectors)
        dump.data += s.blocks;
    return dump;
}

void evaluateClassic(Report *report, const JsonParser &parseJson)
{
    std::vector<Sector> &sectors = report->sectors;
    int transport = 0, bambu = 0;
    bool dataZero = true;
    for (Sector &s : sectors) {
        s.kind = classify(s);
        transport += s.kind == SectorKind::Transport ? 1 : 0;
        bambu += s.kind == SectorKind::Bambu ? 1 : 0;
        const Bytes data = mfc::dataArea(s.blocks, mfc::firstBlock(s.index));
        const Bytes tail = s.index == 0 ? slice(data, 16) : data;
        if (s.blocks.empty() || !allZero(tail))
            dataZero = false;
    }
    const int n = int(sectors.size());
    if (n > 0 && transport == n && dataZero) {
        report->content = Content::Empty;
        return;
    }
    if (n == 16 && bambu == n) {
        const bambu::Dump dump = sectorDump(*report);
        report->content = Content::Bambu;
        std::string parts;
        for (const std::string &p : {dump.material(), dump.filamentName()}) {
            if (!p.empty())
                parts += (parts.empty() ? "" : " / ") + p;
        }
        report->contentDetail = parts.empty() ? Text() : Text("", "%1").arg(parts);
        return;
    }
    bool found = false;
    const Bytes message = ndefMessage(*report, &found);
    report->content = ndefContent(message, found, parseJson, &report->contentDetail);
    if (report->content == Content::Unknown && transport > 0)
        report->content = Content::Partial;
}

bool evaluateTiger(Report *report)
{
    const Bytes area = tigerArea(*report);
    report->tiger = tiger::parse(area);
    if (report->tiger.kind == tiger::Kind::None)
        return false;
    report->content = Content::TigerTag;
    Bytes uid;
    fromHex(tagid::cleanUid(report->identity.uid), &uid);
    report->tigerSignature = tiger::signature(uid, area);
    if (report->tigerSignature == tiger::Signature::Valid)
        report->contentDetail = OSC_TR("taganalysis", "certified");
    else if (report->tigerSignature == tiger::Signature::Invalid)
        report->contentDetail = OSC_TR("taganalysis", "signature of another tag");
    return true;
}

void evaluateNtag(Report *report, const JsonParser &parseJson)
{
    const ntag::TagInfo &tag = report->ntag;
    // Before NDEF: raw data can look like it
    if (!tag.isValid() || evaluateTiger(report))
        return;
    bool found = false;
    const Bytes message = ndefMessage(*report, &found);
    report->content = ndefContent(message, found, parseJson, &report->contentDetail);
    if (!found && allZero(tag.data))
        report->content = Content::Empty;
}

void evaluateType5(Report *report, const JsonParser &parseJson, const opt::Spec *spec)
{
    if (!report->type5.isRead())
        return;
    const Bytes data = report->type5.data(tagid::cleanUid(report->identity.uid));
    // Damaged data counts, too
    if (opt::parseTag(data).payloadStart > 0) {
        report->content = Content::OpenPrintTag;
        const std::string detail = spec ? opt::summary(*spec, data) : std::string();
        report->contentDetail = detail.empty() ? Text() : Text("", "%1").arg(detail);
        return;
    }
    bool found = false;
    const Bytes message = type5::ndefMessage(data, &found);
    report->content = ndefContent(message, found, parseJson, &report->contentDetail);
    if (!found && !data.empty() && allZero(data) && report->type5.unreadableBlocks().empty())
        report->content = Content::Empty;
}

} // namespace

int Sector::trailerCondition() const
{
    mfc::Conditions c;
    return mfc::decodeAccess(access, &c) ? c[3] : -1;
}

SectorKind classify(const Sector &s)
{
    if (!s.opened())
        return SectorKind::Unread;
    if (s.keyA.key == mfc::transportKey() && s.access == mfc::transportAccess())
        return SectorKind::Transport;
    if (s.keyA.source == tagkeys::Source::Bambu && s.access == Bytes("\x87\x87\x87", 3))
        return SectorKind::Bambu;
    if (s.keyA.key == mfc::madKeyA() && (s.index == 0 || s.index == 16))
        return SectorKind::Mad;
    if (s.keyA.key == mfc::ndefKeyA())
        return SectorKind::Ndef;
    return SectorKind::Other;
}

mfc::Mad directoryOf(const Report &report)
{
    const std::vector<Sector> &s = report.sectors;
    if (s.empty() || s[0].blocks.size() < 48)
        return {};
    const Bytes sector16 = s.size() > 16 && s[16].blocks.size() >= 48 ? s[16].blocks.substr(0, 48) : Bytes();
    return mfc::parseMad(slice(s[0].blocks, 16, 32), sector16);
}

Bytes ndefMessage(const Report &report, bool *found)
{
    *found = false;
    if (report.family == Family::Classic)
        return classicNdef(report, found);
    if (report.family == Family::Ntag && report.ntag.isValid())
        return ndef::findTlvMessage(report.ntag.data, found);
    if (report.family == Family::Type5 && report.type5.isRead())
        return type5::ndefMessage(report.type5.data(tagid::cleanUid(report.identity.uid)), found);
    return {};
}

bambu::Dump bambuDump(const Report &report)
{
    return report.content == Content::Bambu ? sectorDump(report) : bambu::Dump();
}

std::optional<TagProtection> protectionOf(const Report &report)
{
    std::optional<TagProtection> strongest;
    switch (report.family) {
    case Family::Type5:
        // Locked blocks count without OpenPrintTag data, too
        if (report.content != Content::OpenPrintTag && !report.type5.lockedBlocks().empty())
            return TagProtection::Lock;
        return opt::type5Protection(report);
    case Family::Ntag:
        if (report.ntag.isValid())
            strongest = report.ntag.protection();
        break;
    case Family::Classic:
        for (const Sector &s : report.sectors) {
            mfc::Protection found;
            if (s.kind != SectorKind::Ndef || !mfc::protectionOf(s.access, &found))
                continue;
            const TagProtection one = mfc::tagProtection(found);
            strongest = std::max(strongest.value_or(one), one);
        }
        // Opened last: a stop leaves its password
        if (strongest == TagProtection::None
            && std::any_of(report.sectors.begin(), report.sectors.end(), [](const Sector &s) {
                   return s.kind == SectorKind::Mad && s.keyB.source == tagkeys::Source::Password;
               }))
            strongest = TagProtection::Password;
        break;
    case Family::Other:
    case Family::None:
        break;
    }
    return strongest;
}

void evaluate(Report *report, const JsonParser &parseJson, const opt::Spec *spec)
{
    report->content = Content::Unknown;
    report->contentDetail = Text();
    report->tiger = {};
    report->tigerSignature = tiger::Signature::None;
    if (report->family == Family::Classic)
        evaluateClassic(report, parseJson);
    else if (report->family == Family::Ntag)
        evaluateNtag(report, parseJson);
    else if (report->family == Family::Type5)
        evaluateType5(report, parseJson, spec);
    else if (report->family == Family::Other)
        evaluateTiger(report);
}

Bytes tigerArea(const Report &report)
{
    if (report.family == Family::Ntag)
        return slice(report.ntag.data, 0, tiger::TagBytes);
    return slice(report.type2, tiger::FirstPage * tiger::PageBytes, tiger::TagBytes);
}

Bytes ntagDeliveryData(const std::string &type, int bytes)
{
    Bytes head;
    if (type == "NTAG213")
        head = Bytes("\x01\x03\xA0\x0C\x34\x03\x00\xFE", 8); // Table 5
    else if (type == "NTAG215" || type == "NTAG216")
        head = Bytes("\x03\x00\xFE\x00", 4); // Tables 6, 7
    if (head.empty() || bytes < int(head.size()))
        return {};
    return head + Bytes(size_t(bytes) - head.size(), '\0'); // rest undefined: 00
}

Text contentName(Content content)
{
    switch (content) {
    case Content::Unknown:
        return OSC_TR("taganalysis", "unknown");
    case Content::Empty:
        return OSC_TR("taganalysis", "empty");
    case Content::OpenSpool:
        return Text("", "%1").arg("OpenSpool");
    case Content::Ndef:
        return OSC_TR("taganalysis", "other NDEF data");
    case Content::Bambu:
        return Text("", "%1").arg("Bambu Lab");
    case Content::Partial:
        return OSC_TR("taganalysis", "partly in the transport state");
    case Content::OpenPrintTag:
        return Text("", "%1").arg("OpenPrintTag");
    case Content::TigerTag:
        return Text("", "%1").arg("TigerTag");
    }
    return {};
}

std::string sectorList(const std::vector<int> &sectors)
{
    std::string out;
    for (size_t i = 0; i < sectors.size();) {
        size_t last = i;
        while (last + 1 < sectors.size() && sectors[last + 1] == sectors[last] + 1)
            ++last;
        if (!out.empty())
            out += ", ";
        out += std::to_string(sectors[i]);
        if (last != i)
            out += "\xE2\x80\x93" + std::to_string(sectors[last]); // en dash
        i = last + 1;
    }
    return out;
}

int probeAnswer(const Reply &reply)
{
    if (!reply.isOk())
        return -1;
    const JsonValue writable = jsonValue(reply.message, SP_KEY_WRITABLE);
    return writable.kind == JsonValue::Kind::Bool && writable.text == "true" ? 1 : 0;
}

Text noTagText()
{
    return OSC_TR("writecheck", "No tag identified.");
}

Text lockedForGoodText()
{
    return OSC_TR("writecheck", "The tag is locked for good.");
}

Text notReadText()
{
    return OSC_TR("writecheck", "The tag could not be read, not even with the saved passwords.");
}

Text memoryUnreadText()
{
    return OSC_TR("writecheck", "The memory of the tag could not be read.");
}

Text noKeyFitsText()
{
    return OSC_TR("writecheck", "no known key fits.");
}

Text accessUnreadText()
{
    return OSC_TR("tagreset", "the protection could not be read.");
}

Text keyBNeededText()
{
    return OSC_TR("tagreset", "the key for changing the protection is not known.");
}

Text sectorText(const std::vector<int> &sectors, const Text &reason)
{
    //: %1 = sector list, %2 = reason
    return (sectors.size() == 1 ? OSC_TR("writecheck", "Sector %1: %2") : OSC_TR("writecheck", "Sectors %1: %2"))
        .arg(sectorList(sectors))
        .arg(reason);
}

void SectorReasons::add(int sector, const Text &reason)
{
    const std::string key = reason.render();
    auto it = std::find_if(m_groups.begin(), m_groups.end(), [&key](const Group &g) { return g.key == key; });
    if (it == m_groups.end())
        it = m_groups.insert(m_groups.end(), {key, reason, {}});
    it->sectors.insert(std::lower_bound(it->sectors.begin(), it->sectors.end(), sector), sector);
}

std::vector<Text> SectorReasons::list() const
{
    std::vector<Text> out;
    for (const Group &g : m_groups)
        out.push_back(sectorText(g.sectors, g.reason));
    return out;
}

} // namespace osc::taganalysis

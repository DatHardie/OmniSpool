#include "OscOpenPrintTagPlan.h"

#include "OscProtocol.h"
#include "OscTagIdentity.h"
#include "OscType5.h"
#include "OscWriteCheck.h"

#include <algorithm>

namespace osc::opt {

namespace {

using taganalysis::Content;
using taganalysis::Family;
using taganalysis::Report;

constexpr char Protection[] = "write_protection"; // main field

// User memory from block 0
Bytes memoryOf(const Report &report)
{
    return report.type5.data(tagid::cleanUid(report.identity.uid));
}

void append(std::vector<Text> *list, const std::vector<Text> &more)
{
    list->insert(list->end(), more.begin(), more.end());
}

// The value of write_protection after writing
void setProtectionField(const Request &request, const Fields &before, bool wasProtected, bool usable, Fields *main)
{
    const Value old = valueAt(before, Protection);
    const bool marked = textAt(before, Protection, "no") != "no";
    switch (request.protection) {
    case TagProtection::Password:
        (*main)[Protection] = textValue("protect_page_unlockable");
        break;
    case TagProtection::Lock:
        (*main)[Protection] = textValue("irreversible");
        break;
    case TagProtection::None:
        if (wasProtected || marked)
            (*main)[Protection] = textValue("no");
        break;
    case TagProtection::Keep:
        // An emptied main keeps the field
        if (!main->count(Protection) && (request.clear || !usable)) {
            if (old.kind != Value::Kind::Missing)
                (*main)[Protection] = old;
            else if (wasProtected)
                (*main)[Protection] = textValue("protect_page_unlockable");
        }
        break;
    }
    if (request.unprotectOnly && marked)
        (*main)[Protection] = textValue("no");
}

// An empty form field keeps an invalid value
void dropKept(const Request &request, Fields *main, Fields *aux)
{
    for (const std::string &name : request.keepInvalid) {
        Fields &fields = name.compare(0, 4, "aux.") == 0 ? *aux : *main;
        const std::size_t point = name.find('.');
        const auto it = fields.find(point == std::string::npos ? std::string() : name.substr(point + 1));
        if (it != fields.end() && it->second.kind == Value::Kind::Null)
            fields.erase(it);
    }
}

} // namespace

std::optional<TagProtection> type5Protection(const Report &report)
{
    const type5::Memory &memory = report.type5;
    if (report.family != Family::Type5 || !memory.isRead())
        return std::nullopt;
    const Record r = parseTag(memoryOf(report));
    if (r.found) {
        const int end = r.payloadStart + (r.aux.present ? r.aux.offset : r.payloadSize);
        for (std::size_t i = 0; static_cast<int>(i) * memory.blockSize < end && i < memory.blocks.size(); ++i) {
            if (memory.blocks[i].locked == 1)
                return TagProtection::Lock;
        }
    }
    if (memory.nxp.isProtected())
        return TagProtection::Password;
    for (const type5::Block &b : memory.blocks) {
        if (b.locked < 0)
            return std::nullopt;
    }
    return TagProtection::None;
}

Reading read(const Spec &spec, const Report &report)
{
    Reading out;
    const auto fail = [&out](const char *code, const Text &text) {
        out.code = code;
        out.message = text;
        return out;
    };
    if (report.family != Family::Type5)
        return fail(SP_ERR_WRONG_TAG, OSC_TR("OpenPrintTagRead", "OpenPrintTag needs an NFC-V tag such as "
                                                                 "ICODE SLIX2."));
    if (!report.type5.isRead())
        return fail(SP_ERR_READ_FAILED, taganalysis::memoryUnreadText());
    out.protection = protectionOf(report);
    out.record = parseTag(memoryOf(report));
    const Record &r = out.record;
    if (!r.found)
        return fail("no_data", r.error);
    if (r.main.section.corrupt)
        return fail("invalid_data", damagedText());
    for (const Region region : AllRegions) {
        const int i = static_cast<int>(region);
        if (r.area(region).present)
            out.data[i] = toFields(spec, region, r.area(region).section, &out.unknown[i]);
    }
    for (const Region region : {Region::Main, Region::Aux}) {
        const int i = static_cast<int>(region);
        for (const auto &unknown : out.unknown[i]) {
            Bytes key;
            const Field *field = fromHex(unknown.first, &key) ? spec.field(region, intKey(key)) : nullptr;
            // Second copy of a shown field: not kept
            if (field && !out.data[i]->count(field->name))
                out.invalid.push_back(std::string(regionName(region)) + '.' + field->name);
        }
    }
    out.message = OSC_TR("OpenPrintTagRead", "OpenPrintTag data read.");
    return out;
}

std::vector<Text> inputErrors(const Spec &spec, const Request &request)
{
    std::vector<Text> errors;
    std::vector<Entry> main;
    std::vector<Entry> aux;
    apply(spec, Region::Main, request.main, request.unknownMain, &main, &errors);
    apply(spec, Region::Aux, request.aux, request.unknownAux, &aux, &errors);
    append(&errors, valueErrors(spec, Region::Main, request.main));
    append(&errors, valueErrors(spec, Region::Aux, request.aux));
    return errors;
}

namespace {

// Every user block 00, no password
void planErase(const Report &report, Plan *p)
{
    const type5::Memory &memory = report.type5;
    p->initialize = true; // AFI and DSFID, too
    p->wasProtected = p->unprotect = memory.nxp.isProtected();
    if (!memory.lockedBlocks().empty())
        p->blockers.push_back(taganalysis::lockedForGoodText());
    else if (const Text untold = writecheck::protectionUntold(report); !untold.isEmpty())
        p->blockers.push_back(untold);
    else if (p->wasProtected && memory.nxp.protectionLocked())
        p->blockers.push_back(OSC_TR("tagreset", "The password of this tag can never be removed."));
    const std::string uid = tagid::cleanUid(report.identity.uid);
    const Bytes empty(static_cast<std::size_t>(memory.blockSize), '\0');
    for (std::size_t i = 0; i < memory.blocks.size() && p->blockers.empty(); ++i) {
        const int block = static_cast<int>(i);
        p->image += empty;
        if (memory.blocks[i].data == empty || type5::isCounterBlock(uid, block))
            continue;
        p->blockers = writecheck::type5Block(report, block, empty);
        p->blocks.push_back(block);
    }
}

Plan planFor(const Spec &spec, const Report &report, const Request &request)
{
    Plan p;
    if (report.family == Family::None) {
        p.blockers.push_back(taganalysis::noTagText());
        return p;
    }
    if (report.family != Family::Type5) {
        p.blockers.push_back(OSC_TR("opt", "OpenPrintTag needs an NFC-V tag (ISO 15693)."));
        return p;
    }
    const type5::Memory &memory = report.type5;
    if (!memory.isRead()) {
        p.blockers.push_back(taganalysis::memoryUnreadText());
        return p;
    }
    if (request.erase) {
        planErase(report, &p);
        return p;
    }
    const std::string uid = tagid::cleanUid(report.identity.uid);
    const Bytes data = memory.data(uid);
    const Record record = parseTag(data);
    const type5::NxpInfo &nxp = memory.nxp;
    const bool slix2 = type5::isSlix2(uid) && nxp.valid;
    const bool usable = record.hasMain();
    p.wasProtected = nxp.isProtected();

    Fields main = request.main;
    Fields aux = request.aux;
    if (request.readUid == report.identity.uid)
        dropKept(request, &main, &aux);
    Fields unknown;
    const Fields before = usable ? toFields(spec, Region::Main, record.main.section, &unknown) : Fields();
    setProtectionField(request, before, p.wasProtected, usable, &main);

    const std::vector<Entry> auxOld = record.hasAux() ? record.aux.section.entries : std::vector<Entry>();
    std::vector<Entry> mainEntries;
    std::vector<Entry> auxEntries;
    if (usable && !request.clear)
        mainEntries = record.main.section.entries;
    if (!request.clear)
        auxEntries = auxOld;
    // Main is damaged: aux moves if it fits
    if (!usable && !auxEntries.empty()) {
        std::vector<Entry> kept = auxEntries;
        std::vector<Text> errors;
        apply(spec, Region::Aux, aux, request.unknownAux, &kept, &errors);
        const Layout layout = layoutFor(static_cast<int>(data.size()), memory.blockSize, memory.multiple);
        if (encodeSection(kept, true).size() > static_cast<std::size_t>(layout.auxSize))
            auxEntries.clear();
    }
    // A reused tag gets a new instance: 3.2.0.2
    const bool reused = report.content != Content::Empty && (request.clear || !usable);
    if (reused && !main.count("instance_uuid") && !request.newInstanceUuid.empty())
        main["instance_uuid"] = textValue(request.newInstanceUuid);
    apply(spec, Region::Main, main, request.unknownMain, &mainEntries, &p.blockers);
    apply(spec, Region::Aux, aux, request.unknownAux, &auxEntries, &p.blockers);
    p.main = toFields(spec, Region::Main, Section{mainEntries, 0, false}, &unknown);
    p.aux = toFields(spec, Region::Aux, Section{auxEntries, 0, false}, &unknown);
    if (!request.unprotectOnly) {
        if (!p.main.count("material_class"))
            p.blockers.push_back(OSC_TR("opt", "The field material_class is required."));
        // Also against what stays on the tag
        append(&p.blockers, rangeErrors(p.main, main));
        append(&p.warnings, relationErrors(p.main));
        append(&p.warnings, impliedTagWarnings(spec, p.main));
        std::string missing;
        for (const std::string &name : missingRecommended(spec, p.main))
            missing += (missing.empty() ? "" : ", ") + name;
        //: %1 = field names
        const Text text = OSC_TR("opt", "Recommended fields missing: %1.");
        if (!missing.empty())
            p.warnings.push_back(Text(text).arg(missing));
    }
    if (!p.blockers.empty())
        return p;

    const Bytes mainBytes = encodeSection(mainEntries, true);
    const Bytes auxBytes = encodeSection(auxEntries, true);
    // Order on the tag does not count
    const bool auxDamaged = record.aux.present && record.aux.section.corrupt;
    const bool auxChanged = auxBytes != encodeSection(auxOld, true) || (request.clear && usable && auxDamaged);
    Bytes image = data;
    Record target = record;
    Text error;
    // Removing protection alone changes no layout
    bool fits = (request.unprotectOnly && (!usable || record.main.size == 0))
                || (usable && writeArea(&image, record, Region::Main, mainBytes, &error));
    if (fits && usable && auxChanged)
        fits = writeArea(&image, record, Region::Aux, auxBytes, &error);
    if (!fits) {
        // Content of another kind or too small
        p.initialize = true;
        p.overwrite = report.content != Content::Empty;
        p.keepsMain = usable && !request.clear;
        const Layout layout = layoutFor(static_cast<int>(data.size()), memory.blockSize, memory.multiple);
        Bytes fresh = initialize(layout, &error);
        if (fresh.empty()) {
            //: %1 = bytes
            const Text text = OSC_TR("opt", "The tag is too small for OpenPrintTag (%1 bytes of user memory).");
            p.blockers.push_back(Text(text).arg(data.size()));
            return p;
        }
        target = parseTag(fresh);
        if (!writeArea(&fresh, target, Region::Main, mainBytes, &error)
            || (!auxEntries.empty() && !writeArea(&fresh, target, Region::Aux, auxBytes, &error))) {
            p.blockers.push_back(error);
            return p;
        }
        image = fresh + data.substr(std::min(fresh.size(), data.size()));
    }

    const std::size_t size = static_cast<std::size_t>(memory.blockSize);
    std::vector<int> refused;
    Text reason;
    for (std::size_t i = 0; i * size < image.size() && i < memory.blocks.size(); ++i) {
        const Bytes wanted = image.substr(i * size, size);
        if (wanted == memory.blocks[i].data)
            continue;
        const int block = static_cast<int>(i);
        const std::vector<Text> against = writecheck::type5Block(report, block, wanted);
        if (against.empty()) {
            p.blocks.push_back(block);
            continue;
        }
        if (refused.empty())
            reason = against.front();
        refused.push_back(block);
    }
    if (!refused.empty()) {
        //: %1 = block list, %2 = first reason
        const Text text = OSC_TR("opt", "Blocks that cannot be written: %1. %2");
        p.blockers.push_back(Text(text).arg(taganalysis::sectorList(refused)).arg(reason));
    }
    // Old CC off first, new CC last
    if (p.initialize) {
        const unsigned char cc = data.empty() ? 0 : static_cast<unsigned char>(data[0]);
        const bool changed = !p.blocks.empty() && p.blocks.front() == 0;
        if (changed)
            p.blocks.erase(p.blocks.begin());
        p.invalidateCc = (cc == 0xE1 || cc == 0xE2) && (refused.empty() || refused.front() != 0)
                         && writecheck::type5Block(report, 0, Bytes(size, '\0')).empty();
        if (changed || p.invalidateCc)
            p.blocks.push_back(0);
    }
    p.image = image;
    p.replace = request.clear && !request.unprotectOnly && !p.initialize && !p.blocks.empty();
    p.others = !p.initialize && record.preceding > 0;
    p.othersUri = record.uri;

    // Page pointer: first block of aux
    const int auxStart = target.payloadStart + target.aux.offset;
    if (target.aux.present && auxStart % memory.blockSize == 0)
        p.auxBlock = auxStart / memory.blockSize;
    const bool auxLast = target.main.offset + target.main.size <= target.aux.offset;
    const bool pointerOk = p.auxBlock > 0 && p.auxBlock <= 0x4E && auxLast; // PROTECT PAGE range
    const Text onlySlix2 = OSC_TR("opt", "Only ICODE SLIX2 tags can be protected.");
    const Text noAux = OSC_TR("opt", "OmniSpool cannot protect this tag: its data is laid out differently. "
                                    "Reset it first.");
    const Text locked = OSC_TR("opt", "The protection of this tag can never be changed again.");
    const Text untold = writecheck::protectionUntold(report);
    if (request.unprotectOnly) {
        if (!untold.isEmpty())
            p.blockers.push_back(untold);
        else if (!slix2 || !p.wasProtected)
            p.blockers.push_back(writecheck::noPassword());
        else if (nxp.protectionLocked())
            p.blockers.push_back(locked);
        p.unprotect = true;
    }
    switch (request.unprotectOnly ? TagProtection::Keep : request.protection) {
    case TagProtection::Password:
        if (!slix2)
            p.blockers.push_back(onlySlix2);
        else if (!pointerOk)
            p.blockers.push_back(noAux);
        else if (nxp.protectionLocked() && (nxp.pointer != p.auxBlock || nxp.conditions != 0x02))
            p.blockers.push_back(locked);
        p.protect = true;
        break;
    case TagProtection::Lock:
        if (!slix2)
            p.blockers.push_back(onlySlix2);
        else if (!pointerOk)
            p.blockers.push_back(noAux);
        p.lock = true;
        for (int i = 0; i < p.auxBlock && static_cast<std::size_t>(i) < memory.blocks.size(); ++i) {
            if (memory.blocks[static_cast<std::size_t>(i)].locked != 1)
                p.lockBlocks.push_back(i);
        }
        break;
    case TagProtection::None:
        if (p.wasProtected && nxp.protectionLocked())
            p.blockers.push_back(locked);
        p.unprotect = p.wasProtected;
        break;
    case TagProtection::Keep:
        // Protected page must end where aux starts
        if (p.wasProtected && nxp.pointer != p.auxBlock
            && (p.initialize || textAt(p.main, Protection) == "protect_page_unlockable")) {
            if (pointerOk && !nxp.protectionLocked())
                p.protect = true;
            else if (p.initialize)
                p.blockers.push_back(pointerOk ? locked : noAux);
            else if (!request.unprotectOnly) // it goes
                p.warnings.push_back(
                    OSC_TR("opt", "The page protection does not end where the aux region starts."));
        }
        break;
    }
    // Writes need the password while protected
    if (!p.unprotect) {
        const auto isProtected = [&nxp](int block) { return nxp.writeProtected(block); };
        p.needsPassword = std::any_of(p.blocks.begin(), p.blocks.end(), isProtected)
                          || std::any_of(p.lockBlocks.begin(), p.lockBlocks.end(), isProtected);
    }
    // Silent is not unprotected
    if (p.blockers.empty() && !untold.isEmpty())
        p.blockers.push_back(untold);
    return p;
}

// The wanted data is there; its lock stopped
bool finishesLock(const Spec &spec, const Report &report, Request *request)
{
    if (request->protection != TagProtection::Lock || request->unprotectOnly || report.type5.lockedBlocks().empty())
        return false;
    const Reading tag = read(spec, report);
    if (!tag.record.hasMain())
        return false;
    Request same = *request;
    same.newInstanceUuid.clear();
    // An ID the caller names is meant
    const std::string uuid = textAt(*tag.data[static_cast<int>(Region::Main)], "instance_uuid");
    if (!uuid.empty() && !same.main.count("instance_uuid"))
        same.main["instance_uuid"] = textValue(uuid);
    Plan p = planFor(spec, report, same);
    // A printer may have written the aux region
    const auto beforeAux = [&p](int block) { return block < p.auxBlock; };
    if (std::any_of(p.blocks.begin(), p.blocks.end(), beforeAux))
        return false;
    same.clear = false;
    p = planFor(spec, report, same);
    const type5::NxpInfo &nxp = report.type5.nxp;
    const bool locked = p.lockBlocks.empty() && nxp.afiLocked() && nxp.dsfidLocked() && nxp.easLocked();
    if (!p.blockers.empty() || !p.blocks.empty() || locked)
        return false;
    *request = std::move(same);
    return true;
}

} // namespace

Plan plan(const Spec &spec, const Report &report, const Request &request)
{
    Request same = request;
    const bool resumes = finishesLock(spec, report, &same);
    Plan p = planFor(spec, report, same);
    p.resumesLock = resumes;
    return p;
}

} // namespace osc::opt

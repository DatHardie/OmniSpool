#ifndef QTCORE_H
#define QTCORE_H

#include "core/bambudumpstore.h"
#include "core/commandsequence.h"
#include "core/corebridge.h"
#include "core/mfc.h"
#include "core/ndef.h"
#include "core/ntag.h"
#include "core/openprinttag.h"
#include "core/openspool.h"
#include "core/protocol.h"
#include "core/tagclone.h"
#include "core/tagprotection.h"
#include "core/tagreset.h"
#include "core/type5.h"

#include <OscMagicClone.h>
#include <OscMfcNdef.h>
#include <OscNtagSig.h>
#include <OscSectorScan.h>
#include <OscWriteCheck.h>

// Core functions with Qt types for tests only
namespace qtcore {

using corebridge::toBytes;
using corebridge::toQByteArray;

inline QString text(const osc::Text &t)
{
    return t.isEmpty() ? QString() : corebridge::toQString(t);
}

inline QList<int> toList(const std::vector<int> &v)
{
    return QList<int>(v.begin(), v.end());
}

} // namespace qtcore

namespace taganalysis {

// e.g. "0–3, 5"
inline QString sectorList(const QList<int> &sectors)
{
    return corebridge::orNull(osc::taganalysis::sectorList(std::vector<int>(sectors.begin(), sectors.end())));
}

} // namespace taganalysis

namespace mfc {

using corebridge::toBytes;
using corebridge::toQByteArray;

// C1C2C3 per block group, C1 is bit 2
using Conditions = osc::mfc::Conditions;
// Writable trailer parts per key
using TrailerRights = osc::mfc::TrailerRights;

inline QByteArray accessBytes(const Conditions &conditions)
{
    return toQByteArray(osc::mfc::accessBytes(conditions));
}

inline bool decodeAccess(const QByteArray &bytes, Conditions *conditions)
{
    return osc::mfc::decodeAccess(toBytes(bytes), conditions);
}

inline TrailerRights trailerRights(quint8 trailerCondition, bool withKeyB)
{
    return osc::mfc::trailerRights(trailerCondition, withKeyB);
}

inline bool keyBReadable(quint8 trailerCondition)
{
    return osc::mfc::keyBReadable(trailerCondition);
}

inline QString dataAccessText(quint8 condition)
{
    return qtcore::text(osc::mfc::dataAccessText(condition));
}

inline QString trailerAccessText(quint8 condition)
{
    return qtcore::text(osc::mfc::trailerAccessText(condition));
}

inline int firstBlock(int sector)
{
    return osc::mfc::firstBlock(sector);
}

inline int blocksInSector(int sector)
{
    return osc::mfc::blocksInSector(sector);
}

// BCC, SAK, ATQA: Classic with 4-byte UID
inline bool block0Valid(const QByteArray &block)
{
    return osc::mfc::block0Valid(toBytes(block));
}

inline QByteArray trailer(const QByteArray &keyA, const QByteArray &access, quint8 gpb, const QByteArray &keyB)
{
    return toQByteArray(osc::mfc::trailer(toBytes(keyA), toBytes(access), gpb, toBytes(keyB)));
}

// NDEF sectors and their capacity in bytes
struct Layout
{
    int tagBlocks = 0;
    QList<int> sectors;
    int capacity = 0;
    bool isValid() const { return !sectors.isEmpty(); }
};

struct Mad
{
    bool ok = false;
    QList<int> ndefSectors; // contiguous run from the first one
    bool otherApplications = false;
    QString error;
};

// One mfcwrite: whole blocks, at most 64, contiguous
struct Write
{
    int block = 0;
    QByteArray data;
};

inline QList<Write> toWrites(const std::vector<osc::mfc::Write> &v)
{
    QList<Write> out;
    for (const osc::mfc::Write &w : v)
        out.append({w.block, toQByteArray(w.data)});
    return out;
}

inline QByteArray transportKey()
{
    return toQByteArray(osc::mfc::transportKey());
}

inline QByteArray madKeyA()
{
    return toQByteArray(osc::mfc::madKeyA());
}

inline QByteArray ndefKeyA()
{
    return toQByteArray(osc::mfc::ndefKeyA());
}

inline bool accessBytesValid(const QByteArray &bytes)
{
    return osc::mfc::accessBytesValid(toBytes(bytes));
}

inline int sectorCount(int tagBlocks)
{
    return osc::mfc::sectorCount(tagBlocks);
}

inline int trailerBlock(int sector)
{
    return osc::mfc::trailerBlock(sector);
}

inline int sectorOf(int block)
{
    return osc::mfc::sectorOf(block);
}

inline bool isTrailer(int block)
{
    return osc::mfc::isTrailer(block);
}

inline quint8 madCrc(const QByteArray &bytes)
{
    return osc::mfc::madCrc(toBytes(bytes));
}

inline Layout ndefLayout(int tagBlocks)
{
    const osc::mfc::Layout l = osc::mfc::ndefLayout(tagBlocks);
    return {l.tagBlocks, qtcore::toList(l.sectors), l.capacity};
}

inline Mad parseMad(const QByteArray &sector0, const QByteArray &sector16 = {})
{
    const osc::mfc::Mad m = osc::mfc::parseMad(toBytes(sector0), toBytes(sector16));
    return {m.ok, qtcore::toList(m.ndefSectors), m.otherApplications, qtcore::text(m.error)};
}

inline QByteArray tlv(const QByteArray &message, int capacity, QString *error)
{
    osc::Text e;
    const osc::Bytes out = osc::mfc::tlv(toBytes(message), capacity, error ? &e : nullptr);
    if (error && !e.isEmpty())
        *error = qtcore::text(e);
    return out.empty() ? QByteArray() : toQByteArray(out);
}

inline QByteArray dataArea(const QByteArray &blocks, int firstBlockNumber)
{
    const osc::Bytes area = osc::mfc::dataArea(toBytes(blocks), firstBlockNumber);
    return area.empty() ? QByteArray() : toQByteArray(area); // null when empty
}

inline bool protectionOf(const QByteArray &access, Protection *protection)
{
    return osc::mfc::protectionOf(toBytes(access), protection);
}

inline bool writableWithKeyB(const QByteArray &access)
{
    return osc::mfc::writableWithKeyB(toBytes(access));
}

inline bool writableWithKeyA(const QByteArray &access)
{
    return osc::mfc::writableWithKeyA(toBytes(access));
}

inline QList<Write> planNdef(int tagBlocks, const QByteArray &message, Protection protection,
                      const QByteArray &keyB, QString *error)
{
    osc::Text e;
    const std::vector<osc::mfc::Write> writes = osc::mfc::planNdef(
        tagBlocks, toBytes(message), protection, toBytes(keyB), error ? &e : nullptr);
    if (error && !e.isEmpty())
        *error = qtcore::text(e);
    return toWrites(writes);
}

inline QList<Write> planTrailers(int tagBlocks, Protection protection, const QByteArray &keyB)
{
    return toWrites(osc::mfc::planTrailers(tagBlocks, protection, toBytes(keyB)));
}

} // namespace mfc

namespace mfcndef {

// osc::mfcndef::Request in Qt types
struct Request
{
    osc::mfcndef::Kind kind = osc::mfcndef::Kind::Read;
    QString uid;
    int tagBlocks = 0;
    QByteArray message;                 // Write
    mfc::Protection protection = mfc::Protection::None;
    bool keepProtection = false;        // Write: protection as found
    QByteArray newKeyB;                 // Password
    QList<QByteArray> keyBCandidates;   // current key B, tried in order
};

inline osc::mfcndef::Request toCore(const Request &request)
{
    osc::mfcndef::Request out;
    out.kind = request.kind;
    out.uid = corebridge::toStd(request.uid);
    out.tagBlocks = request.tagBlocks;
    out.message = corebridge::toBytes(request.message);
    out.protection = request.protection;
    out.keepProtection = request.keepProtection;
    out.newKeyB = corebridge::toBytes(request.newKeyB);
    for (const QByteArray &key : request.keyBCandidates)
        out.keyBCandidates.push_back(corebridge::toBytes(key));
    return out;
}

} // namespace mfcndef

namespace openspool {

inline QByteArray toNdefMessage(const OpenSpoolData &data)
{
    return corebridge::toQByteArray(osc::openspool::toNdefMessage(toCore(data)));
}

inline bool fromNdefMessage(const QByteArray &message, OpenSpoolData *data, QString *error)
{
    osc::openspool::Data core;
    osc::Text text;
    if (!osc::openspool::fromNdefMessage(corebridge::toBytes(message), corebridge::parseJsonObject, &core, &text)) {
        *error = corebridge::toQString(text);
        return false;
    }
    *data = fromCore(core);
    return true;
}

} // namespace openspool

namespace ndef {

using corebridge::toBytes;
using corebridge::toQByteArray;

inline constexpr quint8 TnfMimeMedia = osc::ndef::TnfMimeMedia;

inline std::vector<osc::ndef::Record> toCore(const QList<Record> &records)
{
    std::vector<osc::ndef::Record> out;
    out.reserve(size_t(records.size()));
    for (const Record &r : records)
        out.push_back({r.tnf, toBytes(r.type), toBytes(r.payload)});
    return out;
}

inline QByteArray encodeMessage(const QList<Record> &records)
{
    if (records.isEmpty())
        return {}; // null when empty
    return toQByteArray(osc::ndef::encodeMessage(toCore(records)));
}

inline QByteArray wrapTlv(const QByteArray &message)
{
    return toQByteArray(osc::ndef::wrapTlv(toBytes(message)));
}

} // namespace ndef

namespace ntag {

using corebridge::toBytes;
using corebridge::toQByteArray;

inline constexpr int ProtectFromPage = osc::ntag::ProtectFromPage;

struct WritePlan
{
    int startPage = 4;
    QByteArray bytes;
    QString error;
};

inline QByteArray defaultCc(const QString &type)
{
    return corebridge::orNullBytes(osc::ntag::defaultCc(type.toStdString()));
}

inline QString describe(const TagInfo &tag)
{
    return corebridge::toQString(osc::ntag::describe(toCore(tag)));
}

inline WritePlan planWrite(const TagInfo &tag, const QByteArray &ndefMessage)
{
    const osc::ntag::WritePlan p = osc::ntag::planWrite(toCore(tag), toBytes(ndefMessage));
    return {p.startPage, p.bytes.empty() ? QByteArray() : toQByteArray(p.bytes),
            p.error.isEmpty() ? QString() : corebridge::toQString(p.error)};
}

} // namespace ntag

namespace ntagsig {

using Origin = osc::ntagsig::Origin;
using Key = osc::ntagsig::Key;

inline bool verify(const QByteArray &uid, const QByteArray &signature, Key key = Key::Ntag21x)
{
    return osc::ntagsig::verify(corebridge::toBytes(uid), corebridge::toBytes(signature), key);
}

inline Origin origin(const QByteArray &uid, const QByteArray &signature, bool sigRead, Key key = Key::Ntag21x)
{
    return osc::ntagsig::origin(corebridge::toBytes(uid), corebridge::toBytes(signature), sigRead, key);
}

} // namespace ntagsig

namespace type5 {

using corebridge::toBytes;
using corebridge::toQByteArray;

inline SystemInfo parseSystemInfo(const QByteArray &data, bool extended)
{
    const osc::type5::SystemInfo i = osc::type5::parseSystemInfo(toBytes(data), extended);
    return {i.valid, corebridge::orNullBytes(i.afi), corebridge::orNullBytes(i.icRef), i.blocks, i.blockSize};
}

inline QByteArray readRequest(int first, int count, bool multiple, bool extended)
{
    return toQByteArray(osc::type5::readRequest(first, count, multiple, extended));
}

inline QList<Block> parseBlocks(const QByteArray &data, int count, int blockSize, bool option)
{
    QList<Block> out;
    for (const osc::type5::Block &b : osc::type5::parseBlocks(toBytes(data), count, blockSize, option))
        out.append({toQByteArray(b.data), b.locked});
    return out;
}

inline QString chipName(const QString &uid, const QByteArray &icRef)
{
    return corebridge::toQString(osc::type5::chipName(osc::toHex(toBytes(QByteArray::fromHex(uid.toLatin1()))), toBytes(icRef)));
}

// Request with "uid"; option: lock status too
inline QJsonObject request(const QString &uid, const QByteArray &data, bool option = false)
{
    return corebridge::toQJsonObject(osc::type5::request(corebridge::toStd(uid), toBytes(data), option));
}

inline bool isCounterBlock(const QString &uid, int block)
{
    return osc::type5::isCounterBlock(osc::toHex(toBytes(QByteArray::fromHex(uid.toLatin1()))), block);
}

} // namespace type5

namespace proto {

inline constexpr QLatin1StringView TypeIso15693(osc::type5::SelectType);

} // namespace proto

namespace tagkeys {

inline Keys forUid(const QString &uid, int sectors, const BambuDump &dump)
{
    const osc::bambu::Dump core{corebridge::toStd(dump.uid), corebridge::toBytes(dump.data)};
    return fromCore(osc::tagkeys::forUid(corebridge::toStd(uid), sectors, core, corebridge::hmacSha256));
}

inline void addPassword(Keys *keys, const QByteArray &pwdPack)
{
    osc::tagkeys::Keys core = toCore(*keys);
    osc::tagkeys::addPassword(&core, corebridge::toBytes(pwdPack));
    *keys = fromCore(core);
}

} // namespace tagkeys

namespace magicclone {

inline constexpr int GtuTimeoutMs = osc::magicclone::GtuTimeoutMs;

inline QList<CommandSequence::Step> ufuidSeal()
{
    return fromCore(osc::magicclone::ufuidSeal());
}

// Gen 1 backdoor write
inline QList<CommandSequence::Step> ufuidWrite(const QByteArray &blocks, int firstBlock = 0)
{
    return fromCore(osc::magicclone::ufuidWrite(corebridge::toBytes(blocks), firstBlock));
}

// Gen 4 GTU write with password
inline QList<CommandSequence::Step> gtuWrite(const QByteArray &blocks, const QByteArray &password = QByteArray(4, '\0'),
                                             int firstBlock = 0)
{
    return fromCore(osc::magicclone::gtuWrite(corebridge::toBytes(blocks), corebridge::toBytes(password), firstBlock));
}

// Same tag as checked: select and every wupa
inline QList<CommandSequence::Step> boundTo(const QString &uid, QList<CommandSequence::Step> steps,
                                            const QString &newUid = {})
{
    // Commands stay as given; the library sets uids
    const std::vector<osc::Step> bound =
        osc::magicclone::boundTo(corebridge::toStd(uid), toCore(steps), corebridge::toStd(newUid));
    for (qsizetype i = 0; i < steps.size(); ++i)
        steps[i].uids = corebridge::toQStringList(bound[size_t(i) + 1].uids);
    steps.prepend(fromCore(bound.front()));
    return steps;
}

} // namespace magicclone

namespace taganalysis {

inline QByteArray ntagDeliveryData(const QString &type, int bytes)
{
    return corebridge::orNullBytes(osc::taganalysis::ntagDeliveryData(corebridge::toStd(type), bytes));
}

} // namespace taganalysis

namespace tagreset {

inline QByteArray transportImage(int tagBlocks)
{
    return corebridge::orNullBytes(osc::tagreset::transportImage(tagBlocks));
}

} // namespace tagreset

namespace tagid {

inline ClonePath clonePath(const Identity &identity, QString *reason)
{
    osc::Text why;
    const ClonePath path = osc::tagid::clonePath(toCore(identity), &why);
    if (reason && path == ClonePath::None)
        *reason = corebridge::toQString(why);
    return path;
}

inline QStringList magicDescriptions(const Identity &identity)
{
    return corebridge::toQStringList(osc::tagid::magicDescriptions(toCore(identity)));
}

} // namespace tagid

namespace tagclone {

inline osc::tagclone::Source toCore(const Source &s)
{
    osc::tagclone::Source c;
    c.identity = tagid::toCore(s.identity);
    c.family = s.family;
    c.image = corebridge::toBytes(s.image);
    c.keys = tagkeys::toCore(s.keys);
    c.cc = corebridge::toBytes(s.cc);
    c.data = corebridge::toBytes(s.data);
    c.memory = type5::toCore(s.memory);
    c.bambu = s.bambu;
    c.notes = corebridge::shown(s.notes);
    c.blockers = corebridge::shown(s.blockers);
    return c;
}

// Before writing plan of source onto target
inline Question question(const Source &source, const osc::tagclone::Plan &plan, const taganalysis::Report &target)
{
    return corebridge::toQuestion(osc::tagclone::question(toCore(source), plan, taganalysis::toCore(target)));
}

} // namespace tagclone

namespace writecheck {

using taganalysis::Report;

inline QStringList openSpool(const Report &report, const QByteArray &ndefMessage, TagProtection protection = TagProtection::Keep)
{
    return corebridge::toQStringList(
        osc::writecheck::openSpool(toCore(report), corebridge::toBytes(ndefMessage), protection));
}

inline QStringList sectorScan(const Report &report)
{
    return corebridge::toQStringList(osc::sectorscan::check(toCore(report)));
}

inline QStringList openSpoolUnprotect(const Report &report)
{
    return corebridge::toQStringList(osc::writecheck::openSpoolUnprotect(toCore(report)));
}

inline QStringList bambuClone(const Report &report)
{
    return corebridge::toQStringList(osc::writecheck::bambuClone(toCore(report)));
}

inline QStringList reset(const Report &report)
{
    return corebridge::toQStringList(osc::writecheck::reset(toCore(report)));
}

inline QStringList type5Block(const Report &report, int block, const QByteArray &data)
{
    return corebridge::toQStringList(osc::writecheck::type5Block(toCore(report), block, corebridge::toBytes(data)));
}

} // namespace writecheck

namespace opt {

using corebridge::toBytes;
using corebridge::toQByteArray;
using corebridge::toQString;

inline constexpr int MaxRegion = osc::opt::MaxRegion;

struct Layout
{
    int capacity = 0;  // bytes in the capability container
    int blockSize = 4;
    int auxSize = osc::opt::AuxSize; // 0: no aux region
    bool readMultiple = true;
    QList<ndef::Record> preceding; // records before ours
};
inline std::vector<osc::opt::Entry> toCore(const QList<Entry> &entries)
{
    std::vector<osc::opt::Entry> out;
    for (const Entry &e : entries)
        out.push_back({toBytes(e.key), toBytes(e.value)});
    return out;
}

inline osc::opt::Section toCore(const Section &s)
{
    return {toCore(s.entries), s.used, s.corrupt};
}

inline osc::opt::Area toCore(const Area &a)
{
    return {a.present, a.offset, a.size, toCore(a.section)};
}

inline osc::opt::Layout toCore(const Layout &l)
{
    return {l.capacity, l.blockSize, l.auxSize, l.readMultiple, ndef::toCore(l.preceding)};
}

inline Section fromCore(const osc::opt::Section &s)
{
    osc::opt::Record r;
    r.main.section = s;
    return fromCore(r).main.section;
}

// Entry of a field, null if absent
inline const Entry *find(const Section &section, int key)
{
    for (const Entry &e : section.entries) {
        if (osc::opt::intKey(toBytes(e.key)) == key)
            return &e;
    }
    return nullptr;
}

inline Section decodeSection(const QByteArray &region)
{
    return fromCore(osc::opt::decodeSection(toBytes(region)));
}

inline QByteArray encodeSection(const QList<Entry> &entries, bool indefinite)
{
    return toQByteArray(osc::opt::encodeSection(toCore(entries), indefinite));
}

inline QJsonObject toJson(const Spec &spec, Region region, const Section &section, QJsonObject *unknown)
{
    osc::opt::Fields rest;
    const QJsonObject out = fromCore(osc::opt::toFields(spec.core(), region, toCore(section), &rest));
    const QJsonObject more = fromCore(rest);
    for (auto it = more.begin(); it != more.end(); ++it)
        unknown->insert(it.key(), it.value());
    return out;
}

inline bool apply(const Spec &spec, Region region, const QJsonObject &fields, const QJsonObject &unknown,
           QList<Entry> *entries, QStringList *errors)
{
    std::vector<osc::opt::Entry> all = toCore(*entries);
    std::vector<osc::Text> texts;
    const bool ok = osc::opt::apply(spec.core(), region, toCore(fields), toCore(unknown), &all, &texts);
    *entries = fromCore(osc::opt::Section{all, 0, false}).entries;
    *errors << corebridge::toQStringList(texts);
    return ok;
}

inline QStringList relationErrors(const QJsonObject &main)
{
    return corebridge::toQStringList(osc::opt::relationErrors(toCore(main)));
}

inline QStringList missingRecommended(const Spec &spec, const QJsonObject &main)
{
    return corebridge::toQStringList(osc::opt::missingRecommended(spec.core(), toCore(main)));
}

inline QStringList impliedTagWarnings(const Spec &spec, const QJsonObject &main)
{
    return corebridge::toQStringList(osc::opt::impliedTagWarnings(spec.core(), toCore(main)));
}

inline Record parseTag(const QByteArray &data)
{
    return fromCore(osc::opt::parseTag(toBytes(data)));
}

inline QByteArray initialize(const Layout &layout, QString *error)
{
    osc::Text text;
    const osc::Bytes image = osc::opt::initialize(toCore(layout), &text);
    if (image.empty())
        *error = toQString(text);
    return corebridge::orNullBytes(image);
}

inline Layout layoutFor(int usableBytes, int blockSize, bool readMultiple)
{
    const osc::opt::Layout l = osc::opt::layoutFor(usableBytes, blockSize, readMultiple);
    return {l.capacity, l.blockSize, l.auxSize, l.readMultiple, {}};
}

inline bool writeArea(QByteArray *data, const Record &record, Region region, const QByteArray &section,
               QString *error)
{
    osc::opt::Record r;
    r.found = record.found;
    r.payloadStart = record.payloadStart;
    r.payloadSize = record.payloadSize;
    r.meta = toCore(record.meta);
    r.main = toCore(record.main);
    r.aux = toCore(record.aux);
    osc::Bytes bytes = toBytes(*data);
    osc::Text text;
    if (!osc::opt::writeArea(&bytes, r, region, toBytes(section), &text)) {
        *error = toQString(text);
        return false;
    }
    *data = toQByteArray(bytes);
    return true;
}

} // namespace opt

#endif // QTCORE_H

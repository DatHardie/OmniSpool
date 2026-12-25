#include "tagreport.h"

#include "ndef.h"
#include "protocol.h"
#include "tagreset.h"

#include <QCoreApplication>
#include <QJsonArray>

using namespace Qt::StringLiterals;

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("tagreport", text);
}

QString hexSpaced(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex(' ').toUpper());
}

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

QJsonArray strings(const QStringList &list)
{
    return QJsonArray::fromStringList(list);
}

// null: nothing there
QJsonValue hexJson(const QByteArray &bytes)
{
    return bytes.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(hex(bytes));
}

// Command group and object of the tag family
QJsonValue familyJson(const tagid::Identity &identity)
{
    if (identity.isClassic())
        return u"classic"_s;
    if (identity.isNfcV())
        return u"type5"_s;
    return identity.type == u"ULTRALIGHT_NTAG"_s ? QJsonValue(u"type2"_s)
                                                 : QJsonValue(QJsonValue::Null);
}

// Number on the tag, else null
QJsonValue numberJson(const QString &text)
{
    bool ok = false;
    const double value = text.toDouble(&ok);
    return ok ? QJsonValue(value) : QJsonValue(QJsonValue::Null);
}

// Stable JSON names, never translated
QString modeKey(tagid::Mode mode)
{
    switch (mode) {
    case tagid::Mode::Spoolman:
        return u"spoolman_link"_s;
    case tagid::Mode::OpenSpool:
        return u"openspool_write"_s;
    case tagid::Mode::OpenPrintTag:
        return u"openprinttag_write"_s;
    case tagid::Mode::TigerTag:
        return u"tigertag_write"_s;
    case tagid::Mode::BambuRead:
        return u"bambu_read"_s;
    case tagid::Mode::BambuClone:
        return u"bambu_clone"_s;
    }
    return {};
}

QString contentKey(taganalysis::Content content)
{
    switch (content) {
    case taganalysis::Content::Unknown:
        return u"unknown"_s;
    case taganalysis::Content::Empty:
        return u"empty"_s;
    case taganalysis::Content::OpenSpool:
        return u"openspool"_s;
    case taganalysis::Content::Ndef:
        return u"ndef"_s;
    case taganalysis::Content::Bambu:
        return u"bambu"_s;
    case taganalysis::Content::Partial:
        return u"partial"_s;
    case taganalysis::Content::OpenPrintTag:
        return u"openprinttag"_s;
    case taganalysis::Content::TigerTag:
        return u"tigertag"_s;
    }
    return {};
}

QString kindKey(taganalysis::SectorKind kind)
{
    switch (kind) {
    case taganalysis::SectorKind::Unread:
        return u"unread"_s;
    case taganalysis::SectorKind::Transport:
        return u"transport"_s;
    case taganalysis::SectorKind::Mad:
        return u"mad"_s;
    case taganalysis::SectorKind::Ndef:
        return u"ndef"_s;
    case taganalysis::SectorKind::Bambu:
        return u"bambu"_s;
    case taganalysis::SectorKind::Other:
        return u"other"_s;
    }
    return {};
}

QJsonArray numbers(const QList<int> &list)
{
    QJsonArray out;
    for (int n : list)
        out.append(n);
    return out;
}

// Lines of an NDEF message
QStringList ndefLines(const QByteArray &message, bool found)
{
    bool ok = false;
    const QList<ndef::Record> records = ndef::decodeMessage(message, &ok);
    if (!found)
        return {tr("  No NDEF message.")};
    if (!ok)
        return {tr("  NDEF message (%1 bytes) is empty or damaged.").arg(message.size())};
    QStringList lines;
    for (const ndef::Record &r : records) {
        lines << tr("  NDEF record: TNF %1, type \"%2\", %3 bytes")
                     .arg(r.tnf)
                     .arg(QString::fromUtf8(r.type))
                     .arg(r.payload.size());
    }
    return lines;
}

QJsonObject ndefJson(const QByteArray &message, bool found)
{
    bool ok = false;
    QJsonArray records;
    for (const ndef::Record &r : ndef::decodeMessage(message, &ok)) {
        records.append(QJsonObject{{u"tnf"_s, int(r.tnf)},
                                   {u"type"_s, QString::fromUtf8(r.type)},
                                   {u"size"_s, int(r.payload.size())}});
    }
    return {{u"found"_s, found},
            {u"valid"_s, found && ok},
            {u"size"_s, int(message.size())},
            {u"records"_s, records}};
}

} // namespace

namespace tagreport {

QStringList tagInfoLines(const tagid::Identity &identity)
{
    QStringList lines{tagid::describe(identity)};
    for (const QString &line : tagid::magicDescriptions(identity))
        lines << u"  "_s + line;
    lines << tr("Modes:");
    for (const tagid::ModeFit &fit : tagid::modes(identity)) {
        const QString fits = fit.possible ? tr("possible") : tr("not possible");
        // Without a note no empty brackets
        //: %1 = mode, %2 = possible or not, %3 = note
        lines << (fit.note.isEmpty() ? u"  %1: %2"_s.arg(tagid::modeName(fit.mode), fits)
                                     : tr("  %1: %2 (%3)").arg(tagid::modeName(fit.mode), fits, fit.note));
    }
    return lines;
}

QJsonValue textJson(const QString &text)
{
    return text.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(text);
}

// null: no NTAG or SLIX2, or not checked
static QJsonValue originJson(osc::ntagsig::Origin origin)
{
    if (origin == osc::ntagsig::Origin::Unknown)
        return QJsonValue::Null;
    return origin == osc::ntagsig::Origin::Nxp;
}

QJsonObject identityJson(const tagid::Identity &identity)
{
    const QString model = identity.ntagModel();
    const bool nfcV = identity.isNfcV();
    QJsonObject o{{u"uid"_s, identity.uid},
                  {u"rf"_s, proto::str(nfcV ? SP_RF_15693 : SP_RF_14A)},
                  {u"family"_s, familyJson(identity)},
                  {u"type"_s, model.isEmpty() ? identity.type : model},
                  {u"chip"_s, identity.chipName()},
                  {u"magic"_s, strings(identity.magic)},
                  {u"magic_checked"_s, identity.magicChecked},
                  {u"nxp_original"_s, originJson(identity.origin())}};
    if (nfcV) {
        const type5::SystemInfo &info = identity.system;
        const auto count = [](int n) { return n > 0 ? QJsonValue(n) : QJsonValue(QJsonValue::Null); };
        o.insert(u"iso15693"_s,
                 QJsonObject{{u"dsfid"_s, hexJson(identity.dsfid)},
                             {u"afi"_s, hexJson(info.afi)},
                             {u"ic_reference"_s, hexJson(info.icRef)},
                             {u"manufacturer"_s, textJson(type5::manufacturer(identity.uid))},
                             {u"block_count"_s, count(info.blocks)},
                             {u"block_size"_s, count(info.blockSize)},
                             {u"sig"_s, identity.sigRead ? QJsonValue(hex(identity.sig)) : QJsonValue(QJsonValue::Null)}});
    } else {
        o.insert(u"iso14443a"_s, QJsonObject{{u"atqa"_s, textJson(identity.atqa)},
                                             {u"sak"_s, textJson(identity.sak)},
                                             {u"ats"_s, hexJson(identity.ats)},
                                             {u"getver"_s, hexJson(identity.getver)},
                                             {u"sig"_s, identity.sigRead ? QJsonValue(hex(identity.sig)) : QJsonValue(QJsonValue::Null)}});
    }
    return o;
}

QJsonObject tagInfoJson(const tagid::Identity &identity)
{
    QJsonArray modes;
    for (const tagid::ModeFit &fit : tagid::modes(identity)) {
        modes.append(QJsonObject{{u"mode"_s, modeKey(fit.mode)},
                                 {u"possible"_s, fit.possible},
                                 {u"note"_s, textJson(fit.note)}});
    }
    return {{u"tag"_s, identityJson(identity)}, {u"modes"_s, modes}};
}

QStringList scanLines(const QJsonObject &response)
{
    QStringList lines{tr("Scan of tag UID %1, type %2:")
                          .arg(response.value(proto::str(SP_KEY_UID)).toString(),
                               response.value(proto::str(SP_KEY_TYPE)).toString())};
    const QJsonArray sectors = response.value(proto::str(SP_KEY_SECTORS)).toArray();
    for (const QJsonValue &v : sectors) {
        const QJsonObject s = v.toObject();
        lines << tr("  Sector %1: key %2 (%3), read: %4, write: %5")
                     .arg(s.value(proto::str(SP_KEY_SECTOR)).toInt(), 2, 10, QLatin1Char(' '))
                     .arg(s.value(proto::str(SP_KEY_KEY)).toString(), 12, QLatin1Char(' '))
                     .arg(s.value(proto::str(SP_KEY_SLOT)).toString(),
                          s.value(proto::str(SP_KEY_READ)).toBool() ? tr("yes") : tr("NO"),
                          s.value(proto::str(SP_KEY_WRITE)).toBool() ? tr("yes") : tr("NO"));
    }
    lines << tr("%1 of %2 sectors writable.").arg(scanWritable(response)).arg(sectors.size());
    return lines;
}

int scanWritable(const QJsonObject &response)
{
    int writable = 0;
    for (const QJsonValue &v : response.value(proto::str(SP_KEY_SECTORS)).toArray()) {
        if (v.toObject().value(proto::str(SP_KEY_WRITE)).toBool())
            ++writable;
    }
    return writable;
}

QJsonObject scanJson(const tagid::Identity &identity, const QJsonObject &response)
{
    // "-": no key fits
    const auto found = [](const QString &text) { return textJson(text == u"-"_s ? QString() : text); };
    QJsonArray sectors;
    for (const QJsonValue &v : response.value(proto::str(SP_KEY_SECTORS)).toArray()) {
        const QJsonObject s = v.toObject();
        sectors.append(QJsonObject{{u"sector"_s, s.value(proto::str(SP_KEY_SECTOR)).toInt()},
                                   {u"key"_s, found(s.value(proto::str(SP_KEY_KEY)).toString())},
                                   {u"slot"_s, found(s.value(proto::str(SP_KEY_SLOT)).toString())},
                                   {u"read"_s, s.value(proto::str(SP_KEY_READ)).toBool()},
                                   {u"write"_s, s.value(proto::str(SP_KEY_WRITE)).toBool()}});
    }
    return {{u"tag"_s, identityJson(identity)},
            {u"sectors"_s, sectors},
            {u"sectors_writable"_s, scanWritable(response)}};
}

QStringList ntagLines(const ntag::TagInfo &tag)
{
    QStringList lines{ntag::describe(tag)};
    lines << tr("  Capability container: %1").arg(hexSpaced(tag.cc));
    lines << tr("  Lock bytes (static, dynamic): %1").arg(hexSpaced(tag.lock));
    //: ACCESS byte bits of the NTAG configuration (datasheet table 10)
    lines << tr("  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)")
                 .arg(tag.auth0)
                 .arg(tag.access, 2, 16, QLatin1Char('0'))
                 .arg((tag.access >> 7) & 1)
                 .arg((tag.access >> 6) & 1)
                 .arg(tag.access & 7);
    bool found = false;
    const QByteArray message = ndef::findTlvMessage(tag.data, &found);
    lines << ndefLines(message, found);
    // Memory by page, from page 4
    for (qsizetype i = 0; i + 4 <= tag.data.size(); i += 16)
        lines << u"  %1: %2"_s.arg(4 + i / 4, 3).arg(hexSpaced(tag.data.mid(i, 16)));
    return lines;
}

QJsonObject ntagJson(const ntag::TagInfo &tag)
{
    bool found = false;
    const QByteArray message = ndef::findTlvMessage(tag.data, &found);
    return {{u"pages"_s, tag.pages},
            {u"cc"_s, hex(tag.cc)},
            {u"lock"_s, hex(tag.lock)},
            {u"auth0"_s, tag.auth0},
            {u"access"_s, hex(QByteArray(1, char(tag.access)))},
            {u"formatted"_s, tag.isFormatted()},
            {u"password_protected"_s, tag.isPasswordProtected()},
            {u"read_only"_s, tag.isReadOnly()},
            {u"ndef_capacity"_s, tag.ndefCapacity()},
            {u"ndef"_s, ndefJson(message, found)},
            {u"data"_s, hex(tag.data)}};
}

QStringList type5Lines(const taganalysis::Report &report)
{
    QStringList lines{tagid::describe(report.identity)};
    const type5::Memory &memory = report.type5;
    if (!memory.isRead())
        return lines << tr("  The memory could not be read.");
    bool found = false;
    const QByteArray message = type5::ndefMessage(memory.data(report.identity.uid), &found);
    lines << ndefLines(message, found);
    for (int i = 0; i < memory.blocks.size(); ++i) {
        const type5::Block &b = memory.blocks.at(i);
        QString line = u"  %1: %2"_s.arg(i, 3).arg(b.data.isEmpty() ? tr("not readable")
                                                                    : hexSpaced(b.data));
        if (b.locked == 1)
            line += u' ' + tr("(locked)");
        if (type5::isCounterBlock(report.identity.uid, i))
            line += u' ' + tr("(counter)");
        lines << line;
    }
    return lines;
}

QJsonValue type5Json(const taganalysis::Report &report)
{
    const type5::Memory &memory = report.type5;
    if (!memory.isRead())
        return QJsonValue::Null;
    bool found = false;
    const QByteArray message = type5::ndefMessage(memory.data(report.identity.uid), &found);
    QJsonArray data;
    bool lockKnown = true;
    for (const type5::Block &b : memory.blocks) {
        data.append(hexJson(b.data));
        lockKnown = lockKnown && (b.locked >= 0 || b.data.isEmpty());
    }
    // ICODE SLIX2: SL2S2602 Tables 72, 73
    const type5::NxpInfo &nxp = memory.nxp;
    const QJsonValue pages = nxp.valid
        ? QJsonValue(QJsonObject{{u"pointer"_s, nxp.pointer},
                                 {u"conditions"_s, hex(QByteArray(1, char(nxp.conditions)))},
                                 {u"locked"_s, nxp.protectionLocked()}})
        : QJsonValue(QJsonValue::Null);
    return QJsonObject{{u"block_size"_s, memory.blockSize},
                       {u"blocks"_s, data},
                       {u"locked"_s, lockKnown ? QJsonValue(numbers(memory.lockedBlocks()))
                                               : QJsonValue(QJsonValue::Null)},
                       {u"ndef"_s, ndefJson(message, found)},
                       {u"page_protection"_s, pages}};
}

QJsonObject readerJson(const ReaderInfo &info)
{
    QJsonArray readers;
    for (const ReaderInfo::Frontend &f : info.readers()) {
        readers.append(QJsonObject{{u"chip"_s, textJson(f.chip)},
                                   {u"version"_s, textJson(f.version)},
                                   {u"rf"_s, strings(f.rf)},
                                   {u"raw"_s, strings(f.raw)},
                                   {u"bus"_s, textJson(f.bus)}});
    }
    return {{u"device"_s, info.device()},
            {u"firmware"_s, info.firmware()},
            {u"protocol"_s, info.protocol()},
            {u"mcu"_s, textJson(info.mcu())},
            {u"board"_s, textJson(info.board())},
            {u"supported"_s, info.isSupported()},
            {u"max_line"_s, info.maxLine()},
            {u"max_data"_s, info.maxData()},
            {u"commands"_s, strings(info.commands())},
            {u"readers"_s, readers},
            {u"chips"_s, strings(info.chips())},
            {u"events"_s, strings(info.events())}};
}

QJsonObject analysisJson(const taganalysis::Report &report, bool passwordSaved)
{
    const tagreset::Plan plan = tagreset::plan(report, passwordSaved);
    QJsonValue mismatch(QJsonValue::Null);
    if (report.wrongType()) {
        const QByteArray &b = report.wrongTypeBlock0;
        mismatch = QJsonObject{{u"sak"_s, hex(b.mid(5, 1))},
                               {u"atqa"_s, hex(QByteArray().append(b.at(7)).append(b.at(6)))}};
    }
    const QJsonObject tag = identityJson(report.identity);
    QJsonObject o{{u"tag"_s, tag},
                  {u"content"_s, contentKey(report.content)},
                  {u"content_detail"_s, textJson(report.contentDetail)},
                  {u"type_mismatch"_s, mismatch},
                  {u"reset"_s, QJsonObject{{u"possible"_s, plan.possible()},
                                           {u"steps"_s, strings(plan.steps)},
                                           {u"keeps"_s, strings(plan.keeps)},
                                           {u"blockers"_s, strings(plan.blockers)}}},
                  {u"text"_s, strings(taganalysis::describe(report, {tagreset::summary(plan)}))}};
    // Details under the name of the family
    QJsonValue details(QJsonValue::Null);
    if (report.family == taganalysis::Family::Classic) {
        QJsonArray sectors;
        int open = 0;
        for (const taganalysis::Sector &s : report.sectors) {
            open += s.opened() ? 1 : 0;
            // A saved password is never printed
            const bool saved = s.keyB.source == tagkeys::Source::Password && !s.keyB.isEmpty();
            sectors.append(QJsonObject{{u"sector"_s, s.index},
                                       {u"kind"_s, kindKey(s.kind)},
                                       {u"key_a"_s, hexJson(s.keyA.key)},
                                       {u"key_b"_s, hexJson(saved ? QByteArray() : s.keyB.key)},
                                       {u"key_b_from_password"_s, saved},
                                       {u"access_bits"_s, hexJson(s.access)}});
        }
        details = QJsonObject{{u"sectors"_s, sectors},
                              {u"sectors_open"_s, open},
                              {u"block0_writable"_s, report.block0Writable < 0
                                                         ? QJsonValue(QJsonValue::Null)
                                                         : QJsonValue(report.block0Writable == 1)}};
    } else if (report.family == taganalysis::Family::Type5) {
        details = type5Json(report);
    } else if (report.ntag.isValid()) {
        details = ntagJson(report.ntag);
    }
    const QString family = tag.value(u"family"_s).toString();
    if (!family.isEmpty())
        o.insert(family, details);
    return o;
}

QJsonObject openSpoolJson(const OpenSpoolData &d)
{
    QJsonObject o{{u"type"_s, d.type},
                  {u"brand"_s, d.brand},
                  {u"color_hex"_s, d.colorHex},
                  {u"min_temp"_s, d.minTemp},
                  {u"max_temp"_s, d.maxTemp}};
    o.insert(u"color_name"_s, textJson(d.colorName));
    o.insert(u"material"_s, textJson(d.material));
    o.insert(u"weight"_s, numberJson(d.weight));
    o.insert(u"diameter"_s, numberJson(d.diameter));
    o.insert(u"note"_s, textJson(d.note));
    return o;
}

QJsonObject bambuJson(const BambuDump &dump)
{
    QJsonArray blocks;
    for (int b = 0; b < BambuDump::BlockCount; ++b)
        blocks.append(hex(dump.data.mid(b * BambuDump::BlockSize, BambuDump::BlockSize)));
    return {{u"uid"_s, dump.uid},
            {u"material"_s, textJson(dump.material())},
            {u"filament_name"_s, textJson(dump.filamentName())},
            {u"variant_id"_s, textJson(dump.variantId())},
            {u"color_rgba"_s, dump.colorRgba().remove(u'#')},
            {u"production_date"_s, textJson(dump.productionDate())},
            {u"blocks"_s, blocks}};
}

QStringList bambuKeys(const QString &uid)
{
    QStringList keys;
    for (const QByteArray &key : BambuDump::deriveKeysA(QByteArray::fromHex(uid.toLatin1())))
        keys << QString::fromLatin1(key.toHex().toUpper());
    return keys;
}

QStringList bambuKeyLines(const QString &uid, const QStringList &keys)
{
    QStringList lines{tr("Bambu keys (key A) for UID %1:").arg(uid)};
    for (qsizetype i = 0; i < keys.size(); ++i)
        lines << tr("  Sector %1: %2").arg(i, 2, 10, QLatin1Char(' ')).arg(keys.at(i));
    return lines;
}

} // namespace tagreport

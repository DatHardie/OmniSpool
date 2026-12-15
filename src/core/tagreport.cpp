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

// Stable JSON names, never translated
QString modeKey(tagid::Mode mode)
{
    switch (mode) {
    case tagid::Mode::Spoolman:
        return u"spoolman"_s;
    case tagid::Mode::OpenSpool:
        return u"openspool"_s;
    case tagid::Mode::OpenPrintTag:
        return u"openprinttag"_s;
    case tagid::Mode::BambuRead:
        return u"bambu_read"_s;
    case tagid::Mode::BambuClone:
        return u"bambu_clone"_s;
    }
    return {};
}

QString familyKey(taganalysis::Family family)
{
    switch (family) {
    case taganalysis::Family::None:
        return u"none"_s;
    case taganalysis::Family::Classic:
        return u"classic"_s;
    case taganalysis::Family::Ntag:
        return u"ntag"_s;
    case taganalysis::Family::Other:
        return u"other"_s;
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

} // namespace

namespace tagreport {

QStringList tagInfoLines(const tagid::Identity &identity)
{
    QStringList lines{tagid::describe(identity)};
    for (const QString &line : tagid::magicDescriptions(identity))
        lines << u"  "_s + line;
    lines << tr("Modes:");
    for (const tagid::ModeFit &fit : tagid::modes(identity)) {
        //: %1 = mode, %2 = possible or not, %3 = note
        lines << tr("  %1: %2 (%3)")
                     .arg(tagid::modeName(fit.mode),
                          fit.possible ? tr("possible") : tr("not possible"), fit.note);
    }
    return lines;
}

QJsonObject identityJson(const tagid::Identity &identity)
{
    return {{u"uid"_s, identity.uid},
            {u"type"_s, identity.type},
            {u"atqa"_s, identity.atqa},
            {u"sak"_s, identity.sak},
            {u"chip"_s, identity.chipName()},
            {u"magic"_s, strings(identity.magic)},
            {u"magic_checked"_s, identity.magicChecked}};
}

QJsonObject tagInfoJson(const tagid::Identity &identity)
{
    QJsonArray modes;
    for (const tagid::ModeFit &fit : tagid::modes(identity)) {
        modes.append(QJsonObject{{u"mode"_s, modeKey(fit.mode)},
                                 {u"possible"_s, fit.possible},
                                 {u"note"_s, fit.note}});
    }
    QJsonObject o = identityJson(identity);
    o.insert(u"modes"_s, modes);
    return o;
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

QJsonObject scanJson(const QJsonObject &response)
{
    QJsonArray sectors;
    for (const QJsonValue &v : response.value(proto::str(SP_KEY_SECTORS)).toArray()) {
        const QJsonObject s = v.toObject();
        sectors.append(QJsonObject{{u"sector"_s, s.value(proto::str(SP_KEY_SECTOR)).toInt()},
                                   {u"key"_s, s.value(proto::str(SP_KEY_KEY)).toString()},
                                   {u"slot"_s, s.value(proto::str(SP_KEY_SLOT)).toString()},
                                   {u"read"_s, s.value(proto::str(SP_KEY_READ)).toBool()},
                                   {u"write"_s, s.value(proto::str(SP_KEY_WRITE)).toBool()}});
    }
    return {{u"uid"_s, response.value(proto::str(SP_KEY_UID)).toString()},
            {u"type"_s, response.value(proto::str(SP_KEY_TYPE)).toString()},
            {u"sectors"_s, sectors},
            {u"writable"_s, scanWritable(response)}};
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
    bool ok = false;
    const QList<ndef::Record> records = ndef::decodeMessage(message, &ok);
    if (!found)
        lines << tr("  No NDEF message.");
    else if (!ok)
        lines << tr("  NDEF message (%1 bytes) is empty or damaged.").arg(message.size());
    for (const ndef::Record &r : records) {
        lines << tr("  NDEF record: TNF %1, type \"%2\", %3 bytes")
                     .arg(r.tnf)
                     .arg(QString::fromUtf8(r.type))
                     .arg(r.payload.size());
    }
    // Memory by page, from page 4
    for (qsizetype i = 0; i + 4 <= tag.data.size(); i += 16)
        lines << u"  %1: %2"_s.arg(4 + i / 4, 3).arg(hexSpaced(tag.data.mid(i, 16)));
    return lines;
}

QJsonObject ntagJson(const ntag::TagInfo &tag)
{
    bool found = false;
    const QByteArray message = ndef::findTlvMessage(tag.data, &found);
    bool ok = false;
    QJsonArray records;
    for (const ndef::Record &r : ndef::decodeMessage(message, &ok)) {
        records.append(QJsonObject{{u"tnf"_s, int(r.tnf)},
                                   {u"type"_s, QString::fromUtf8(r.type)},
                                   {u"size"_s, int(r.payload.size())}});
    }
    return {{u"uid"_s, tag.uid},
            {u"type"_s, tag.type},
            {u"pages"_s, tag.pages},
            {u"cc"_s, hex(tag.cc)},
            {u"lock"_s, hex(tag.lock)},
            {u"auth0"_s, tag.auth0},
            {u"access"_s, tag.access},
            {u"formatted"_s, tag.isFormatted()},
            {u"password_protected"_s, tag.isPasswordProtected()},
            {u"read_only"_s, tag.isReadOnly()},
            {u"ndef_capacity"_s, tag.ndefCapacity()},
            {u"ndef"_s, QJsonObject{{u"found"_s, found},
                                    {u"valid"_s, found && ok},
                                    {u"size"_s, int(message.size())},
                                    {u"records"_s, records}}},
            {u"data"_s, hex(tag.data)}};
}

QJsonObject readerJson(const ReaderInfo &info)
{
    QJsonArray readers;
    for (const ReaderInfo::Frontend &f : info.readers()) {
        readers.append(QJsonObject{{u"chip"_s, f.chip},
                                   {u"version"_s, f.version},
                                   {u"rf"_s, strings(f.rf)},
                                   {u"raw"_s, strings(f.raw)},
                                   {u"bus"_s, f.bus}});
    }
    return {{u"device"_s, info.device()},
            {u"firmware"_s, info.firmware()},
            {u"protocol"_s, info.protocol()},
            {u"mcu"_s, info.mcu()},
            {u"supported"_s, info.isSupported()},
            {u"max_line"_s, info.maxLine()},
            {u"max_data"_s, info.maxData()},
            {u"commands"_s, strings(info.commands())},
            {u"readers"_s, readers},
            {u"chips"_s, strings(info.chips())},
            {u"events"_s, strings(info.events())}};
}

QJsonObject analysisJson(const taganalysis::Report &report)
{
    QJsonArray sectors;
    int open = 0;
    for (const taganalysis::Sector &s : report.sectors) {
        if (s.opened())
            ++open;
        sectors.append(QJsonObject{{u"sector"_s, s.index},
                                   {u"kind"_s, kindKey(s.kind)},
                                   {u"key_a"_s, hex(s.keyA.key)},
                                   // null: a saved password, never printed
                                   {u"key_b"_s, s.keyB.source == tagkeys::Source::Password
                                                        && !s.keyB.isEmpty()
                                                    ? QJsonValue(QJsonValue::Null)
                                                    : QJsonValue(hex(s.keyB.key))},
                                   {u"access"_s, hex(s.access)}});
    }
    const tagreset::Plan plan = tagreset::plan(report);
    QJsonObject o{{u"tag"_s, identityJson(report.identity)},
                  {u"family"_s, familyKey(report.family)},
                  {u"content"_s, contentKey(report.content)},
                  {u"content_detail"_s, report.contentDetail},
                  {u"reset"_s, QJsonObject{{u"possible"_s, plan.possible()},
                                           {u"steps"_s, strings(plan.steps)},
                                           {u"keeps"_s, strings(plan.keeps)},
                                           {u"blockers"_s, strings(plan.blockers)}}},
                  {u"text"_s, strings(taganalysis::describe(report, {tagreset::summary(plan)}))}};
    if (report.wrongType()) {
        const QByteArray &b = report.wrongTypeBlock0;
        o.insert(u"type_mismatch"_s, QJsonObject{{u"sak"_s, hex(b.mid(5, 1))},
                                                 {u"atqa"_s, hex(QByteArray().append(b.at(7)).append(b.at(6)))}});
    }
    if (report.family == taganalysis::Family::Classic) {
        o.insert(u"sectors"_s, sectors);
        o.insert(u"sectors_open"_s, open);
        o.insert(u"block0_writable"_s, report.block0Writable < 0
                                           ? QJsonValue(QJsonValue::Null)
                                           : QJsonValue(report.block0Writable == 1));
    }
    if (report.family == taganalysis::Family::Ntag && report.ntag.isValid())
        o.insert(u"ntag"_s, ntagJson(report.ntag));
    return o;
}

QJsonObject openSpoolJson(const OpenSpoolData &d)
{
    QJsonObject o{{u"type"_s, d.type},
                  {u"brand"_s, d.brand},
                  {u"color_hex"_s, d.colorHex},
                  {u"min_temp"_s, d.minTemp},
                  {u"max_temp"_s, d.maxTemp}};
    // Optional fields only when set
    const QList<std::pair<QString, QString>> optional{{u"color_name"_s, d.colorName},
                                                      {u"material"_s, d.material},
                                                      {u"weight"_s, d.weight},
                                                      {u"diameter"_s, d.diameter},
                                                      {u"note"_s, d.note}};
    for (const auto &[key, value] : optional) {
        if (!value.isEmpty())
            o.insert(key, value);
    }
    return o;
}

QJsonObject bambuJson(const BambuDump &dump)
{
    QJsonArray blocks;
    for (int b = 0; b < BambuDump::BlockCount; ++b)
        blocks.append(hex(dump.data.mid(b * BambuDump::BlockSize, BambuDump::BlockSize)));
    return {{u"uid"_s, dump.uid},
            {u"material"_s, dump.material()},
            {u"filament_name"_s, dump.filamentName()},
            {u"variant_id"_s, dump.variantId()},
            {u"color_rgba"_s, dump.colorRgba()},
            {u"production_date"_s, dump.productionDate()},
            {u"blocks"_s, blocks}};
}

QStringList bambuKeyLines(const QString &uid, const QStringList &keys)
{
    QStringList lines{tr("Bambu keys (key A) for UID %1:").arg(uid)};
    for (qsizetype i = 0; i < keys.size(); ++i)
        lines << tr("  Sector %1: %2").arg(i, 2, 10, QLatin1Char(' ')).arg(keys.at(i));
    return lines;
}

} // namespace tagreport

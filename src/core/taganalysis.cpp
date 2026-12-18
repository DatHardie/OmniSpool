#include "taganalysis.h"

#include "bambudumpstore.h"
#include "mfc.h"
#include "ndef.h"
#include "openprinttag.h"
#include "openspool.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;

namespace taganalysis {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("taganalysis", text);
}

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

// NDEF message in the MAD sectors
QByteArray classicNdef(const Report &report, bool *found)
{
    *found = false;
    const QList<Sector> &s = report.sectors;
    if (s.isEmpty() || s.at(0).blocks.size() < 48)
        return {};
    const QByteArray sector16 = s.size() > 16 && s.at(16).blocks.size() >= 48
        ? s.at(16).blocks.left(48)
        : QByteArray();
    const mfc::Mad mad = mfc::parseMad(s.at(0).blocks.mid(16, 32),
                                       sector16.isEmpty() ? QByteArray() : sector16.left(48));
    if (!mad.ok || mad.ndefSectors.isEmpty())
        return {};
    QByteArray area;
    for (int n : mad.ndefSectors) {
        if (n >= s.size() || s.at(n).blocks.isEmpty())
            return {};
        area += mfc::dataArea(s.at(n).blocks, mfc::firstBlock(n));
    }
    return ndef::findTlvMessage(area, found);
}

// Content of an NDEF message
Content ndefContent(const QByteArray &message, bool found, QString *detail)
{
    if (!found)
        return Content::Unknown;
    if (message.isEmpty())
        return Content::Empty;
    OpenSpoolData data;
    QString error;
    if (openspool::fromNdefMessage(message, &data, &error)) {
        *detail = u"%1, %2, #%3"_s.arg(data.type, data.brand, data.colorHex);
        return Content::OpenSpool;
    }
    *detail = tr("NDEF message, %1 bytes").arg(message.size());
    return Content::Ndef;
}

void evaluateClassic(Report *report)
{
    QList<Sector> &sectors = report->sectors;
    int transport = 0, bambu = 0;
    bool dataZero = true;
    for (Sector &s : sectors) {
        s.kind = classify(s);
        transport += s.kind == SectorKind::Transport ? 1 : 0;
        bambu += s.kind == SectorKind::Bambu ? 1 : 0;
        const QByteArray data = mfc::dataArea(s.blocks, mfc::firstBlock(s.index));
        const QByteArray tail = s.index == 0 ? data.mid(16) : data;
        if (s.blocks.isEmpty() || tail.count('\0') != tail.size())
            dataZero = false;
    }
    const int n = int(sectors.size());
    if (n > 0 && transport == n && dataZero) {
        report->content = Content::Empty;
        return;
    }
    if (n == 16 && bambu == n) {
        QByteArray all;
        for (const Sector &s : sectors)
            all += s.blocks;
        BambuDump dump;
        dump.uid = report->identity.uid;
        dump.data = all;
        report->content = Content::Bambu;
        QStringList parts{dump.material(), dump.filamentName()};
        parts.removeAll(QString());
        report->contentDetail = parts.join(u" / "_s);
        return;
    }
    bool found = false;
    const QByteArray message = classicNdef(*report, &found);
    report->content = ndefContent(message, found, &report->contentDetail);
    if (report->content == Content::Unknown && transport > 0)
        report->content = Content::Partial;
}

void evaluateNtag(Report *report)
{
    const ntag::TagInfo &tag = report->ntag;
    if (!tag.isValid())
        return;
    bool found = false;
    const QByteArray message = ndef::findTlvMessage(tag.data, &found);
    report->content = ndefContent(message, found, &report->contentDetail);
    if (!found && tag.data.count('\0') == tag.data.size())
        report->content = Content::Empty;
}

void evaluateType5(Report *report)
{
    if (!report->type5.isRead())
        return;
    const QByteArray data = report->type5.data(report->identity.uid);
    bool found = false;
    const QByteArray message = type5::ndefMessage(data, &found);
    bool ok = false;
    for (const ndef::Record &r : ndef::decodeMessage(message, &ok)) {
        // OpenPrintTag docs_src/nfc_data_format.md, section 2
        if (r.tnf == ndef::TnfMimeMedia && r.type == opt::MimeType) {
            report->content = Content::OpenPrintTag;
            const opt::Record record = opt::parseTag(data);
            QJsonObject unknown;
            const QJsonObject main = opt::toJson(opt::Spec::shipped(), opt::Region::Main,
                                                 record.main.section, &unknown);
            QStringList parts;
            for (const char *key : {"material_type", "brand_name", "material_name", "primary_color"})
                parts << main.value(QLatin1StringView(key)).toVariant().toString();
            parts.removeAll(QString());
            report->contentDetail = parts.join(u", "_s);
            return;
        }
    }
    report->content = ndefContent(message, found, &report->contentDetail);
    if (!found && !data.isEmpty() && data.count('\0') == data.size()
        && report->type5.unreadableBlocks().isEmpty())
        report->content = Content::Empty;
}

// Bambu and dump keys differ per sector
bool perSector(const tagkeys::Key &key)
{
    return key.source == tagkeys::Source::Bambu || key.source == tagkeys::Source::Dump;
}

QString keyText(const tagkeys::Key &key, bool range)
{
    // Never print a saved password
    if (key.source == tagkeys::Source::Password)
        return tagkeys::sourceName(key.source);
    const QString value = range && perSector(key) ? tr("per sector") : hex(key.key);
    return value + u" ("_s + tagkeys::sourceName(key.source) + u')';
}

bool sameKey(const tagkeys::Key &a, const tagkeys::Key &b)
{
    return a.source == b.source && (a.key == b.key || perSector(a));
}

// Neighbouring sectors that read alike
bool sameRow(const Sector &a, const Sector &b)
{
    return a.opened() == b.opened() && sameKey(a.keyA, b.keyA) && sameKey(a.keyB, b.keyB)
        && a.keyB.isEmpty() == b.keyB.isEmpty() && a.access == b.access;
}

QString accessText(const QByteArray &access, const QString &indent)
{
    mfc::Conditions c;
    if (!mfc::decodeAccess(access, &c))
        return tr("invalid");
    QString data;
    if (c[0] == c[1] && c[1] == c[2]) {
        data = mfc::dataAccessText(c[0]);
    } else {
        QStringList blocks;
        for (int i = 0; i < 3; ++i)
            blocks << tr("block %1: %2").arg(i).arg(mfc::dataAccessText(c[i]));
        data = blocks.join(u"; "_s);
    }
    return tr("data: %1").arg(data) + u'\n' + indent
         + tr("trailer: %1").arg(mfc::trailerAccessText(c[3]));
}

QStringList classicTable(const Report &report)
{
    QList<QStringList> rows;
    QStringList accessSeen;
    for (int i = 0; i < report.sectors.size();) {
        const Sector &s = report.sectors.at(i);
        int last = i;
        while (last + 1 < report.sectors.size() && sameRow(s, report.sectors.at(last + 1)))
            ++last;
        QList<int> range;
        for (int k = i; k <= last; ++k)
            range << report.sectors.at(k).index;
        if (!s.opened()) {
            rows << QStringList{sectorList(range), tr("no known key fits")};
        } else {
            const bool many = range.size() > 1;
            rows << QStringList{sectorList(range), keyText(s.keyA, many),
                                s.keyB.isEmpty() ? tr("unknown") : keyText(s.keyB, many),
                                s.access.isEmpty() ? u"-"_s : hex(s.access)};
            if (!s.access.isEmpty() && !accessSeen.contains(hex(s.access)))
                accessSeen << hex(s.access);
        }
        i = last + 1;
    }
    const QStringList head{tr("Sector"), tr("Key A"), tr("Key B"), tr("Access bits")};
    QList<int> width;
    for (int c = 0; c < head.size(); ++c) {
        int w = int(head.at(c).size());
        for (const QStringList &r : rows) {
            if (r.size() == head.size())
                w = qMax(w, int(r.at(c).size()));
        }
        width << w;
    }
    const auto line = [&width](const QStringList &cells) {
        QString text;
        for (int c = 0; c < cells.size(); ++c)
            text += c + 1 < cells.size() ? cells.at(c).leftJustified(width.at(c) + 2) : cells.at(c);
        return text;
    };
    QStringList out{line(head)};
    for (const QStringList &r : rows)
        out << line(r);
    if (!accessSeen.isEmpty()) {
        out << QString() << tr("Access bits:");
        const QString indent(8, u' ');
        for (const QString &a : accessSeen)
            out << a + u"  "_s + accessText(QByteArray::fromHex(a.toLatin1()), indent);
    }
    return out;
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
    const QByteArray access = s.access;
    if (s.keyA.key == mfc::transportKey() && access == QByteArray::fromHex("FF0780"))
        return SectorKind::Transport;
    if (s.keyA.source == tagkeys::Source::Bambu && access == QByteArray::fromHex("878787"))
        return SectorKind::Bambu;
    if (s.keyA.key == mfc::madKeyA() && (s.index == 0 || s.index == 16))
        return SectorKind::Mad;
    if (s.keyA.key == mfc::ndefKeyA())
        return SectorKind::Ndef;
    return SectorKind::Other;
}

void evaluate(Report *report)
{
    report->content = Content::Unknown;
    report->contentDetail.clear();
    if (report->family == Family::Classic)
        evaluateClassic(report);
    else if (report->family == Family::Ntag)
        evaluateNtag(report);
    else if (report->family == Family::Type5)
        evaluateType5(report);
}

QByteArray ntagDeliveryData(const QString &type, int bytes)
{
    QByteArray head;
    if (type == "NTAG213"_L1)
        head = QByteArray::fromHex("0103A00C340300FE"); // Table 5
    else if (type == "NTAG215"_L1 || type == "NTAG216"_L1)
        head = QByteArray::fromHex("0300FE00"); // Tables 6, 7
    if (head.isEmpty() || bytes < head.size())
        return {};
    return head + QByteArray(bytes - head.size(), '\0'); // rest undefined: 00
}

QString contentName(Content content)
{
    switch (content) {
    case Content::Unknown:
        return tr("unknown");
    case Content::Empty:
        return tr("empty");
    case Content::OpenSpool:
        return u"OpenSpool"_s;
    case Content::Ndef:
        return tr("NDEF, not OpenSpool");
    case Content::Bambu:
        return u"Bambu Lab"_s;
    case Content::Partial:
        return tr("partly in the transport state");
    case Content::OpenPrintTag:
        return u"OpenPrintTag"_s;
    }
    return {};
}

QList<Field> summary(const Report &report)
{
    if (!report.identity.isValid())
        return {{tr("Chip:"), {tr("No tag identified.")}}};
    QList<Field> out{{tr("Chip:"), {tagid::describe(report.identity)}}};
    const QString origin = tagid::originWarning(report.identity);
    if (!origin.isEmpty())
        out.first().lines << origin;
    if (report.family == Family::Classic)
        out << Field{tr("Magic:"), tagid::magicDescriptions(report.identity)};
    QString content = contentName(report.content);
    if (!report.contentDetail.isEmpty())
        content += u" ("_s + report.contentDetail + u')';
    out << Field{tr("Content:"), {content}};
    if (report.family == Family::Classic) {
        int opened = 0;
        for (const Sector &s : report.sectors)
            opened += s.opened() ? 1 : 0;
        out << Field{tr("Sectors:"), {tr("%1 of %2 open with known keys")
                                          .arg(opened)
                                          .arg(report.sectors.size())}};
        out << Field{tr("Block 0:"),
                     {report.block0Writable == 1
                          ? tr("writable (magic card)")
                      : report.block0Writable == 0
                          ? tr("not writable (original chip, sealed or write-once card)")
                          : tr("not checked (needs a reader chip that can test it and a "
                               "known key A of sector 0)")}};
    } else if (report.family == Family::Ntag) {
        if (!report.ntag.isValid())
            return out << Field{tr("Memory:"), {tr("NTAG memory could not be read.")}};
        out << Field{tr("Memory:"), {ntag::describe(report.ntag)}};
        if (report.ntag.isPasswordProtected())
            out << Field{tr("Password:"), {report.ntagPassword.isEmpty()
                                               ? tr("set, not known to OmniSpool")
                                               : tr("set, the stored password fits")}};
        const QByteArray cc = ntag::defaultCc(report.ntag.type);
        if (report.ntag.cc != cc)
            out << Field{tr("CC:"), {tr("%1, delivered as %2").arg(hex(report.ntag.cc), hex(cc))}};
    } else if (report.family == Family::Type5) {
        const type5::Memory &m = report.type5;
        if (!m.isRead())
            return out << Field{tr("Memory:"), {tr("The memory could not be read.")}};
        QStringList lines{tr("%1 blocks of %2 bytes").arg(m.blocks.size()).arg(m.blockSize)};
        if (const QList<int> locked = m.lockedBlocks(); !locked.isEmpty())
            //: %1 = block list
            lines << tr("Locked: %1").arg(sectorList(locked));
        if (const QList<int> closed = m.unreadableBlocks(); !closed.isEmpty())
            //: %1 = block list
            lines << tr("Not readable: %1").arg(sectorList(closed));
        out << Field{tr("Memory:"), lines};
        // ICODE SLIX2 PROTECT PAGE, SL2S2602 Table 30
        const type5::NxpInfo &nxp = m.nxp;
        if (nxp.valid) {
            QStringList pages;
            const auto page = [&pages](int first, int last, bool read, bool write) {
                if (first > last || (!read && !write))
                    return;
                //: %1 = block range
                pages << (read ? tr("blocks %1: read and write need a password")
                               : tr("blocks %1: writing needs a password"))
                             .arg(first == last ? QString::number(first)
                                                : u"%1–%2"_s.arg(first).arg(last));
            };
            page(0, nxp.pointer - 1, nxp.conditions & 0x01, nxp.writeProtectedL());
            page(nxp.pointer, int(m.blocks.size()) - 2, nxp.conditions & 0x10, nxp.writeProtectedH());
            if (pages.isEmpty())
                pages << tr("none");
            if (nxp.protectionLocked())
                pages << tr("locked for good");
            out << Field{tr("Password:"), pages};
        }
    } else if (report.wrongType()) {
        const QByteArray &b = report.wrongTypeBlock0;
        //: %1 = SAK, %2 = ATQA, both hex
        out << Field{tr("Block 0:"),
                     {tr("SAK %1 and ATQA %2 make this MIFARE Classic magic tag claim another "
                         "type, so readers no longer treat it as MIFARE Classic.")
                          .arg(hex(b.mid(5, 1)), hex(QByteArray().append(b.at(7)).append(b.at(6))))}};
    } else {
        out << Field{tr("Memory:"), {tr("Analysis of the memory is implemented for MIFARE "
                                        "Classic and NTAG213/215/216.")}};
    }
    return out;
}

QStringList details(const Report &report)
{
    if (report.family == Family::Classic && !report.sectors.isEmpty())
        return classicTable(report);
    return {};
}

QStringList describe(const Report &report, const QList<Field> &extra)
{
    const QList<Field> fields = summary(report) + extra;
    int width = 0;
    for (const Field &f : fields)
        width = qMax(width, int(f.label.size()));
    const QString title = tr("Tag %1").arg(report.identity.uid);
    QStringList out{u"── "_s + title + u' ' + QString(qMax(3, 40 - int(title.size())), u'─')};
    for (const Field &f : fields) {
        for (int i = 0; i < f.lines.size(); ++i)
            out << (i == 0 ? f.label : QString()).leftJustified(width + 2) + f.lines.at(i);
    }
    const QStringList more = details(report);
    if (!more.isEmpty())
        out << QString() << more;
    return out;
}

QString sectorList(const QList<int> &sectors)
{
    QStringList parts;
    for (int i = 0; i < sectors.size();) {
        int last = i;
        while (last + 1 < sectors.size() && sectors.at(last + 1) == sectors.at(last) + 1)
            ++last;
        parts << (last == i ? QString::number(sectors.at(i))
                            : u"%1–%2"_s.arg(sectors.at(i)).arg(sectors.at(last)));
        i = last + 1;
    }
    return parts.join(u", "_s);
}

} // namespace taganalysis

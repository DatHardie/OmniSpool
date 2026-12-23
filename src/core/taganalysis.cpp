#include "taganalysis.h"

#include "corebridge.h"
#include "mfc.h"
#include "openprinttag.h"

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

osc::taganalysis::Sector toCore(const Sector &s)
{
    osc::taganalysis::Sector c;
    c.index = s.index;
    c.keyA = tagkeys::toCore(s.keyA);
    c.keyB = tagkeys::toCore(s.keyB);
    c.keyBReadable = s.keyBReadable;
    c.access = corebridge::toBytes(s.access);
    c.gpb = s.gpb;
    c.blocks = corebridge::toBytes(s.blocks);
    c.kind = s.kind;
    return c;
}

osc::taganalysis::Report toCore(const Report &r)
{
    osc::taganalysis::Report c;
    c.identity = tagid::toCore(r.identity);
    c.family = r.family;
    for (const Sector &s : r.sectors)
        c.sectors.push_back(toCore(s));
    c.block0Writable = r.block0Writable;
    c.wrongTypeBlock0 = corebridge::toBytes(r.wrongTypeBlock0);
    c.wrongTypeKey = corebridge::toBytes(r.wrongTypeKey);
    c.wrongTypeKeyB = r.wrongTypeKeyB;
    c.ntag = ntag::toCore(r.ntag);
    c.ntagPassword = corebridge::toBytes(r.ntagPassword);
    for (const QByteArray &password : r.ntagRefused)
        c.ntagRefused.push_back(corebridge::toBytes(password));
    c.type5 = type5::toCore(r.type5);
    c.content = r.content;
    if (!r.contentDetail.isEmpty())
        c.contentDetail = osc::Text("", "%1").arg(corebridge::toStd(r.contentDetail));
    return c;
}

Report fromCore(const osc::taganalysis::Report &c)
{
    using corebridge::orNullBytes;
    Report r;
    r.identity = tagid::fromCore(c.identity);
    r.family = c.family;
    for (const osc::taganalysis::Sector &s : c.sectors)
        r.sectors.append({s.index, tagkeys::fromCore(s.keyA), tagkeys::fromCore(s.keyB), s.keyBReadable,
                          orNullBytes(s.access), s.gpb, orNullBytes(s.blocks), s.kind});
    r.block0Writable = c.block0Writable;
    r.wrongTypeBlock0 = orNullBytes(c.wrongTypeBlock0);
    r.wrongTypeKey = orNullBytes(c.wrongTypeKey);
    r.wrongTypeKeyB = c.wrongTypeKeyB;
    r.ntag = ntag::fromCore(c.ntag);
    r.ntagPassword = orNullBytes(c.ntagPassword);
    for (const osc::Bytes &password : c.ntagRefused)
        r.ntagRefused.append(corebridge::toQByteArray(password));
    r.type5 = type5::fromCore(c.type5);
    r.content = c.content;
    r.contentDetail = corebridge::orNull(c.contentDetail);
    return r;
}

int Sector::trailerCondition() const
{
    return toCore(*this).trailerCondition();
}

SectorKind classify(const Sector &s)
{
    return osc::taganalysis::classify(toCore(s));
}

void evaluate(Report *report)
{
    osc::taganalysis::Report c = toCore(*report);
    osc::taganalysis::evaluate(&c, corebridge::parseJsonObject, &opt::Spec::shipped().core());
    for (qsizetype i = 0; i < report->sectors.size(); ++i)
        report->sectors[i].kind = c.sectors[size_t(i)].kind;
    report->content = c.content;
    report->contentDetail = corebridge::orNull(c.contentDetail);
}

QByteArray ntagDeliveryData(const QString &type, int bytes)
{
    return corebridge::orNullBytes(osc::taganalysis::ntagDeliveryData(corebridge::toStd(type), bytes));
}

QString contentName(Content content)
{
    return corebridge::orNull(osc::taganalysis::contentName(content));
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
    QString content = taganalysis::contentName(report.content);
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
                                           : corebridge::toBytes(report.ntagPassword) == osc::tagkeys::factoryPassword()
                                               ? tr("set, the factory password fits")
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
            page(0, nxp.pointer - 1, nxp.readProtectedL(), nxp.writeProtectedL());
            page(nxp.pointer, int(m.blocks.size()) - 2, nxp.readProtectedH(), nxp.writeProtectedH());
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
    return corebridge::orNull(osc::taganalysis::sectorList(std::vector<int>(sectors.begin(), sectors.end())));
}

QString sectorText(const QList<int> &sectors, const QString &reason)
{
    return corebridge::toQString(osc::taganalysis::sectorText(std::vector<int>(sectors.begin(), sectors.end()),
                                                              corebridge::shown(reason)));
}

} // namespace taganalysis

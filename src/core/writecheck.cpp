#include "writecheck.h"

#include "mfc.h"
#include "ntag.h"
#include "openprinttagwrite.h"
#include "tagclone.h"
#include "tagidentity.h"
#include "tagreset.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;
using namespace taganalysis;

namespace writecheck {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("writecheck", text);
}

// Collects sectors per reason
class Reasons
{
public:
    void add(int sector, const QString &reason)
    {
        const int i = int(m_reasons.indexOf(reason));
        if (i >= 0) {
            m_sectors[i] << sector;
            return;
        }
        m_reasons << reason;
        m_sectors << QList<int>{sector};
    }
    QStringList list() const
    {
        QStringList out;
        for (int i = 0; i < m_reasons.size(); ++i) {
            //: %1 = sector list, %2 = reason
            const bool one = m_sectors.at(i).size() == 1;
            out << (one ? QCoreApplication::translate("writecheck", "Sector %1: %2")
                        : QCoreApplication::translate("writecheck", "Sectors %1: %2"))
                       .arg(sectorList(m_sectors.at(i)), m_reasons.at(i));
        }
        return out;
    }

private:
    QStringList m_reasons;
    QList<QList<int>> m_sectors;
};

// MF1S50YYX_V1 Table 8: 000, 011, 100, 110
bool dataWritable(quint8 condition)
{
    return condition == 0 || condition == 3 || condition == 4 || condition == 6;
}

QStringList wrongFamily(const Report &report)
{
    if (report.family == Family::None)
        return {tr("No tag identified.")};
    return {tr("OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.")};
}

QStringList classicNdef(const Report &report, const QByteArray &message)
{
    const int blocks = report.identity.classicBlocks();
    if (blocks != 64 && blocks != 256)
        return {tr("OmniSpool writes NDEF only on MIFARE Classic 1K and 4K.")};
    if (report.content == Content::Bambu)
        return {tr("The tag holds Bambu Lab data.")};
    Reasons reasons;
    for (const Sector &s : report.sectors) {
        mfc::Conditions c;
        if (!s.opened()) {
            reasons.add(s.index, tr("no known key fits."));
        } else if (s.kind != SectorKind::Transport && s.kind != SectorKind::Mad
                   && s.kind != SectorKind::Ndef) {
            reasons.add(s.index, tr("neither blank nor NDEF formatted."));
        } else if (s.kind == SectorKind::Ndef && mfc::decodeAccess(s.access, &c)
                   && !dataWritable(c[0])) {
            reasons.add(s.index, tr("locked for good (access bits %1).")
                                     .arg(QString::fromLatin1(s.access.toHex().toUpper())));
        }
    }
    QStringList out = reasons.list();
    QString error;
    mfc::planNdef(blocks, message, mfc::Protection::None, {}, &error);
    if (!error.isEmpty())
        out << error;
    return out;
}

} // namespace

QStringList openSpool(const Report &report, const QByteArray &ndefMessage, TagProtection protection)
{
    switch (report.family) {
    case Family::Ntag: {
        if (!report.ntag.isValid())
            return {tr("The NTAG memory could not be read, not even with the stored passwords.")};
        const QString error = ntag::planWrite(report.ntag, ndefMessage).error;
        if (!error.isEmpty())
            return {error};
        // Protection lives in the configuration pages
        const bool changes = protection == TagProtection::Password || protection == TagProtection::Lock
                             || (protection == TagProtection::None
                                 && report.ntag.isPasswordProtected());
        if (changes && (report.ntag.access & 0x40))
            return {tr("The configuration is locked for good (CFGLCK); the protection of this tag "
                       "cannot be changed.")};
        return {};
    }
    case Family::Classic:
        return classicNdef(report, ndefMessage);
    case Family::None:
    case Family::Type5:
    case Family::Other:
        break;
    }
    return wrongFamily(report);
}

QString noPassword()
{
    return tr("The tag has no password protection.");
}

QStringList openSpoolUnprotect(const Report &report)
{
    if (report.family == Family::Ntag) {
        if (!report.ntag.isValid())
            return {tr("The NTAG memory could not be read, not even with the stored passwords.")};
        if (!report.ntag.isPasswordProtected())
            return {noPassword()};
        if (report.ntag.access & 0x40)
            return {tr("The configuration is locked for good (CFGLCK).")};
        return {};
    }
    if (report.family != Family::Classic)
        return wrongFamily(report);
    if (report.content == Content::Bambu)
        return {tr("The tag holds Bambu Lab data.")};
    // NXP AN1304 trailers, see mfc.cpp
    const QByteArray passwordAccess = mfc::accessBytes({4, 4, 4, 3});
    const QByteArray lockAccess = mfc::accessBytes({2, 2, 2, 6});
    bool password = false;
    bool locked = false;
    for (const Sector &s : report.sectors) {
        if (s.kind != SectorKind::Ndef)
            continue;
        password = password || s.access == passwordAccess;
        locked = locked || s.access == lockAccess;
    }
    if (locked)
        return {tr("The tag is locked for good.")};
    if (!password)
        return {noPassword()};
    return {};
}

QStringList bambuClone(const Report &report)
{
    QString reason;
    switch (tagid::clonePath(report.identity, &reason)) {
    case tagid::ClonePath::None:
        return {reason};
    case tagid::ClonePath::Ufuid:
    case tagid::ClonePath::Gen4Gtu:
        return {}; // backdoor writes need no keys
    case tagid::ClonePath::Unknown:
    case tagid::ClonePath::Cuid:
    case tagid::ClonePath::Fuid:
        break;
    }
    // Both clone paths need the transport key everywhere
    QList<int> used;
    for (const Sector &s : report.sectors) {
        if (s.kind != SectorKind::Transport)
            used << s.index;
    }
    if (used.isEmpty())
        return {};
    //: %1 = sector list
    return {(used.size() == 1 ? tr("Sector %1 is not in the blank state (blank: keys "
                                   "FFFFFFFFFFFF, access bits FF0780); a full clone needs a "
                                   "blank card.")
                              : tr("Sectors %1 are not in the blank state (blank: keys "
                                   "FFFFFFFFFFFF, access bits FF0780); a full clone needs a "
                                   "blank card."))
                .arg(sectorList(used))};
}

QStringList reset(const Report &report)
{
    return tagreset::plan(report).blockers;
}

QStringList sectorScan(const Report &report)
{
    if (report.family == Family::None)
        return {tr("No tag identified.")};
    if (report.family != Family::Classic)
        return {tr("The sector scan needs a MIFARE Classic tag.")};
    return {};
}

QStringList type5Block(const Report &report, int block, const QByteArray &data)
{
    if (report.family == Family::None)
        return {tr("No tag identified.")};
    if (report.family != Family::Type5)
        return {tr("This needs an NFC-V tag (ISO 15693).")};
    const type5::Memory &memory = report.type5;
    if (!memory.isRead())
        return {tr("The memory of the tag could not be read.")};
    if (block < 0 || block >= memory.blocks.size())
        //: %1 = block, %2 = last block of the tag
        return {tr("The tag has no block %1 (last block: %2).")
                    .arg(block)
                    .arg(memory.blocks.size() - 1)};
    // WRITE SINGLE BLOCK: one byte block number
    if (block > 0xFF)
        return {tr("Only blocks 0 to 255 can be written.")};
    if (data.size() != memory.blockSize)
        //: %1 = bytes given, %2 = bytes of a block
        return {tr("A block of this tag has %2 bytes, not %1.")
                    .arg(data.size())
                    .arg(memory.blockSize)};
    if (type5::isCounterBlock(report.identity.uid, block))
        return {tr("Block 79 of an ICODE SLIX2 holds a counter, not data.")};
    const type5::Block &b = memory.blocks.at(block);
    if (b.locked == 1)
        return {tr("Block %1 is locked.").arg(block)};
    if (b.data.isEmpty())
        return {tr("Block %1 is not readable (password protection); the result could not be "
                   "checked.").arg(block)};
    if (b.locked < 0)
        return {tr("The tag does not tell whether block %1 is locked.").arg(block)};
    return {};
}

QStringList openPrintTag(const Report &report, const opt::Request &request)
{
    return opt::plan(report, request).blockers;
}

QStringList openPrintTagUnprotect(const Report &report)
{
    opt::Request request;
    request.unprotectOnly = true;
    return opt::plan(report, request).blockers;
}

QStringList tagClone(const Report &report, const tagclone::Source &source)
{
    return tagclone::plan(source, report).blockers;
}

} // namespace writecheck

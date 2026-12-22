#include "tagclone.h"

#include "magicclone.h"
#include "mfc.h"
#include "protocol.h"
#include "writecheck.h"

#include <QCoreApplication>

using namespace taganalysis;

namespace tagclone {

namespace {

constexpr int BlockSize = 16;

QString tr(const char *text)
{
    return QCoreApplication::translate("tagclone", text);
}

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

// "Sector 3: ..." or "Sectors 3-5: ..."
QString sectorText(const QList<int> &sectors, const QString &text)
{
    //: %1 = sector list, %2 = reason
    return (sectors.size() == 1 ? tr("Sector %1: %2") : tr("Sectors %1: %2"))
        .arg(sectorList(sectors), text);
}

// Access bits no key can change any more
bool frozen(quint8 trailer)
{
    return !mfc::trailerRights(trailer, false).access && !mfc::trailerRights(trailer, true).access;
}

// The same sector, but writable again
QByteArray unlocked(const mfc::Conditions &locked, bool ndef)
{
    mfc::Conditions c = locked;
    // Readable key B cannot write
    const bool keyB = !mfc::keyBReadable(c[3]);
    for (int i = 0; i < 3; ++i) {
        if (!keyB)
            c[i] = 0;
        else if (c[i] == 2)
            c[i] = ndef ? 0 : 4; // AN1304: MAD written with key B
        else if (c[i] == 1)
            c[i] = 6;
    }
    c[3] = keyB ? 3 : 1;
    return mfc::accessBytes(c);
}

void readClassic(const Report &report, Source *s)
{
    QList<int> closed, unread, noKeyB, locked;
    for (const Sector &sector : report.sectors) {
        mfc::Conditions c;
        if (!sector.opened()) {
            closed << sector.index;
            continue;
        }
        if (sector.blocks.isEmpty() || !mfc::decodeAccess(sector.access, &c)) {
            unread << sector.index;
            continue;
        }
        QByteArray access = sector.access;
        quint8 gpb = sector.gpb;
        if (frozen(c[3])) {
            locked << sector.index;
            access = unlocked(c, sector.kind == SectorKind::Ndef);
            if (gpb == 0x43) // NDEF read-only, AN1304 6.1
                gpb = 0x40;
        }
        if (sector.keyB.isEmpty())
            noKeyB << sector.index;
        const QByteArray keyB = sector.keyB.isEmpty() ? QByteArray(6, '\0') : sector.keyB.key;
        s->image += sector.blocks.chopped(BlockSize) + mfc::trailer(sector.keyA.key, access, gpb, keyB);
        s->keys.classicA << QList<tagkeys::Key>{sector.keyA};
        s->keys.classicB << QList<tagkeys::Key>{{keyB, sector.keyB.source}};
    }
    if (!closed.isEmpty())
        s->blockers << sectorText(closed, tr("no known key fits."));
    if (!unread.isEmpty())
        s->blockers << sectorText(unread, tr("key A does not read the data."));
    if (!noKeyB.isEmpty())
        s->notes << sectorText(noKeyB, tr("key B is not known (a tag never returns it); the clone "
                                          "gets 000000000000."));
    if (!locked.isEmpty())
        s->notes << sectorText(locked, tr("locked for good; the clone stays writable."));
}

void readNtag(const Report &report, Source *s)
{
    const ntag::TagInfo &tag = report.ntag;
    if (!tag.isValid()) {
        s->blockers << tr("The NTAG memory could not be read, not even with the stored passwords.");
        return;
    }
    s->cc = tag.cc;
    s->data = tag.data;
    if (tag.isPasswordProtected())
        s->notes << tr("The password protection is not copied (a tag never returns its password).");
    if (tag.isReadOnly())
        s->notes << tr("The tag is locked for good; the clone stays writable.");
}

void readType5(const Report &report, Source *s)
{
    s->memory = report.type5;
    const QList<int> unread = s->memory.unreadableBlocks();
    if (!s->memory.isRead())
        s->blockers << tr("The memory of the tag could not be read.");
    else if (!unread.isEmpty())
        //: %1 = block list
        s->blockers << tr("Blocks not readable (password protection): %1.").arg(sectorList(unread));
    if (!s->memory.lockedBlocks().isEmpty())
        s->notes << tr("Blocks are locked for good; the clone stays writable.");
}

// Steps of one sector, or why not
QString planSector(const Source &source, const Report &target, const Sector &s, bool withUid,
                   QList<CommandSequence::Step> *steps)
{
    const int first = mfc::firstBlock(s.index);
    const int count = mfc::blocksInSector(s.index);
    const int skip = s.index == 0 ? 1 : 0; // block 0 has its own step
    const QByteArray want = source.image.mid(first * BlockSize, count * BlockSize);
    const qsizetype trailerAt = qsizetype(count - 1) * BlockSize;
    const QByteArray trailer = want.mid(trailerAt);
    const bool sameData = s.blocks.size() == want.size()
                          && s.blocks.mid(skip * BlockSize, trailerAt - skip * BlockSize)
                                 == want.mid(skip * BlockSize, trailerAt - skip * BlockSize);
    const bool sameTrailer = s.keyA.key == trailer.left(6) && s.access == trailer.mid(6, 3)
                             && s.gpb == quint8(trailer.at(9)) && s.keyB.key == trailer.mid(10);
    const bool block0 = withUid && s.index == 0
                        && s.blocks.left(BlockSize) != want.left(BlockSize);
    if (!s.opened())
        return tr("no known key fits.");
    mfc::Conditions c;
    if (!mfc::decodeAccess(s.access, &c))
        return tr("the access bits could not be read.");

    const bool keyBUsable = !s.keyB.isEmpty() && !mfc::keyBReadable(c[3]);
    // MF1S50YYX_V1 Tables 7 and 8
    const auto allowed = [&](bool b) {
        if (b && !keyBUsable)
            return false;
        for (int i = skip; !sameData && i < 3; ++i) {
            if (c[i] != 0 && !(b && (c[i] == 3 || c[i] == 4 || c[i] == 6)))
                return false;
        }
        const mfc::TrailerRights rights = mfc::trailerRights(c[3], b);
        return sameTrailer || (rights.keyA && rights.access && rights.keyB);
    };
    const bool useB = !allowed(false);
    if (useB && !allowed(true)) {
        if (frozen(c[3]))
            return tr("locked for good.");
        return !keyBUsable && !mfc::keyBReadable(c[3])
                   ? tr("key B is needed and not known (a tag never returns it).")
                   : tr("the access bits do not allow writing.");
    }
    const auto write = [&](int block, const QByteArray &data, bool b, const QString &to) {
        QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_WRITE)},
                        {proto::str(SP_KEY_BLOCK), block},
                        {proto::str(SP_KEY_KEY), hex(b ? s.keyB.key : s.keyA.key)},
                        {proto::str(SP_KEY_DATA), hex(data)},
                        {proto::str(SP_KEY_UID), to}};
        if (b)
            cmd.insert(proto::str(SP_KEY_KEYB), true);
        return cmd;
    };
    if (block0) {
        QJsonObject cmd = write(0, want.left(BlockSize), c[0] != 0 && keyBUsable,
                                target.identity.uid);
        cmd.insert(proto::str(SP_KEY_BLOCK0), true);
        //: %1 = UID
        *steps << CommandSequence::Step{cmd, {}, 0,
                                        tr("Block 0: write UID %1").arg(source.identity.uid)};
    }
    if (sameData && sameTrailer)
        return {};
    // Each trailer write risks the sector
    const int from = sameData ? count - 1 : skip;
    const int to = sameTrailer ? count - 1 : count;
    //: %1 = sector
    *steps << CommandSequence::Step{write(first + from, want.mid(from * BlockSize, (to - from) * BlockSize),
                                          useB, block0 ? source.identity.uid : target.identity.uid),
                                    {}, 0, tr("Write sector %1").arg(s.index)};
    return {};
}

void planClassic(const Source &source, const Report &target, bool uidWanted, Plan *p)
{
    const tagid::Identity &id = target.identity;
    // Magic writes: 1K with 4-byte UID
    const QByteArray block0 = source.image.left(BlockSize);
    const bool uidFits = uidWanted && source.identity.uidBytes() == 4 && id.uidBytes() == 4
                         && id.classicBlocks() == 64 && mfc::block0Valid(block0);
    if (uidFits && id.hasMagic(proto::str(SP_MAGIC_GEN4GTU)))
        p->method = Method::Gen4Gtu;
    else if (uidFits && (id.hasMagic(proto::str(SP_MAGIC_USCUID)) || id.hasMagic(proto::str(SP_MAGIC_GEN1A))))
        p->method = Method::Gen1;
    else if (uidFits && id.hasMagic(proto::str(SP_MAGIC_FUID)))
        p->method = Method::Fuid;
    else if (uidFits && (id.hasMagic(proto::str(SP_MAGIC_GEN2)) || target.block0Writable == 1))
        p->method = Method::Cuid;

    const bool withUid = p->writesUid();
    QStringList reasons;
    QList<QList<int>> sectors;
    // Sector 0 last: directory and UID
    for (int i = 1; i <= target.sectors.size(); ++i) {
        const Sector &s = target.sectors.at(i % target.sectors.size());
        const QString reason = planSector(source, target, s, withUid, &p->steps);
        if (reason.isEmpty())
            continue;
        qsizetype at = reasons.indexOf(reason);
        if (at < 0) {
            at = reasons.size();
            reasons << reason;
            sectors << QList<int>();
        }
        sectors[at].insert(s.index ? sectors.at(at).size() : 0, s.index);
    }
    const bool backdoor = p->method == Method::Gen1 || p->method == Method::Gen4Gtu;
    if (backdoor) {
        // No key needed; always the whole tag
        if (!p->steps.isEmpty() || !reasons.isEmpty())
            p->steps = magicclone::boundTo(id.uid,
                                           p->method == Method::Gen1
                                               ? magicclone::ufuidWrite(source.image)
                                               : magicclone::gtuWrite(source.image),
                                           source.identity.uid);
        return;
    }
    for (int i = 0; i < reasons.size(); ++i)
        p->blockers << sectorText(sectors.at(i), reasons.at(i));
}

void planNtag(const Source &source, const Report &target, Plan *p)
{
    const ntag::TagInfo &tag = target.ntag;
    if (!tag.isValid()) {
        p->blockers << tr("The NTAG memory could not be read, not even with the stored passwords.");
        return;
    }
    QByteArray data = source.data;
    const bool ndef = quint8(source.cc.at(0)) == 0xE1;
    // Lock control TLV: positions of another NTAG type
    if (ndef && source.identity.ntagModel() != tag.type && data.startsWith(QByteArray::fromHex("0103")))
        data.remove(0, 5);
    while (data.endsWith('\0'))
        data.chop(1);
    if (data.size() > tag.data.size()) {
        //: %1 = tag type, %2 = needed bytes, %3 = available bytes
        p->blockers << tr("The content does not fit on the %1: %2 bytes needed, %3 available.")
                           .arg(tag.type)
                           .arg(data.size())
                           .arg(tag.data.size());
        return;
    }
    data.append(QByteArray(tag.data.size() - data.size(), '\0'));
    const bool writeCc = ndef && tag.cc == QByteArray(4, '\0');
    if (ndef && !writeCc && !tag.isFormatted()) {
        //: %1 = capability container, hex
        p->blockers << tr("The capability container %1 cannot be changed any more.").arg(hex(tag.cc));
        return;
    }
    if (data == tag.data && !writeCc)
        return;
    if (tag.isReadOnly()) {
        p->blockers << tr("The tag is locked for good.");
        return;
    }
    if (tag.isPasswordProtected() && target.ntagPassword.isEmpty()) {
        p->blockers << tr("A password protects the tag, and OmniSpool does not know it.");
        return;
    }
    // Pages that differ, in one piece
    qsizetype from = 0, to = data.size();
    while (from < to && data.at(from) == tag.data.at(from))
        ++from;
    while (to > from && data.at(to - 1) == tag.data.at(to - 1))
        --to;
    from = writeCc ? 0 : from / 4 * 4;
    to = (to + 3) / 4 * 4;
    const QByteArray bytes = (writeCc ? ntag::defaultCc(tag.type) : QByteArray()) + data.mid(from, to - from);
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_WRITE)},
                    {proto::str(SP_KEY_UID), target.identity.uid},
                    {proto::str(SP_KEY_PAGE), writeCc ? 3 : int(4 + from / 4)},
                    {proto::str(SP_KEY_DATA), hex(bytes)}};
    if (tag.isPasswordProtected())
        cmd.insert(proto::str(SP_KEY_PWD), hex(target.ntagPassword.left(4)));
    p->steps << CommandSequence::Step{cmd, {}, 0, tr("Write the NTAG memory")};
}

void planType5(const Source &source, const Report &target, Plan *p)
{
    const type5::Memory &memory = target.type5;
    const type5::Memory &wanted = source.memory;
    if (!memory.isRead()) {
        p->blockers << tr("The memory of the tag could not be read.");
        return;
    }
    if (memory.blockSize != wanted.blockSize || memory.blocks.size() < wanted.blocks.size()) {
        //: %1, %3 = blocks, %2, %4 = bytes per block
        p->blockers << tr("The clone needs %1 blocks of %2 bytes; this tag has %3 blocks of %4 bytes.")
                           .arg(wanted.blocks.size())
                           .arg(wanted.blockSize)
                           .arg(memory.blocks.size())
                           .arg(memory.blockSize);
        return;
    }
    QStringList reasons;
    QList<int> refused;
    for (int i = 0; i < memory.blocks.size(); ++i) {
        if (type5::isCounterBlock(target.identity.uid, i))
            continue;
        const bool copied = i < wanted.blocks.size() && !type5::isCounterBlock(source.identity.uid, i);
        const QByteArray data = copied ? wanted.blocks.at(i).data : QByteArray(memory.blockSize, '\0');
        if (memory.blocks.at(i).data == data)
            continue;
        const QStringList against = writecheck::type5BlockOpen(target, i, data);
        if (!against.isEmpty()) {
            reasons << against;
            refused << i;
            continue;
        }
        //: %1 = block
        p->steps << CommandSequence::Step{
            type5::request(target.identity.uid,
                           QByteArray(1, char(type5::WriteSingle)) + char(i) + data),
            {}, 0, tr("Write block %1").arg(i)};
    }
    if (!refused.isEmpty())
        //: %1 = block list, %2 = first reason
        p->blockers << tr("Blocks that cannot be written: %1. %2").arg(sectorList(refused), reasons.first());
}

} // namespace

Source source(const Report &report)
{
    Source s;
    s.identity = report.identity;
    s.family = report.family;
    s.bambu = report.content == Content::Bambu;
    switch (report.family) {
    case Family::Classic:
        readClassic(report, &s);
        break;
    case Family::Ntag:
        readNtag(report, &s);
        break;
    case Family::Type5:
        readType5(report, &s);
        break;
    case Family::Other:
    case Family::None:
        s.blockers << tr("Only MIFARE Classic, NTAG213/215/216 and NFC-V tags can be cloned.");
        break;
    }
    return s;
}

Plan plan(const Source &source, const Report &target, bool withUid)
{
    Plan p;
    if (target.family == Family::None) {
        p.blockers << tr("No tag identified.");
        return p;
    }
    if (target.family != source.family
        || target.identity.classicBlocks() != source.identity.classicBlocks()) {
        //: %1 = chip that was read, %2 = chip on the reader
        p.blockers << tr("A clone of a %1 needs the same kind of tag, not a %2.")
                          .arg(source.identity.chipName(), target.identity.chipName());
        return p;
    }
    if (source.family == Family::Classic)
        planClassic(source, target, withUid, &p);
    else if (source.family == Family::Ntag)
        planNtag(source, target, &p);
    else
        planType5(source, target, &p);
    if (!p.blockers.isEmpty())
        p.steps.clear();
    return p;
}

} // namespace tagclone

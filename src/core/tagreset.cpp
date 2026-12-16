#include "tagreset.h"

#include "magicclone.h"
#include "mfc.h"
#include "protocol.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;
using namespace taganalysis;

namespace tagreset {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("tagreset", text);
}

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

// Same content as Proxmark3 cwipe, block 0 kept
void planBackdoor(const Report &report, Plan *p)
{
    const int blocks = report.identity.classicBlocks();
    const QByteArray image = transportImage(blocks);
    if (report.identity.hasMagic(proto::str(SP_MAGIC_GEN4GTU))) {
        p->strategy = Strategy::Gen4Gtu;
        p->sequence = magicclone::boundTo(report.identity.uid,
                                          magicclone::gtuWrite(image, QByteArray(4, '\0'), 1));
        p->steps << tr("Gen 4 GTU: blocks 1 to %1 through the CF commands (password 00000000): "
                       "keys FFFFFFFFFFFF, access bits FF0780, data 00. No key needed.")
                        .arg(blocks - 1);
    } else {
        p->strategy = Strategy::Gen1Backdoor;
        p->sequence = magicclone::boundTo(report.identity.uid, magicclone::ufuidWrite(image, 1));
        p->steps << tr("Gen 1a/UFUID: blocks 1 to %1 through the backdoor commands 40/43: keys "
                       "FFFFFFFFFFFF, access bits FF0780, data 00. No key needed.")
                        .arg(blocks - 1);
    }
    p->keeps << tr("Block 0 with the UID and the manufacturer data stays.");
}

// Block 0 back to MIFARE Classic 1K
void planWrongType(const Report &report, Plan *p)
{
    QByteArray b = report.wrongTypeBlock0;
    if (b.size() != 16
        || (quint8(b.at(0)) ^ quint8(b.at(1)) ^ quint8(b.at(2)) ^ quint8(b.at(3))) != quint8(b.at(4))) {
        p->blockers << tr("Block 0 has a wrong BCC; OmniSpool does not repair that.");
        return;
    }
    b[5] = char(0x08);
    b[6] = char(0x04);
    b[7] = char(0x00);
    // MAD access bits: only key B writes data
    const bool keyB = report.wrongTypeKeyB || report.wrongTypeKey == mfc::madKeyA();
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_WRITE)},
                    {proto::str(SP_KEY_BLOCK), 0},
                    {proto::str(SP_KEY_BLOCK0), true},
                    {proto::str(SP_KEY_ANYTYPE), true},
                    {proto::str(SP_KEY_KEY), QString::fromLatin1(mfc::transportKey().toHex().toUpper())},
                    {proto::str(SP_KEY_UID), report.identity.uid},
                    {proto::str(SP_KEY_DATA), QString::fromLatin1(b.toHex().toUpper())}};
    if (keyB)
        cmd.insert(proto::str(SP_KEY_KEYB), true);
    p->strategy = Strategy::WrongType;
    p->sequence << CommandSequence::Step{cmd, {}, 0, tr("Write SAK and ATQA of block 0")};
    p->steps << tr("Block 0 gets SAK 08 and ATQA 0004 (MIFARE Classic 1K) back. Then run "
                   "the reset again for the sectors.");
    p->keeps << tr("UID, BCC and the manufacturer bytes of block 0 stay.");
}

void planClassic(const Report &report, Plan *p)
{
    MfcResetJob::Request &r = p->classic;
    r.uid = report.identity.uid;
    r.tagBlocks = report.identity.classicBlocks();
    QStringList reasons; // grouped over sectors
    QList<QList<int>> sectors;
    const auto block = [&](const Sector &s, const QString &reason) {
        const int i = int(reasons.indexOf(reason));
        if (i >= 0) {
            sectors[i] << s.index;
            return;
        }
        reasons << reason;
        sectors << QList<int>{s.index};
    };
    for (const Sector &s : report.sectors) {
        if (!s.opened()) {
            block(s, tr("no known key fits."));
            continue;
        }
        const int t = s.trailerCondition();
        if (t < 0) {
            block(s, tr("the access bits could not be read."));
            continue;
        }
        QList<QByteArray> keysA{s.keyA.key};
        if (s.keyA.key != mfc::transportKey())
            keysA << mfc::transportKey(); // resume after a stop
        QList<QByteArray> keysB;
        using Write = MfcResetJob::TrailerWrite;
        Write how = Write::KeyA;
        // Each trailer write risks the sector
        if (s.kind == SectorKind::Transport && s.keyB.key == mfc::transportKey() && s.gpb == 0x69)
            how = Write::Keep;
        if (!mfc::trailerRights(quint8(t), false).access) {
            // Only key B may change them
            const mfc::TrailerRights withB = mfc::trailerRights(quint8(t), true);
            if (!withB.access) {
                //: %1 = plain text of the access bits
                block(s, tr("the access bits can never be changed again (%1).")
                             .arg(mfc::trailerAccessText(quint8(t))));
                continue;
            }
            if (s.keyB.isEmpty() || s.keyBReadable) {
                block(s, tr("key B is needed and not known (a tag never returns it)."));
                continue;
            }
            keysB << s.keyB.key;
            how = withB.keyA && withB.keyB ? Write::KeyB : Write::KeyBThenKeyA;
        }
        r.keysA << keysA;
        r.keysB << keysB;
        r.trailers << how;
    }
    for (int i = 0; i < reasons.size(); ++i) {
        //: %1 = sector list, %2 = reason
        p->blockers << (sectors.at(i).size() == 1 ? tr("Sector %1: %2") : tr("Sectors %1: %2"))
                           .arg(taganalysis::sectorList(sectors.at(i)), reasons.at(i));
    }
    p->strategy = Strategy::Classic;
    p->steps << tr("All %1 sectors: keys FFFFFFFFFFFF, access bits FF0780, data blocks 00.")
                    .arg(report.sectors.size());
    p->keeps << tr("Block 0 with the UID and the manufacturer data stays.");
    if (report.content == Content::Bambu && report.block0Writable != 1) {
        p->strongConfirm = true;
        p->keeps << tr("Block 0 is not writable (or not checked): this may be an original "
                       "Bambu Lab tag or a sealed clone. OmniSpool cannot turn it back into "
                       "a Bambu tag.");
    }
}

void planNtag(const Report &report, Plan *p)
{
    const ntag::TagInfo &tag = report.ntag;
    p->strategy = Strategy::Ntag;
    if (!tag.isValid()) {
        p->blockers << tr("The NTAG memory could not be read.");
        return;
    }
    // NXP data sheet Rev. 3.2, 8.5.2-8.5.4
    if (tag.lock.count('\0') != tag.lock.size())
        p->blockers << tr("Lock bits %1 are set; locked pages can never be written again.")
                           .arg(hex(tag.lock));
    if (tag.cc.size() == 4 && quint8(tag.cc.at(3)) != 0)
        p->blockers << tr("The capability container marks the tag read-only for good.");
    const bool cfgLocked = tag.access & 0x40;
    const bool protectedTag = tag.isPasswordProtected();
    if (protectedTag && report.ntagPassword.isEmpty())
        p->blockers << tr("A password protects the tag, and OmniSpool does not know it.");
    if (protectedTag && cfgLocked)
        p->blockers << tr("The configuration is locked for good (CFGLCK), so the password "
                          "cannot be removed.");
    const QByteArray data = ntagDeliveryData(tag.type, int(tag.data.size()));
    if (data.isEmpty())
        p->blockers << tr("Unknown NTAG type %1.").arg(tag.type);
    if (!p->blockers.isEmpty())
        return;

    const QString pwd = protectedTag ? hex(report.ntagPassword.left(4)) : QString();
    const auto withAuth = [&](QJsonObject cmd) {
        cmd.insert(proto::str(SP_KEY_UID), report.identity.uid);
        if (!pwd.isEmpty())
            cmd.insert(proto::str(SP_KEY_PWD), pwd);
        return cmd;
    };
    p->sequence << CommandSequence::Step{withAuth({{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_WRITE)},
                                               {proto::str(SP_KEY_PAGE), 4},
                                               {proto::str(SP_KEY_DATA), hex(data)}})};
    p->steps << tr("User memory from page 4: delivery content (empty NDEF message), the rest "
                   "00.");
    if (cfgLocked) {
        p->keeps << tr("The configuration is locked for good (CFGLCK) and stays.");
    } else {
        p->sequence << CommandSequence::Step{
            withAuth({{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_PROTECT)},
                      {proto::str(SP_KEY_NEWPWD), QStringLiteral("FFFFFFFF")},
                      {proto::str(SP_KEY_PACK), QStringLiteral("0000")},
                      {proto::str(SP_KEY_AUTH0), 255}})};
        p->steps << tr("Password FFFFFFFF, PACK 0000, AUTH0 FF (no password), as delivered.");
    }
    const QByteArray cc = ntag::defaultCc(tag.type);
    if (tag.cc != cc)
        p->keeps << tr("Capability container %1 stays (one-time programmable; delivered as %2).")
                        .arg(hex(tag.cc), hex(cc));
    if ((tag.access & 0x1F) != 0)
        p->keeps << tr("ACCESS byte %1: counter and limit bits stay.")
                        .arg(tag.access, 2, 16, QLatin1Char('0'));
    p->keeps << tr("UID, lock bits and the originality signature stay.");
}

} // namespace

Plan plan(const Report &report)
{
    Plan p;
    const tagid::Identity &id = report.identity;
    switch (report.family) {
    case Family::Classic:
        // Backdoor writes need no keys
        if (id.hasMagic(proto::str(SP_MAGIC_GEN1A)) || id.hasMagic(proto::str(SP_MAGIC_USCUID))
            || id.hasMagic(proto::str(SP_MAGIC_GEN4GTU)))
            planBackdoor(report, &p);
        else
            planClassic(report, &p);
        break;
    case Family::Ntag:
        planNtag(report, &p);
        break;
    case Family::Type5:
        p.blockers << tr("Resetting is implemented for MIFARE Classic and NTAG213/215/216.");
        break;
    case Family::Other:
        if (report.wrongType() && !id.magicChecked)
            p.blockers << tr("The reader cannot check for magic cards; OmniSpool repairs "
                             "block 0 only after that check.");
        else if (report.wrongType())
            planWrongType(report, &p);
        else
            p.blockers << tr("Resetting is implemented for MIFARE Classic and NTAG213/215/216.");
        break;
    case Family::None:
        p.blockers << tr("No tag identified.");
        break;
    }
    return p;
}

QByteArray transportImage(int tagBlocks)
{
    QByteArray image;
    const QByteArray ff = mfc::transportKey();
    for (int b = 1; b < tagBlocks; ++b)
        image += mfc::isTrailer(b) ? mfc::trailer(ff, QByteArray::fromHex("FF0780"), 0x69, ff)
                                   : QByteArray(16, '\0');
    return image;
}

QString brief(const Report &report, const Plan &p)
{
    if (!report.identity.isValid())
        return tr("Analysis: no tag identified.");
    QString content = taganalysis::contentName(report.content);
    if (!report.contentDetail.isEmpty())
        content += u" ("_s + report.contentDetail + u')';
    //: %1 = UID, %2 = chip, %3 = content
    const QString tag = tr("Analysis: tag %1 (%2), content %3.")
                            .arg(report.identity.uid, report.identity.chipName(), content);
    if (p.possible())
        return tag + u' ' + tr("Reset possible.");
    return tag + u' ' + tr("Reset not possible: %1").arg(p.blockers.join(u' '));
}

taganalysis::Field summary(const Plan &p)
{
    if (!p.possible())
        return {tr("Reset:"), QStringList{tr("not possible")} + p.blockers};
    return {tr("Reset:"), QStringList{tr("possible")} + p.steps + p.keeps};
}

} // namespace tagreset

TagResetJob::TagResetJob(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_classic(new MfcResetJob(connection, this))
    , m_sequence(new CommandSequence(connection, this))
{
    connect(m_classic, &MfcResetJob::progress, this, &TagResetJob::progress);
    connect(m_classic, &MfcResetJob::finished, this, &TagResetJob::finished);
    connect(m_sequence, &CommandSequence::progress, this, &TagResetJob::progress);
    connect(m_sequence, &CommandSequence::finished, this, &TagResetJob::finished);
}

bool TagResetJob::isRunning() const
{
    return m_classic->isRunning() || m_sequence->isRunning();
}

bool TagResetJob::start(const tagreset::Plan &plan, QString *error)
{
    if (isRunning()) {
        *error = tr("Another reset is still running.");
        return false;
    }
    if (!plan.possible()) {
        *error = plan.blockers.isEmpty() ? tr("Nothing to reset.") : plan.blockers.first();
        return false;
    }
    if (plan.strategy == tagreset::Strategy::Classic)
        return m_classic->start(plan.classic, error);
    if (!m_sequence->start(tr("Reset tag"), plan.sequence)) {
        *error = tr("The reader did not accept the command.");
        return false;
    }
    return true;
}

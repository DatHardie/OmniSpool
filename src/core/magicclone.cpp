#include "magicclone.h"

#include "corebridge.h"

#include <OscMagicClone.h>

// Qt types around osc::magicclone
namespace magicclone {

QList<CommandSequence::Step> ufuidWrite(const QByteArray &blocks, int firstBlock)
{
    return fromCore(osc::magicclone::ufuidWrite(corebridge::toBytes(blocks), firstBlock));
}

QList<CommandSequence::Step> ufuidSeal()
{
    return fromCore(osc::magicclone::ufuidSeal());
}

QList<CommandSequence::Step> cuidWrite(const QByteArray &blocks, const QString &targetUid, int maxLine)
{
    return fromCore(osc::magicclone::cuidWrite(corebridge::toBytes(blocks), corebridge::toStd(targetUid), maxLine));
}

QList<CommandSequence::Step> gtuWrite(const QByteArray &blocks, const QByteArray &password, int firstBlock)
{
    return fromCore(osc::magicclone::gtuWrite(corebridge::toBytes(blocks), corebridge::toBytes(password), firstBlock));
}

QList<CommandSequence::Step> boundTo(const QString &uid, QList<CommandSequence::Step> steps, const QString &newUid)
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

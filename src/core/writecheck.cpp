#include "writecheck.h"

#include "corebridge.h"
#include "tagclone.h"

#include <OscWriteCheck.h>

#include <QCoreApplication>

using namespace Qt::StringLiterals;
using namespace taganalysis;

namespace writecheck {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("writecheck", text);
}

} // namespace

QStringList sectorScan(const Report &report)
{
    if (report.family == Family::None)
        return {tr("No tag identified.")};
    if (report.family != Family::Classic)
        return {tr("The sector scan needs a MIFARE Classic tag.")};
    return {};
}

QStringList type5BlockOpen(const Report &report, int block, const QByteArray &data)
{
    return corebridge::toQStringList(osc::writecheck::type5BlockOpen(toCore(report), block, corebridge::toBytes(data)));
}

QStringList tagClone(const Report &report, const tagclone::Source &source)
{
    return tagclone::plan(source, report).blockers;
}

} // namespace writecheck

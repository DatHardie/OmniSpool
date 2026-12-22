#include "writecheck.h"

#include "corebridge.h"
#include "openprinttagwrite.h"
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

QStringList openSpool(const Report &report, const QByteArray &ndefMessage, TagProtection protection)
{
    return corebridge::toQStringList(
        osc::writecheck::openSpool(toCore(report), corebridge::toBytes(ndefMessage), protection));
}

QString noPassword()
{
    return corebridge::toQString(osc::writecheck::noPassword());
}

QStringList openSpoolUnprotect(const Report &report)
{
    return corebridge::toQStringList(osc::writecheck::openSpoolUnprotect(toCore(report)));
}

QStringList bambuClone(const Report &report)
{
    return corebridge::toQStringList(osc::writecheck::bambuClone(toCore(report)));
}

QStringList reset(const Report &report)
{
    return corebridge::toQStringList(osc::writecheck::reset(toCore(report)));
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
    return corebridge::toQStringList(osc::writecheck::type5Block(toCore(report), block, corebridge::toBytes(data)));
}

QStringList type5BlockOpen(const Report &report, int block, const QByteArray &data)
{
    return corebridge::toQStringList(osc::writecheck::type5BlockOpen(toCore(report), block, corebridge::toBytes(data)));
}

QStringList openPrintTag(const Report &report, const opt::Request &request)
{
    return corebridge::toQStringList(
        osc::writecheck::openPrintTag(opt::Spec::shipped().core(), toCore(report), opt::toCore(request)));
}

QStringList openPrintTagUnprotect(const Report &report)
{
    return corebridge::toQStringList(
        osc::writecheck::openPrintTagUnprotect(opt::Spec::shipped().core(), toCore(report)));
}

QStringList tagClone(const Report &report, const tagclone::Source &source)
{
    return tagclone::plan(source, report).blockers;
}

} // namespace writecheck

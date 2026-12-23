#include "mfc.h"

#include "corebridge.h"

// Qt types around osc::mfc
namespace mfc {

namespace {

using corebridge::toBytes;
using corebridge::toQByteArray;

QString text(const osc::Text &t)
{
    return t.isEmpty() ? QString() : corebridge::toQString(t);
}

} // namespace

QByteArray accessBytes(const Conditions &conditions)
{
    return toQByteArray(osc::mfc::accessBytes(conditions));
}

bool decodeAccess(const QByteArray &bytes, Conditions *conditions)
{
    return osc::mfc::decodeAccess(toBytes(bytes), conditions);
}

TrailerRights trailerRights(quint8 trailerCondition, bool withKeyB)
{
    return osc::mfc::trailerRights(trailerCondition, withKeyB);
}

bool dataWritable(quint8 condition, bool withKeyB)
{
    return osc::mfc::dataWritable(condition, withKeyB);
}

bool keyBReadable(quint8 trailerCondition)
{
    return osc::mfc::keyBReadable(trailerCondition);
}

QString dataAccessText(quint8 condition)
{
    return text(osc::mfc::dataAccessText(condition));
}

QString trailerAccessText(quint8 condition)
{
    return text(osc::mfc::trailerAccessText(condition));
}

int firstBlock(int sector)
{
    return osc::mfc::firstBlock(sector);
}

int blocksInSector(int sector)
{
    return osc::mfc::blocksInSector(sector);
}

bool block0Valid(const QByteArray &block)
{
    return osc::mfc::block0Valid(toBytes(block));
}

QByteArray trailer(const QByteArray &keyA, const QByteArray &access, quint8 gpb,
                   const QByteArray &keyB)
{
    return toQByteArray(osc::mfc::trailer(toBytes(keyA), toBytes(access), gpb, toBytes(keyB)));
}

} // namespace mfc

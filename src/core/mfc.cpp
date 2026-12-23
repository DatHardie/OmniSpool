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

QList<int> toList(const std::vector<int> &v)
{
    return QList<int>(v.begin(), v.end());
}

QList<Write> toWrites(const std::vector<osc::mfc::Write> &v)
{
    QList<Write> out;
    for (const osc::mfc::Write &w : v)
        out.append({w.block, toQByteArray(w.data)});
    return out;
}

} // namespace

QByteArray transportKey()
{
    return toQByteArray(osc::mfc::transportKey());
}

QByteArray madKeyA()
{
    return toQByteArray(osc::mfc::madKeyA());
}

QByteArray ndefKeyA()
{
    return toQByteArray(osc::mfc::ndefKeyA());
}

QByteArray accessBytes(const Conditions &conditions)
{
    return toQByteArray(osc::mfc::accessBytes(conditions));
}

bool accessBytesValid(const QByteArray &bytes)
{
    return osc::mfc::accessBytesValid(toBytes(bytes));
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

int sectorCount(int tagBlocks)
{
    return osc::mfc::sectorCount(tagBlocks);
}

int firstBlock(int sector)
{
    return osc::mfc::firstBlock(sector);
}

int blocksInSector(int sector)
{
    return osc::mfc::blocksInSector(sector);
}

int trailerBlock(int sector)
{
    return osc::mfc::trailerBlock(sector);
}

int sectorOf(int block)
{
    return osc::mfc::sectorOf(block);
}

bool isTrailer(int block)
{
    return osc::mfc::isTrailer(block);
}

bool block0Valid(const QByteArray &block)
{
    return osc::mfc::block0Valid(toBytes(block));
}

quint8 madCrc(const QByteArray &bytes)
{
    return osc::mfc::madCrc(toBytes(bytes));
}

QByteArray trailer(const QByteArray &keyA, const QByteArray &access, quint8 gpb,
                   const QByteArray &keyB)
{
    return toQByteArray(osc::mfc::trailer(toBytes(keyA), toBytes(access), gpb, toBytes(keyB)));
}

Layout ndefLayout(int tagBlocks)
{
    const osc::mfc::Layout l = osc::mfc::ndefLayout(tagBlocks);
    return {l.tagBlocks, toList(l.sectors), l.capacity};
}

Mad parseMad(const QByteArray &sector0, const QByteArray &sector16)
{
    const osc::mfc::Mad m = osc::mfc::parseMad(toBytes(sector0), toBytes(sector16));
    return {m.ok, toList(m.ndefSectors), m.otherApplications, text(m.error)};
}

QByteArray tlv(const QByteArray &message, int capacity, QString *error)
{
    osc::Text e;
    const osc::Bytes out = osc::mfc::tlv(toBytes(message), capacity, error ? &e : nullptr);
    if (error && !e.isEmpty())
        *error = text(e);
    return out.empty() ? QByteArray() : toQByteArray(out);
}

QByteArray dataArea(const QByteArray &blocks, int firstBlockNumber)
{
    const osc::Bytes area = osc::mfc::dataArea(toBytes(blocks), firstBlockNumber);
    return area.empty() ? QByteArray() : toQByteArray(area); // null, as before
}

bool protectionOf(const QByteArray &access, Protection *protection)
{
    return osc::mfc::protectionOf(toBytes(access), protection);
}

bool writableWithKeyB(const QByteArray &access)
{
    return osc::mfc::writableWithKeyB(toBytes(access));
}

bool writableWithKeyA(const QByteArray &access)
{
    return osc::mfc::writableWithKeyA(toBytes(access));
}

QList<Write> planNdef(int tagBlocks, const QByteArray &message, Protection protection,
                      const QByteArray &keyB, QString *error)
{
    osc::Text e;
    const std::vector<osc::mfc::Write> writes = osc::mfc::planNdef(
        tagBlocks, toBytes(message), protection, toBytes(keyB), error ? &e : nullptr);
    if (error && !e.isEmpty())
        *error = text(e);
    return toWrites(writes);
}

QList<Write> planTrailers(int tagBlocks, Protection protection, const QByteArray &keyB)
{
    return toWrites(osc::mfc::planTrailers(tagBlocks, protection, toBytes(keyB)));
}

} // namespace mfc

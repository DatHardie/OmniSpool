#include "type5.h"

#include "corebridge.h"

// Qt types and JSON around osc::type5
namespace type5 {

namespace {

using corebridge::toBytes;
using corebridge::toQByteArray;

// Lenient hex as before, then cleaned
std::string cleanUid(const QString &uid)
{
    return osc::toHex(toBytes(QByteArray::fromHex(uid.toLatin1())));
}

QByteArray orNull(const osc::Bytes &bytes)
{
    return bytes.empty() ? QByteArray() : toQByteArray(bytes);
}

QList<int> toList(const std::vector<int> &v)
{
    return QList<int>(v.begin(), v.end());
}

} // namespace

osc::type5::Memory toCore(const Memory &m)
{
    osc::type5::Memory out;
    out.blockSize = m.blockSize;
    for (const Block &b : m.blocks)
        out.blocks.push_back({toBytes(b.data), b.locked});
    out.multiple = m.multiple;
    out.nxp = m.nxp;
    return out;
}

Memory fromCore(const osc::type5::Memory &m)
{
    Memory out;
    out.blockSize = m.blockSize;
    for (const osc::type5::Block &b : m.blocks)
        out.blocks.append({orNull(b.data), b.locked});
    out.multiple = m.multiple;
    out.nxp = m.nxp;
    return out;
}

QList<int> Memory::lockedBlocks() const
{
    return toList(toCore(*this).lockedBlocks());
}

QList<int> Memory::unreadableBlocks() const
{
    return toList(toCore(*this).unreadableBlocks());
}

QByteArray Memory::data(const QString &uid) const
{
    return orNull(toCore(*this).data(cleanUid(uid)));
}

QJsonObject request(const QString &uid, const QByteArray &data, bool option)
{
    return corebridge::toQJsonObject(osc::type5::request(corebridge::toStd(uid), toBytes(data), option));
}

QString manufacturer(const QString &uid)
{
    const std::string name = osc::type5::manufacturer(cleanUid(uid));
    return name.empty() ? QString() : QString::fromStdString(name);
}

bool isCounterBlock(const QString &uid, int block)
{
    return osc::type5::isCounterBlock(cleanUid(uid), block);
}

QByteArray ndefMessage(const QByteArray &data, bool *found)
{
    const osc::Bytes message = osc::type5::ndefMessage(toBytes(data), found);
    return *found ? toQByteArray(message) : QByteArray(); // null when missing
}

} // namespace type5

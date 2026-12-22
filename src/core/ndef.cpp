#include "ndef.h"

#include "corebridge.h"

// Qt types around osc::ndef
namespace ndef {

using corebridge::toBytes;
using corebridge::toQByteArray;

std::vector<osc::ndef::Record> toCore(const QList<Record> &records)
{
    std::vector<osc::ndef::Record> out;
    out.reserve(size_t(records.size()));
    for (const Record &r : records)
        out.push_back({r.tnf, toBytes(r.type), toBytes(r.payload)});
    return out;
}

QByteArray encodeMessage(const QList<Record> &records)
{
    if (records.isEmpty())
        return {}; // null, as before
    return toQByteArray(osc::ndef::encodeMessage(toCore(records)));
}

QList<Record> decodeMessage(const QByteArray &message, bool *ok)
{
    QList<Record> out;
    for (const osc::ndef::Record &r : osc::ndef::decodeMessage(toBytes(message), ok))
        out.append({r.tnf, toQByteArray(r.type), toQByteArray(r.payload)});
    return out;
}

QByteArray wrapTlv(const QByteArray &message)
{
    return toQByteArray(osc::ndef::wrapTlv(toBytes(message)));
}

QByteArray findTlvMessage(const QByteArray &dataArea, bool *found)
{
    const osc::Bytes message = osc::ndef::findTlvMessage(toBytes(dataArea), found);
    return *found ? toQByteArray(message) : QByteArray(); // null when missing
}

} // namespace ndef

#include "ndef.h"

namespace ndef {

namespace {
constexpr quint8 FlagMb = 0x80;
constexpr quint8 FlagMe = 0x40;
constexpr quint8 FlagCf = 0x20;
constexpr quint8 FlagSr = 0x10;
constexpr quint8 FlagIl = 0x08;
constexpr quint8 TlvNull = 0x00;
constexpr quint8 TlvNdef = 0x03;
constexpr quint8 TlvTerminator = 0xFE;
} // namespace

QByteArray encodeMessage(const QList<Record> &records)
{
    QByteArray out;
    for (qsizetype i = 0; i < records.size(); ++i) {
        const Record &r = records.at(i);
        const bool shortRecord = r.payload.size() < 256;
        quint8 header = quint8(r.tnf & 0x07);
        if (i == 0)
            header |= FlagMb;
        if (i == records.size() - 1)
            header |= FlagMe;
        if (shortRecord)
            header |= FlagSr;
        out.append(char(header));
        out.append(char(r.type.size()));
        if (shortRecord) {
            out.append(char(r.payload.size()));
        } else {
            const quint32 len = quint32(r.payload.size());
            for (int shift = 24; shift >= 0; shift -= 8)
                out.append(char((len >> shift) & 0xFF));
        }
        out.append(r.type);
        out.append(r.payload);
    }
    return out;
}

QList<Record> decodeMessage(const QByteArray &message, bool *ok)
{
    QList<Record> records;
    *ok = false;
    qsizetype pos = 0;
    const auto byteAt = [&message](qsizetype i) { return quint8(message.at(i)); };
    while (pos < message.size()) {
        const quint8 header = byteAt(pos++);
        // Gestueckelte Records werden nicht unterstuetzt
        if (header & FlagCf)
            return {};
        if (pos >= message.size())
            return {};
        const quint32 typeLen = byteAt(pos++);
        quint64 payloadLen = 0;
        const int lenBytes = (header & FlagSr) ? 1 : 4;
        if (pos + lenBytes > message.size())
            return {};
        for (int i = 0; i < lenBytes; ++i)
            payloadLen = (payloadLen << 8) | byteAt(pos++);
        quint32 idLen = 0;
        if (header & FlagIl) {
            if (pos >= message.size())
                return {};
            idLen = byteAt(pos++);
        }
        if (quint64(pos) + typeLen + idLen + payloadLen > quint64(message.size()))
            return {};
        Record r;
        r.tnf = header & 0x07;
        r.type = message.mid(pos, typeLen);
        pos += typeLen + idLen;
        r.payload = message.mid(pos, qsizetype(payloadLen));
        pos += qsizetype(payloadLen);
        records.append(r);
        if (header & FlagMe) {
            *ok = pos == message.size();
            return *ok ? records : QList<Record>();
        }
    }
    return {};
}

QByteArray wrapTlv(const QByteArray &message)
{
    QByteArray out(1, char(TlvNdef));
    if (message.size() < 0xFF) {
        out.append(char(message.size()));
    } else {
        out.append(char(0xFF));
        out.append(char((message.size() >> 8) & 0xFF));
        out.append(char(message.size() & 0xFF));
    }
    out.append(message);
    out.append(char(TlvTerminator));
    return out;
}

QByteArray findTlvMessage(const QByteArray &dataArea, bool *found)
{
    *found = false;
    qsizetype pos = 0;
    while (pos < dataArea.size()) {
        const quint8 tag = quint8(dataArea.at(pos++));
        if (tag == TlvNull)
            continue;
        if (tag == TlvTerminator || pos >= dataArea.size())
            return {};
        qsizetype len = quint8(dataArea.at(pos++));
        if (len == 0xFF) {
            if (pos + 2 > dataArea.size())
                return {};
            len = (qsizetype(quint8(dataArea.at(pos))) << 8) | quint8(dataArea.at(pos + 1));
            pos += 2;
        }
        if (pos + len > dataArea.size())
            return {};
        if (tag == TlvNdef) {
            *found = true;
            return dataArea.mid(pos, len);
        }
        pos += len; // Lock/Memory Control, proprietaer
    }
    return {};
}

} // namespace ndef

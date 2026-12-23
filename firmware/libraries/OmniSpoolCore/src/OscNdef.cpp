#include "OscNdef.h"

namespace osc::ndef {

namespace {
constexpr std::uint8_t FlagMb = 0x80;
constexpr std::uint8_t FlagMe = 0x40;
constexpr std::uint8_t FlagCf = 0x20;
constexpr std::uint8_t FlagSr = 0x10;
constexpr std::uint8_t FlagIl = 0x08;
constexpr std::uint8_t TlvNull = 0x00;
constexpr std::uint8_t TlvNdef = 0x03;
} // namespace

Bytes encodeMessage(const std::vector<Record> &records)
{
    Bytes out;
    for (size_t i = 0; i < records.size(); ++i) {
        const Record &r = records[i];
        const bool shortRecord = r.payload.size() < 256;
        std::uint8_t header = std::uint8_t(r.tnf & 0x07);
        if (i == 0)
            header |= FlagMb;
        if (i == records.size() - 1)
            header |= FlagMe;
        if (shortRecord)
            header |= FlagSr;
        out += char(header);
        out += char(r.type.size());
        if (shortRecord) {
            out += char(r.payload.size());
        } else {
            const std::uint32_t len = std::uint32_t(r.payload.size());
            for (int shift = 24; shift >= 0; shift -= 8)
                out += char((len >> shift) & 0xFF);
        }
        out += r.type;
        out += r.payload;
    }
    return out;
}

std::vector<Record> decodeMessage(const Bytes &message, bool *ok)
{
    std::vector<Record> records;
    *ok = false;
    size_t pos = 0;
    const auto byteAt = [&message](size_t i) { return std::uint8_t(message[i]); };
    while (pos < message.size()) {
        const std::uint8_t header = byteAt(pos++);
        // Chunked records are not supported
        if (header & FlagCf)
            return {};
        if (pos >= message.size())
            return {};
        const std::uint32_t typeLen = byteAt(pos++);
        std::uint64_t payloadLen = 0;
        const size_t lenBytes = (header & FlagSr) ? 1 : 4;
        if (pos + lenBytes > message.size())
            return {};
        for (size_t i = 0; i < lenBytes; ++i)
            payloadLen = (payloadLen << 8) | byteAt(pos++);
        std::uint32_t idLen = 0;
        if (header & FlagIl) {
            if (pos >= message.size())
                return {};
            idLen = byteAt(pos++);
        }
        if (std::uint64_t(pos) + typeLen + idLen + payloadLen > std::uint64_t(message.size()))
            return {};
        Record r;
        r.tnf = header & 0x07;
        r.type = message.substr(pos, typeLen);
        pos += typeLen + idLen;
        r.payload = message.substr(pos, size_t(payloadLen));
        pos += size_t(payloadLen);
        records.push_back(r);
        if (header & FlagMe) {
            *ok = pos == message.size();
            return *ok ? records : std::vector<Record>();
        }
    }
    return {};
}

Bytes tlv(const Bytes &message)
{
    Bytes out(1, char(TlvNdef));
    if (message.size() < 0xFF) {
        out += char(message.size());
    } else {
        out += char(0xFF);
        out += char((message.size() >> 8) & 0xFF);
        out += char(message.size() & 0xFF);
    }
    out += message;
    return out;
}

Bytes wrapTlv(const Bytes &message)
{
    return tlv(message) + char(TlvTerminator);
}

Bytes findTlvMessage(const Bytes &dataArea, bool *found, size_t *start)
{
    *found = false;
    size_t pos = 0;
    while (pos < dataArea.size()) {
        const std::uint8_t tag = std::uint8_t(dataArea[pos++]);
        if (tag == TlvNull)
            continue;
        if (tag == TlvTerminator || pos >= dataArea.size())
            return {};
        size_t len = std::uint8_t(dataArea[pos++]);
        if (len == 0xFF) {
            if (pos + 2 > dataArea.size())
                return {};
            len = (size_t(std::uint8_t(dataArea[pos])) << 8) | std::uint8_t(dataArea[pos + 1]);
            pos += 2;
        }
        if (pos + len > dataArea.size())
            return {};
        if (tag == TlvNdef) {
            *found = true;
            if (start)
                *start = pos;
            return dataArea.substr(pos, len);
        }
        pos += len; // lock/memory control, proprietary
    }
    return {};
}

} // namespace osc::ndef

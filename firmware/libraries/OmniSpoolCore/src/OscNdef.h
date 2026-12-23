#ifndef OSC_NDEF_H
#define OSC_NDEF_H

#include "OscBytes.h"

#include <cstdint>
#include <vector>

// NDEF messages and TLV wrapper, NFC Type 2
namespace osc::ndef {

inline constexpr std::uint8_t TnfMimeMedia = 0x02;
inline constexpr std::uint8_t TlvTerminator = 0xFE;

struct Record
{
    std::uint8_t tnf = 0;
    Bytes type;
    Bytes payload;
};

Bytes encodeMessage(const std::vector<Record> &records);
// Chunked or truncated: empty, *ok false
std::vector<Record> decodeMessage(const Bytes &message, bool *ok);

// NDEF TLV (03) without terminator
Bytes tlv(const Bytes &message);
// NDEF TLV (03) with terminator (FE)
Bytes wrapTlv(const Bytes &message);
// First NDEF TLV; start: offset of its message
Bytes findTlvMessage(const Bytes &dataArea, bool *found, size_t *start = nullptr);

} // namespace osc::ndef

#endif // OSC_NDEF_H

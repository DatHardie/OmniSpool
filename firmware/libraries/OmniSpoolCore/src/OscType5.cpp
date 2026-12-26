#include "OscType5.h"

#include "OscNdef.h"
#include "OscProtocol.h"

namespace osc::type5 {

namespace {

// Verbatim, not translated
Text plain(std::string text)
{
    return Text("", "%1").arg(std::move(text));
}

Bytes uidBytes(const std::string &uid)
{
    Bytes bytes;
    // QByteArray::fromHex skipped bad digits; UIDs are clean hex
    if (!fromHex(uid, &bytes))
        return {};
    return bytes.size() == 8 ? bytes : Bytes();
}

// ICODE type: SL2S2602 Tables 7, 8
enum class Icode { None, Sli, Slix, Slix2 };

Icode icode(const std::string &uid)
{
    const Bytes b = uidBytes(uid);
    if (b.compare(0, 3, "\xE0\x04\x01", 3) != 0)
        return Icode::None;
    // UID bits 37 and 36
    switch ((std::uint8_t(b[3]) >> 3) & 0x03) {
    case 0:
        return Icode::Sli;
    case 1:
        return Icode::Slix2;
    case 2:
        return Icode::Slix;
    default:
        return Icode::None;
    }
}

} // namespace

// DS13519 Tables 161, 162 and 166 to 169
SystemInfo parseSystemInfo(const Bytes &data, bool extended)
{
    SystemInfo info;
    if (data.size() < 9)
        return info;
    const std::uint8_t flags = std::uint8_t(data[0]);
    const int sizeBytes = extended ? 3 : 2;
    const int length = 9 + (flags & 0x01 ? 1 : 0) + (flags & 0x02 ? 1 : 0)
                       + (flags & 0x04 ? sizeBytes : 0) + (flags & 0x08 ? 1 : 0);
    if (long(data.size()) < length)
        return info;
    size_t at = 9 + (flags & 0x01 ? 1 : 0); // DSFID: known from the inventory
    if (flags & 0x02)
        info.afi = data.substr(at++, 1);
    if (flags & 0x04) {
        info.blocks = std::uint8_t(data[at]) + (extended ? std::uint8_t(data[at + 1]) << 8 : 0) + 1;
        info.blockSize = (std::uint8_t(data[at + size_t(sizeBytes) - 1]) & 0x1F) + 1;
        at += size_t(sizeBytes);
    }
    if (flags & 0x08)
        info.icRef = data.substr(at, 1);
    info.valid = true;
    return info;
}

std::vector<int> Memory::lockedBlocks() const
{
    std::vector<int> out;
    for (size_t i = 0; i < blocks.size(); ++i) {
        if (blocks[i].locked == 1)
            out.push_back(int(i));
    }
    return out;
}

std::vector<int> Memory::unreadableBlocks() const
{
    std::vector<int> out;
    for (size_t i = 0; i < blocks.size(); ++i) {
        if (blocks[i].data.empty())
            out.push_back(int(i));
    }
    return out;
}

Bytes Memory::data(const std::string &uid) const
{
    Bytes out;
    for (size_t i = 0; i < blocks.size(); ++i) {
        if (blocks[i].data.empty() || isCounterBlock(uid, int(i)))
            break;
        out += blocks[i].data;
    }
    return out;
}

JsonObject request(const std::string &uid, const Bytes &data, bool option)
{
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_I15_XFER)},
                   {SP_KEY_UID, jsonString(uid)},
                   {SP_KEY_DATA, jsonString(toHex(data))}};
    if (option)
        cmd.emplace_back(SP_KEY_FLAGS, jsonNumber(0x40));
    return cmd;
}

// The number of blocks is sent minus one
Bytes readRequest(int first, int count, bool multiple, bool extended)
{
    Bytes out;
    out += char(multiple ? (extended ? ExtReadMultiple : ReadMultiple)
                         : (extended ? ExtReadSingle : ReadSingle));
    const auto number = [&out, extended](int n) {
        out += char(n & 0xFF);
        if (extended)
            out += char(n >> 8);
    };
    number(first);
    if (multiple)
        number(count - 1);
    return out;
}

// Option flag: lock status before each block
std::vector<Block> parseBlocks(const Bytes &data, int count, int blockSize, bool option)
{
    const long long unit = (long long)blockSize + (option ? 1 : 0);
    const long long size = (long long)data.size();
    if (blockSize < 1 || data.empty() || size % unit != 0 || size > (long long)count * unit)
        return {};
    // Could also be all blocks without status
    if (option && count > 1 && size == (long long)count * blockSize)
        return {};
    std::vector<Block> out;
    for (long long i = 0; i < size; i += unit) {
        Block b;
        if (option)
            b.locked = std::uint8_t(data[size_t(i)]) & 0x01;
        b.data = data.substr(size_t(i) + (option ? 1 : 0), size_t(blockSize));
        out.push_back(b);
    }
    return out;
}

// Manufacturer codes: SL2S2602 9.2.1, DS13519 Table 86
std::string manufacturer(const std::string &uid)
{
    const Bytes b = uidBytes(uid);
    if (b.empty())
        return {};
    switch (std::uint8_t(b[1])) {
    case 0x02:
        return "STMicroelectronics";
    case 0x04:
        return "NXP";
    default:
        return {};
    }
}

Text chipName(const std::string &uid, const Bytes &icRef)
{
    switch (icode(uid)) {
    case Icode::Sli:
        return plain("ICODE SLI");
    case Icode::Slix:
        return plain("ICODE SLIX");
    case Icode::Slix2:
        return plain("ICODE SLIX2");
    case Icode::None:
        break;
    }
    const Bytes b = uidBytes(uid);
    // IC reference: DS13519 Table 161
    if (!b.empty() && std::uint8_t(b[1]) == 0x02 && icRef.size() == 1) {
        if (std::uint8_t(icRef[0]) == 0x50)
            return plain("ST25DV04KC");
        if (std::uint8_t(icRef[0]) == 0x51)
            return plain("ST25DV16KC/ST25DV64KC");
    }
    const std::string name = manufacturer(uid);
    if (!name.empty())
        //: %1 = manufacturer
        return OSC_TR("type5", "NFC-V tag (%1)").arg(name);
    //: %1 = manufacturer code of the UID, hex
    return OSC_TR("type5", "NFC-V tag (manufacturer %1)").arg(b.empty() ? std::string("?") : toHex(b.substr(1, 1)));
}

bool isSlix2(const std::string &uid)
{
    return icode(uid) == Icode::Slix2;
}

bool isCounterBlock(const std::string &uid, int block)
{
    return block == 79 && icode(uid) == Icode::Slix2;
}

// Measured with an ICODE SLIX2
// WRITE PASSWORD, LOCK BLOCK: refused when repeated
// SET PASSWORD: refused after a power loss
bool isRepeatable(const std::string &uid, const Bytes &data)
{
    if (data.size() < 2)
        return false;
    const std::uint8_t second = std::uint8_t(data[1]);
    switch (std::uint8_t(data[0])) {
    case WriteSingle:
        // Other NXP chips: counter block not known here
        return !isCounterBlock(uid, second) && (icode(uid) != Icode::None || manufacturer(uid) != "NXP");
    case WriteAfi:
    case WriteDsfid:
        return true;
    case ResetEas:
    case NxpSystemInformation:
    case GetRandomNumber:
    case ProtectPage:
        return second == NxpManufacturer;
    default:
        return false;
    }
}

bool changesTag(std::uint8_t code)
{
    switch (code) {
    case ReadSingle:
    case ReadMultiple:
    case SystemInformation:
    case ExtReadSingle:
    case ExtReadMultiple:
    case ExtSystemInformation:
    case NxpSystemInformation:
    case GetRandomNumber:
    case SetPassword:
    case ReadSignature:
        return false;
    default:
        return true;
    }
}

std::array<NxpInfo::Page, 2> NxpInfo::pages(int last) const
{
    return {{{0, pointer - 1, readProtectedL(), writeProtectedL()},
             {pointer, last, readProtectedH(), writeProtectedH()}}};
}

bool NxpInfo::writeProtected(int block) const
{
    const std::array<Page, 2> both = pages(block);
    return valid && (block <= both[0].last ? both[0] : both[1]).write;
}

// SL2S2602 Table 71: pointer, conditions, locks
NxpInfo parseNxpInfo(const Bytes &data)
{
    NxpInfo info;
    if (data.size() < 7)
        return info;
    info.valid = true;
    info.pointer = std::uint8_t(data[0]);
    info.conditions = std::uint8_t(data[1]);
    info.locks = std::uint8_t(data[2]);
    return info;
}

Bytes nxpRequest(std::uint8_t code, const Bytes &parameters)
{
    return Bytes(1, char(code)) + char(NxpManufacturer) + parameters;
}

// 4-byte container: OpenPrintTag utils/nfc_initialize.py @9794821
Bytes ndefMessage(const Bytes &data, bool *found, size_t *start)
{
    *found = false;
    if (data.size() < 4 || std::uint8_t(data[0]) != 0xE1 || data[2] == 0)
        return {};
    // The length counts the bytes behind the container
    const Bytes message = ndef::findTlvMessage(data.substr(4, size_t(std::uint8_t(data[2])) * 8), found, start);
    if (*found && start)
        *start += 4;
    return message;
}

} // namespace osc::type5

#ifndef OSC_READERJSON_H
#define OSC_READERJSON_H

#include "OscProtocol.h"
#include "OscReaderInfo.h"
#include "OscReply.h"
#include "OscSplitter.h"

#include <climits>
#include <cmath>
#include <string>
#include <vector>

// Reader information and replies from any JSON tree
// Value: as in OscSpoolmanJson.h, and flat()
namespace osc::json {

// Strings of a list, others left out
template <typename Value>
std::vector<std::string> strings(const Value &list)
{
    std::vector<std::string> out;
    if (list.isArray()) {
        list.each([&out](const Value &entry) {
            if (entry.isString())
                out.push_back(entry.text());
            return true;
        });
    }
    return out;
}

template <typename Value>
std::string text(const Value &value)
{
    return value.isString() ? value.text() : std::string();
}

// Whole number, else fallback
template <typename Value>
long long whole(const Value &value, long long fallback)
{
    if (!value.isNumber())
        return fallback;
    const double n = value.number();
    return std::floor(n) == n && std::fabs(n) < 9223372036854775808.0 ? static_cast<long long>(n) : fallback;
}

template <typename Value>
int wholeInt(const Value &value, int fallback)
{
    const long long n = whole(value, fallback);
    return n >= INT_MIN && n <= INT_MAX ? static_cast<int>(n) : fallback;
}

template <typename Value>
ReaderInfo readInfo(const Value &message)
{
    ReaderInfo r;
    r.valid = true;
    r.protocol = ReaderInfo::protocolOf(wholeInt(message.at(SP_KEY_PROTO), 1));
    r.firmware = wholeInt(message.at(SP_KEY_FW), 0);
    r.device = text(message.at(SP_KEY_DEVICE));
    r.mcu = text(message.at(SP_KEY_MCU));
    r.board = text(message.at(SP_KEY_BOARD));
    r.commands = strings(message.at(SP_KEY_CMDS));
    // One entry per slot, also without chip
    if (const Value readers = message.at(SP_KEY_READERS); readers.isArray()) {
        readers.each([&r](const Value &slot) {
            r.readers.push_back({text(slot.at(SP_KEY_CHIP)), text(slot.at(SP_KEY_VER)), strings(slot.at(SP_KEY_RF)),
                                 strings(slot.at(SP_KEY_RAW)), text(slot.at(SP_KEY_BUS))});
            return true;
        });
    }
    r.chips = strings(message.at(SP_KEY_CHIPS));
    r.maxLine = ReaderInfo::limitOf(whole(message.at(SP_KEY_MAXLINE), -1));
    r.maxData = ReaderInfo::limitOf(whole(message.at(SP_KEY_MAXDATA), -1));
    r.events = strings(message.at(SP_KEY_EVENTS));
    return r;
}

template <typename Value>
Reply readReply(const Value &message)
{
    Reply reply;
    reply.message = message.flat();
    if (const Value tags = message.at(SP_KEY_TAGS); tags.isArray()) {
        tags.each([&reply](const Value &tag) {
            if (tag.isObject())
                reply.tags.push_back(tag.flat());
            return true;
        });
    }
    const Value magic = message.at(SP_KEY_MAGIC);
    reply.hasMagic = magic.isArray();
    reply.magic = strings(magic);
    if (const Value blocks = message.at(KeyBlocks); blocks.isArray()) {
        blocks.each([&reply](const Value &block) {
            reply.blocks.push_back(text(block));
            return true;
        });
    }
    return reply;
}

} // namespace osc::json

#endif // OSC_READERJSON_H

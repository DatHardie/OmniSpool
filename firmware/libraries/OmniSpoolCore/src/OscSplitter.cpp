#include "OscSplitter.h"

#include "OscBambu.h"
#include "OscMfc.h"
#include "OscProtocol.h"
#include "OscStrings.h"
#include "OscType5.h"

#include <algorithm>
#include <limits>

namespace osc {

namespace {

constexpr int NtagSmallestUserPages = 36; // NTAG213, pages 4-39
constexpr int NtagMaxBytes = 892;         // ntagwrite: CC and 888 user bytes
constexpr int NtagMaxPages = 256;         // page numbers have one byte
constexpr int MinTagWaitMs = 100;
// Search in turns: ISO 14443-A, then ISO 15693
constexpr int SelectTurnMs = 500;
constexpr int InventoryTurnMs = 300;
constexpr int XferTries = 3; // the reader repeats only reading

bool isNumber(const JsonObject &object, const char *key)
{
    return jsonValue(object, key).kind == JsonValue::Kind::Number;
}

// Line with the short wait of osc::Repeat
int timedSize(JsonObject command)
{
    if (!isNumber(command, SP_KEY_TIMEOUT))
        jsonInsert(&command, SP_KEY_TIMEOUT, jsonNumber(type5::AgainMs));
    return lineSize(std::move(command));
}

// Pieces of write data; empty if impossible
// Only what one command could carry
std::vector<JsonObject> splitWrite(const JsonObject &command, int maxLine, int unit, const char *posKey,
                                   int maxBytes)
{
    const std::string text = stringAt(command, SP_KEY_DATA);
    const Bytes data = looseHex(text);
    if (data.empty() || data.size() % size_t(unit) != 0 || data.size() > size_t(maxBytes)
        || data.size() * 2 != text.size() || !isNumber(command, posKey))
        return {};
    const long long start = intAt(command, posKey);
    JsonObject empty = command;
    // Every piece names the whole range (firmware 36)
    jsonInsert(&empty, SP_KEY_END, jsonNumber(start + int(data.size()) / unit - 1));
    jsonInsert(&empty, SP_KEY_DATA, jsonString(std::string()));
    const int room = maxLine - timedSize(empty) - 8; // longer position number
    const int units = std::min(room / (2 * unit), mfc::MaxBlocks);
    if (units < 1)
        return {};
    std::vector<JsonObject> pieces;
    for (int pos = 0; pos < int(data.size()); pos += units * unit) {
        JsonObject piece = empty;
        jsonInsert(&piece, posKey, jsonNumber(start + pos / unit));
        jsonInsert(&piece, SP_KEY_DATA, jsonString(toHex(data.substr(size_t(pos), size_t(units * unit)))));
        pieces.push_back(std::move(piece));
    }
    return pieces;
}

// The same result, or nothing was sent
bool mayRepeat(const JsonObject &command, const std::string &code)
{
    const std::string cmd = stringAt(command, SP_KEY_CMD);
    const Bytes data = looseHex(stringAt(command, SP_KEY_DATA));
    const bool noTag = code == SP_ERR_NO_TAG, lost = code == SP_ERR_TAG_LOST;
    const bool isSure = code == SP_ERR_READ_FAILED || code == SP_ERR_WRITE_FAILED || code == SP_ERR_VERIFY_FAILED
                        || code == SP_ERR_WRONG_TAG; // no lost answer to a password
    const bool timed = isNumber(command, SP_KEY_TIMEOUT);
    // A flow that waits shorter repeats itself
    if (cmd != SP_CMD_RAW && intAt(command, SP_KEY_TIMEOUT, Splitter::TagWaitMs) < type5::AgainMs)
        return false;
    if (cmd == SP_CMD_SELECT) // after no_tag it has searched all the time
        return lost;
    if (cmd == SP_CMD_MFC_READ || cmd == SP_CMD_MFC_WPROBE || cmd == SP_CMD_SCAN)
        return noTag || lost;
    if (cmd == SP_CMD_MFC_WRITE) { // the jobs repeat the rest
        const mfc::Write write{intAt(command, SP_KEY_BLOCK), data};
        return noTag && write.block != 0 && !mfc::isFinal(write);
    }
    // Tags may count wrong passwords
    if (cmd == SP_CMD_NTAG_READ || (cmd == SP_CMD_NTAG_WRITE && intAt(command, SP_KEY_PAGE) > 3))
        return noTag || isSure || (lost && stringAt(command, SP_KEY_PWD).empty());
    if (cmd == SP_CMD_NTAG_PROTECT || cmd == SP_CMD_NTAG_UNPROTECT)
        return noTag || code == SP_ERR_WRONG_TAG;
    if (cmd == SP_CMD_RAW)
        return noTag && data.compare(0, 1, "\x30") == 0;
    if (cmd != SP_CMD_I15_XFER || data.empty())
        return false;
    const std::uint8_t request = std::uint8_t(data[0]);
    const bool same = type5::isRepeatable(stringAt(command, SP_KEY_UID), data)
                      || (!type5::changesTag(request) && request != type5::SetPassword);
    // The random number ends with the field.
    // findTag(), analysis and OpenPrintTag flow repeat reads themselves
    const bool own = timed || request == type5::GetRandomNumber || request == type5::SystemInformation;
    return same && (noTag || (!own && (lost || code == SP_ERR_READ_FAILED)));
}

// The first try may have changed the tag
bool maybeChanged(const JsonObject &command, const std::string &code)
{
    const Bytes data = looseHex(stringAt(command, SP_KEY_DATA));
    const bool changes = stringAt(command, SP_KEY_CMD) == SP_CMD_NTAG_WRITE
                         || (!data.empty() && stringAt(command, SP_KEY_CMD) == SP_CMD_I15_XFER
                             && type5::changesTag(std::uint8_t(data[0])));
    return changes && (maybeWritten(code) || code == SP_ERR_READ_FAILED);
}

} // namespace

void Repeat::sent(const JsonObject &command, int maxLine)
{
    wipe();
    m_command = command;
    m_first = {};
    m_maxLine = maxLine;
}

bool Repeat::wants(const Reply &reply)
{
    if (reply.isOk() || !m_first.message.empty() || !mayRepeat(m_command, reply.code()))
        return false;
    m_first = reply;
    // "raw" waits for the answer, not a tag
    if (stringAt(m_command, SP_KEY_CMD) == SP_CMD_RAW)
        return true;
    JsonObject timed = m_command;
    jsonInsert(&timed, SP_KEY_TIMEOUT,
               jsonNumber(reply.code() == SP_ERR_TAG_LOST ? type5::SlipMs : type5::AgainMs));
    if (lineSize(timed) <= m_maxLine)
        std::swap(m_command, timed);
    osc::wipe(&timed);
    return true;
}

const Reply &Repeat::counting(const Reply &reply) const
{
    const std::string first = m_first.code();
    if (first.empty() || first == SP_ERR_NO_TAG || reply.isOk())
        return reply;
    // "no_tag" would mean nothing was sent
    // The same goes for a refusal before writing
    const bool earlier = maybeChanged(m_command, first) && !maybeChanged(m_command, reply.code());
    return earlier || notSentToTag(reply.code()) ? m_first : reply;
}

void Repeat::wipe()
{
    osc::wipe(&m_command);
    m_first = {};
}

int lineSize(JsonObject command)
{
    jsonInsert(&command, SP_KEY_ID, jsonNumber(std::numeric_limits<int>::max()));
    return int(compactJson(command).size());
}

Splitter::Made Splitter::refusal(const char *code, const Text &text)
{
    Made made;
    made.reply.message = {{SP_KEY_STATUS, jsonString(SP_ST_ERROR)}, {SP_KEY_CODE, jsonString(code)}};
    made.error = text;
    return made;
}

Splitter::Made Splitter::refusal(const char *code, const std::string &text)
{
    return refusal(code, Text("", "%1").arg(text));
}

Text Splitter::tooLong(std::size_t size, int maxLine)
{
    if (size <= std::size_t(maxLine))
        return {};
    return OSC_TR("ReaderConnection", "The command is too long for this reader (%1 of %2 characters).")
        .arg(size)
        .arg(maxLine);
}

Splitter::Plan Splitter::plan(const JsonObject &command, const ReaderInfo &reader, int tagWaitMs, Text *error)
{
    reset();
    const std::string cmd = stringAt(command, SP_KEY_CMD);
    State s;
    s.command = command;
    if (tagWaitMs > 0 && (cmd == SP_CMD_SELECT || cmd == CmdBambuRead)
        && jsonValue(command, SP_KEY_TIMEOUT).kind == JsonValue::Kind::Missing)
        jsonInsert(&s.command, SP_KEY_TIMEOUT, jsonNumber(tagWaitMs));
    s.maxData = reader.maxData;
    if ((cmd == CmdBambuRead || cmd == SP_CMD_SELECT) && reader.supports(SP_CMD_I15_INV)
        && reader.hasRf(SP_RF_15693))
        s.findMs = intAt(s.command, SP_KEY_TIMEOUT, TagWaitMs);
    const int maxBlocks = std::min(mfc::MaxBlocks, reader.maxData / 16);
    const int count = intAt(command, SP_KEY_COUNT);
    const bool mfcWrite = cmd == SP_CMD_MFC_WRITE;
    if (cmd == SP_CMD_SELECT && s.findMs > 0) {
        s.kind = Kind::Find;
    } else if (cmd == CmdBambuRead) {
        s.kind = Kind::BambuRead;
        JsonObject select{{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}};
        const JsonValue timeout = jsonValue(s.command, SP_KEY_TIMEOUT);
        if (timeout.kind != JsonValue::Kind::Missing)
            jsonInsert(&select, SP_KEY_TIMEOUT, timeout);
        s.pending = {select};
        s.total = 17; // select, 16 sectors
    } else if (cmd == SP_CMD_NTAG_READ
               && jsonValue(command, SP_KEY_PAGE).kind == JsonValue::Kind::Missing) {
        s.kind = Kind::NtagRead;
        JsonObject first = command;
        jsonInsert(&first, SP_KEY_PAGE, jsonNumber(4));
        jsonInsert(&first, SP_KEY_COUNT,
                   jsonNumber(std::min(NtagSmallestUserPages, std::max(1, reader.maxData / 4))));
        s.pending = {first};
    } else if (cmd == SP_CMD_MFC_READ && isNumber(command, SP_KEY_BLOCK) && count > maxBlocks
               && count <= mfc::MaxBlocks && maxBlocks > 0) {
        s.kind = Kind::MfcRead;
        const long long block = intAt(command, SP_KEY_BLOCK);
        for (int b = 0; b < count; b += maxBlocks) {
            JsonObject piece = command;
            jsonInsert(&piece, SP_KEY_BLOCK, jsonNumber(block + b));
            jsonInsert(&piece, SP_KEY_COUNT, jsonNumber(std::min(maxBlocks, count - b)));
            s.pending.push_back(std::move(piece));
        }
        s.total = int(s.pending.size());
    } else if ((mfcWrite && lineSize(command) > reader.maxLine)
               || (cmd == SP_CMD_NTAG_WRITE && timedSize(command) > reader.maxLine)) {
        s.kind = Kind::Write;
        s.pending = mfcWrite
                        ? splitWrite(command, reader.maxLine, 16, SP_KEY_BLOCK, mfc::MaxBlocks * 16)
                        : splitWrite(command, reader.maxLine, 4, SP_KEY_PAGE, NtagMaxBytes);
        if (s.pending.empty() && lineSize(command) <= reader.maxLine) {
            m_s.command = std::move(s.command);
            return Plan::Whole;
        }
        if (s.pending.empty()) {
            *error = tooLong(std::size_t(lineSize(command)), reader.maxLine);
            return Plan::Refused;
        }
        // Last page first: older firmware refuses before writing
        if (!mfcWrite)
            std::rotate(s.pending.begin(), s.pending.end() - 1, s.pending.end());
        s.total = int(s.pending.size());
    } else if (cmd == SP_CMD_I15_XFER && lineSize(command) <= reader.maxLine
               && type5::isRepeatable(stringAt(command, SP_KEY_UID), looseHex(stringAt(command, SP_KEY_DATA)))) {
        s.kind = Kind::Repeat;
        s.pending = {command};
    } else {
        m_s.command = std::move(s.command);
        return Plan::Whole;
    }
    m_s = std::move(s);
    return Plan::Split;
}

Splitter::Next Splitter::first(long long nowMs)
{
    if (m_s.findMs > 0) {
        m_s.pending.clear();
        m_s.findStart = nowMs;
        return send({}, findRequest(SP_CMD_SELECT, nowMs));
    }
    return m_s.pending.empty() ? Next() : sendPending({});
}

Splitter::Next Splitter::send(Next next, JsonObject command)
{
    m_s.sent = stringAt(command, SP_KEY_CMD);
    next.send = true;
    next.command = std::move(command);
    return next;
}

Splitter::Next Splitter::sendPending(Next next)
{
    JsonObject command = std::move(m_s.pending.front());
    m_s.pending.erase(m_s.pending.begin());
    if (m_s.kind == Kind::BambuRead)
        m_s.sector = command;
    return send(std::move(next), std::move(command));
}

Splitter::Next Splitter::finish(Next next, Made made) const
{
    // The caller knows only its own command
    jsonInsert(&made.reply.message, SP_KEY_CMD, jsonString(stringAt(m_s.command, SP_KEY_CMD)));
    jsonRemove(&made.reply.message, SP_KEY_ID);
    next.reply = std::move(made.reply);
    next.error = std::move(made.error);
    return next;
}

Reply Splitter::otherTag(const JsonObject &found, const std::string &expectedUid, Text *error)
{
    //: %1 = UID on the reader, %2 = expected UID
    *error = OSC_TR("ReaderConnection", "Tag %1 is on the reader instead of tag %2.")
                 .arg(stringAt(found, SP_KEY_UID))
                 .arg(expectedUid);
    Reply other = refusal(SP_ERR_TAG_MISMATCH, *error).reply;
    for (const char *key : {SP_KEY_CMD, SP_KEY_ID, SP_KEY_UID, SP_KEY_TYPE}) {
        const JsonValue v = jsonValue(found, key);
        if (v.kind != JsonValue::Kind::Missing)
            jsonInsert(&other.message, key, v);
    }
    return other;
}

JsonObject Splitter::findRequest(const char *cmd, long long nowMs) const
{
    const long long left = m_s.findMs - (nowMs - m_s.findStart);
    const int turn = std::string(cmd) == SP_CMD_SELECT ? SelectTurnMs : InventoryTurnMs;
    return {{SP_KEY_CMD, jsonString(cmd)},
            {SP_KEY_TIMEOUT, jsonNumber(std::max<long long>(MinTagWaitMs, std::min<long long>(left, turn)))}};
}

bool Splitter::findTag(const Reply &reply, const std::string &expectedUid, long long nowMs, Next *next,
                       Made *current)
{
    const bool ok = reply.isOk();
    const std::string code = reply.code();
    const bool none = !ok && code == SP_ERR_NO_TAG;
    if (m_s.sent == SP_CMD_SELECT) {
        if (!none && code != SP_ERR_TAG_LOST)
            return true;
        *next = send(std::move(*next), findRequest(SP_CMD_I15_INV, nowMs));
        return false;
    }
    if (m_s.sent == SP_CMD_I15_INV) {
        if ((none || (ok && reply.tags.empty())) && nowMs - m_s.findStart < m_s.findMs) {
            *next = send(std::move(*next), findRequest(SP_CMD_SELECT, nowMs));
            return false;
        }
        if (!ok)
            return true;
        if (reply.tags.empty()) {
            *current = refusal(SP_ERR_NO_TAG, OSC_TR("ReaderConnection", "No tag on the reader."));
            return true;
        }
        JsonObject tag = reply.tags.front();
        for (const JsonObject &t : reply.tags) {
            if (equalNoCase(stringAt(t, SP_KEY_UID), expectedUid))
                tag = t;
        }
        const std::string uid = stringAt(tag, SP_KEY_UID);
        if (!expectedUid.empty() && !equalNoCase(uid, expectedUid)) {
            current->reply = otherTag(tag, expectedUid, &current->error);
            return true;
        }
        next->uidFound = true;
        if (reply.tags.size() > 1)
            //: %1 = number of tags, %2 = UID
            next->log = OSC_TR("ReaderConnection", "%1 NFC-V tags are on the reader; using %2.")
                            .arg(reply.tags.size())
                            .arg(uid);
        m_s.nfcV = {{SP_KEY_STATUS, jsonString(SP_ST_OK)},
                    {SP_KEY_UID, jsonString(uid)},
                    {SP_KEY_TYPE, jsonString(type5::SelectType)}};
        const JsonValue dsfid = jsonValue(tag, SP_KEY_DSFID);
        if (dsfid.kind != JsonValue::Kind::Missing)
            jsonInsert(&m_s.nfcV, SP_KEY_DSFID, dsfid);
        *next = send(std::move(*next), type5::request(uid, Bytes(1, char(type5::SystemInformation)), false));
        return false;
    }
    // One lost answer is no lost tag
    const bool lost = code == SP_ERR_TAG_LOST && m_s.kept.message.empty();
    if (lost || (code == SP_ERR_READ_FAILED && ++m_s.garbled < XferTries)) {
        const std::string uid = stringAt(m_s.nfcV, SP_KEY_UID);
        JsonObject again = type5::request(uid, Bytes(1, char(type5::SystemInformation)), false);
        if (lost) {
            m_s.kept = reply;
            jsonInsert(&again, SP_KEY_TIMEOUT, jsonNumber(type5::SlipMs));
        }
        *next = send(std::move(*next), std::move(again));
        return false;
    }
    if (none && !m_s.kept.message.empty())
        *current = {m_s.kept, {}};
    // Optional command: a refusal is an answer
    if (!ok && code != SP_ERR_TAG_ERROR && code != SP_ERR_READ_FAILED)
        return true;
    if (ok) {
        const JsonValue data = jsonValue(reply.message, SP_KEY_DATA);
        if (data.kind != JsonValue::Kind::Missing)
            jsonInsert(&m_s.nfcV, type5::KeySystemInfo, data);
    }
    *current = Made();
    current->reply.message = m_s.nfcV;
    return true;
}

bool Splitter::takeBambu(const Made &current, Next *next)
{
    const JsonObject &message = current.reply.message;
    if (m_s.done > 0) {
        const Bytes data = looseHex(stringAt(message, SP_KEY_DATA));
        for (size_t i = 0; i + 16 <= data.size(); i += 16)
            m_s.blocks.push_back(toHex(data.substr(i, 16)));
        return true;
    }
    // UID first, then 16 sectors with its keys
    m_s.kept = current.reply;
    m_s.uid = stringAt(message, SP_KEY_UID);
    const std::string type = stringAt(message, SP_KEY_TYPE);
    if (type != "MIFARE_1K" && type != "MIFARE_4K") {
        Made wrong = refusal(SP_ERR_WRONG_TAG, "Not a MIFARE Classic tag");
        jsonInsert(&wrong.reply.message, SP_KEY_UID, jsonString(m_s.uid));
        jsonInsert(&wrong.reply.message, SP_KEY_TYPE, jsonString(type));
        *next = finish(std::move(*next), wrong);
        return false;
    }
    const std::vector<Bytes> keys = bambu::Dump::deriveKeysA(looseHex(m_s.uid), m_hmac);
    if (keys.size() != 16) {
        *next = finish(std::move(*next), refusal(SP_ERR_INTERNAL, "No UID for the Bambu keys"));
        return false;
    }
    for (int sector = 0; sector < 16; ++sector) {
        m_s.pending.push_back({{SP_KEY_CMD, jsonString(SP_CMD_MFC_READ)},
                               {SP_KEY_BLOCK, jsonNumber(sector * 4)},
                               {SP_KEY_COUNT, jsonNumber(4)},
                               {SP_KEY_KEY, jsonString(toHex(keys[size_t(sector)]))},
                               {SP_KEY_UID, jsonString(m_s.uid)}});
    }
    return true;
}

Splitter::Next Splitter::reply(const Reply &reply, const std::string &expectedUid, long long nowMs)
{
    Next next;
    Made current{reply, {}};
    JsonObject &message = current.reply.message;
    if (m_s.findMs > 0 && m_s.done == 0) {
        if (!findTag(reply, expectedUid, nowMs, &next, &current))
            return next;
        if (m_s.kind == Kind::Find)
            return finish(std::move(next), std::move(current));
    }
    const std::string code = stringAt(message, SP_KEY_CODE);
    if (m_s.kind == Kind::Repeat) {
        // "no_tag" would mean nothing was sent
        if (m_s.garbled > 0 && notSentToTag(code))
            return finish(std::move(next), {m_s.kept, {}});
        if (code != SP_ERR_WRITE_FAILED || ++m_s.garbled == XferTries)
            return finish(std::move(next), std::move(current));
        m_s.kept = current.reply;
        return send(std::move(next), m_s.command);
    }
    if (stringAt(message, SP_KEY_STATUS) == SP_ST_ERROR) {
        if (m_s.kind == Kind::BambuRead && m_s.done > 0) {
            if ((code == SP_ERR_AUTH_FAILED && m_s.logins.refused())
                || (code == SP_ERR_READ_FAILED && m_s.reads.refused()))
                return send(std::move(next), m_s.sector);
            // Names the sector and the likely reason
            const int b = intAt(message, SP_KEY_BLOCK, -1);
            if (code == SP_ERR_AUTH_FAILED)
                return finish(std::move(next),
                              refusal(b == 0 ? "no_data" : SP_ERR_READ_FAILED,
                                          "Bambu key not accepted at sector " + std::to_string(b / 4)
                                              + " (not an original Bambu tag?)"));
            if (code == SP_ERR_READ_FAILED && b >= 0)
                return finish(std::move(next),
                              refusal(SP_ERR_READ_FAILED, "Read error at block " + std::to_string(b) + " (sector "
                                                                  + std::to_string(b / 4) + ")"));
        }
        // MIFARE Classic goes on with another key
        const bool nextKey = stringAt(m_s.command, SP_KEY_CMD) == SP_CMD_MFC_WRITE && code == SP_ERR_AUTH_FAILED;
        // "no_tag" would mean nothing was written
        if (m_s.kind == Kind::Write && m_s.done > 0 && !nextKey && code != SP_ERR_VERIFY_FAILED)
            jsonInsert(&message, SP_KEY_CODE, jsonString(SP_ERR_WRITE_FAILED));
        return finish(std::move(next), std::move(current));
    }
    switch (m_s.kind) {
    case Kind::Write:
        m_s.bytes += intAt(message, SP_KEY_BYTES);
        break;
    case Kind::MfcRead:
    case Kind::NtagRead:
        if (m_s.done == 0)
            m_s.kept = current.reply;
        m_s.data += looseHex(stringAt(message, SP_KEY_DATA));
        break;
    case Kind::BambuRead:
        if (!takeBambu(current, &next))
            return next;
        m_s.logins.restart();
        m_s.reads.restart();
        break;
    case Kind::None:
    case Kind::Find:
    case Kind::Repeat: // answered above
        break;
    }
    ++m_s.done;
    if (m_s.kind == Kind::NtagRead && m_s.done == 1) {
        // Remaining user memory from the page count
        const int userPages = std::clamp(intAt(message, SP_KEY_PAGES), 0, NtagMaxPages) - 9;
        const int maxPages = std::max(1, m_s.maxData / 4);
        for (int page = 4 + int(m_s.data.size() / 4); page < 4 + userPages; page += maxPages) {
            JsonObject piece = m_s.command;
            jsonInsert(&piece, SP_KEY_PAGE, jsonNumber(page));
            jsonInsert(&piece, SP_KEY_COUNT, jsonNumber(std::min(maxPages, 4 + userPages - page)));
            m_s.pending.push_back(std::move(piece));
        }
        m_s.total = 1 + int(m_s.pending.size());
    }
    if (m_s.total > 1) {
        next.done = m_s.done;
        next.total = m_s.total;
    }
    if (!m_s.pending.empty())
        return sendPending(std::move(next));
    Made answer{m_s.kind == Kind::Write ? std::move(current.reply) : m_s.kept, {}};
    JsonObject &whole = answer.reply.message;
    if (m_s.kind == Kind::Write) {
        jsonInsert(&whole, SP_KEY_BYTES, jsonNumber(m_s.bytes));
    } else if (m_s.kind == Kind::BambuRead) {
        answer.reply.blocks = m_s.blocks; // select reply and blocks
    } else {
        jsonInsert(&whole, SP_KEY_DATA, jsonString(toHex(m_s.data)));
        if (m_s.kind == Kind::MfcRead)
            jsonInsert(&whole, SP_KEY_BLOCK, jsonValue(m_s.command, SP_KEY_BLOCK));
        else
            jsonRemove(&whole, SP_KEY_PAGE);
    }
    return finish(std::move(next), std::move(answer));
}

} // namespace osc

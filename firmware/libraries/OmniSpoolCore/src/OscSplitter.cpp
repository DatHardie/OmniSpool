#include "OscSplitter.h"

#include "OscBambu.h"
#include "OscProtocol.h"
#include "OscStrings.h"
#include "OscType5.h"

#include <algorithm>
#include <limits>

namespace osc {

namespace {

constexpr int NtagSmallestUserPages = 36; // NTAG213, pages 4-39
constexpr int MfcMaxBlocks = 64;          // per mfcread/mfcwrite, PROTOCOL.md
constexpr int NtagMaxBytes = 892;         // ntagwrite: CC and 888 user bytes
constexpr int NtagMaxPages = 256;         // page numbers have one byte
constexpr int TagWaitMs = 10000;          // default of "timeout", PROTOCOL.md
constexpr int MinTagWaitMs = 100;
// Search in turns: ISO 14443-A, then ISO 15693
constexpr int SelectTurnMs = 500;
constexpr int InventoryTurnMs = 300;

using From = Splitter::Answer::From;

// Line with the longest id the sender adds
int lineSize(JsonObject command)
{
    jsonInsert(&command, SP_KEY_ID, jsonNumber(std::numeric_limits<int>::max()));
    return int(compactJson(command).size());
}

bool isNumber(const JsonObject &object, const char *key)
{
    return jsonValue(object, key).kind == JsonValue::Kind::Number;
}

bool sameUid(const std::string &a, const std::string &b)
{
    return upperAscii(a) == upperAscii(b);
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
    const int room = maxLine - lineSize(empty) - 8; // longer position number
    const int units = std::min(room / (2 * unit), MfcMaxBlocks);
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

Splitter::Answer errorAnswer(const char *code, const Text &text)
{
    Splitter::Answer a;
    a.set = {{SP_KEY_STATUS, jsonString(SP_ST_ERROR)}, {SP_KEY_CODE, jsonString(code)}};
    a.error = text;
    return a;
}

// Not translated, as the reader's own texts
Splitter::Answer errorAnswer(const char *code, const std::string &text)
{
    return errorAnswer(code, Text("", "%1").arg(text));
}

} // namespace

Splitter::Plan Splitter::plan(const JsonObject &command, const ReaderInfo &reader, int tagWaitMs, Text *error)
{
    reset();
    const std::string cmd = stringAt(command, SP_KEY_CMD);
    State s;
    s.command = command;
    s.maxData = reader.maxData;
    if ((cmd == CmdBambuRead || cmd == SP_CMD_SELECT) && reader.supports(SP_CMD_I15_INV)
        && reader.hasRf(SP_RF_15693))
        s.findMs = intAt(command, SP_KEY_TIMEOUT, tagWaitMs > 0 ? tagWaitMs : TagWaitMs);
    const int maxBlocks = std::min(MfcMaxBlocks, reader.maxData / 16);
    const int count = intAt(command, SP_KEY_COUNT);
    const bool mfcWrite = cmd == SP_CMD_MFC_WRITE;
    if (cmd == SP_CMD_SELECT && s.findMs > 0) {
        s.kind = Kind::Find;
    } else if (cmd == CmdBambuRead) {
        s.kind = Kind::BambuRead;
        JsonObject select{{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}};
        const JsonValue timeout = jsonValue(command, SP_KEY_TIMEOUT);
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
               && count <= MfcMaxBlocks && maxBlocks > 0) {
        s.kind = Kind::MfcRead;
        const long long block = intAt(command, SP_KEY_BLOCK);
        for (int b = 0; b < count; b += maxBlocks) {
            JsonObject piece = command;
            jsonInsert(&piece, SP_KEY_BLOCK, jsonNumber(block + b));
            jsonInsert(&piece, SP_KEY_COUNT, jsonNumber(std::min(maxBlocks, count - b)));
            s.pending.push_back(std::move(piece));
        }
        s.total = int(s.pending.size());
    } else if ((mfcWrite || cmd == SP_CMD_NTAG_WRITE) && lineSize(command) > reader.maxLine) {
        s.kind = Kind::Write;
        s.pending = mfcWrite
                        ? splitWrite(command, reader.maxLine, 16, SP_KEY_BLOCK, MfcMaxBlocks * 16)
                        : splitWrite(command, reader.maxLine, 4, SP_KEY_PAGE, NtagMaxBytes);
        if (s.pending.empty()) {
            *error = OSC_TR("ReaderConnection", "The command is too long for this reader (%1 of %2 characters).")
                         .arg(lineSize(command))
                         .arg(reader.maxLine);
            return Plan::Refused;
        }
        // Last page first: older firmware refuses before writing
        if (!mfcWrite)
            std::rotate(s.pending.begin(), s.pending.end() - 1, s.pending.end());
        s.total = int(s.pending.size());
    } else {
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
    return send(std::move(next), std::move(command));
}

Splitter::Next Splitter::finish(Next next, Answer answer) const
{
    // The caller knows only its own command
    jsonInsert(&answer.set, SP_KEY_CMD, jsonString(stringAt(m_s.command, SP_KEY_CMD)));
    answer.removed.push_back(SP_KEY_ID);
    next.answer = std::move(answer);
    return next;
}

Splitter::Current Splitter::made(const Answer &answer)
{
    return {answer, answer.set};
}

Splitter::Answer Splitter::otherTag(const JsonObject &found, const std::string &expectedUid)
{
    //: %1 = UID on the reader, %2 = expected UID
    const Text text = OSC_TR("ReaderConnection", "Tag %1 is on the reader instead of tag %2.")
                          .arg(stringAt(found, SP_KEY_UID))
                          .arg(expectedUid);
    Answer other = errorAnswer(SP_ERR_TAG_MISMATCH, text);
    for (const char *key : {SP_KEY_CMD, SP_KEY_ID, SP_KEY_UID, SP_KEY_TYPE}) {
        const JsonValue v = jsonValue(found, key);
        if (v.kind != JsonValue::Kind::Missing)
            jsonInsert(&other.set, key, v);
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
                       Current *current)
{
    const bool ok = reply.isOk();
    const std::string code = reply.code();
    const bool none = !ok && code == SP_ERR_NO_TAG;
    if (m_s.sent == SP_CMD_SELECT) {
        if (!none)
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
            *current = made(errorAnswer(SP_ERR_NO_TAG, OSC_TR("ReaderConnection", "No tag on the reader.")));
            return true;
        }
        JsonObject tag = reply.tags.front();
        for (const JsonObject &t : reply.tags) {
            if (sameUid(stringAt(t, SP_KEY_UID), expectedUid))
                tag = t;
        }
        const std::string uid = stringAt(tag, SP_KEY_UID);
        if (!expectedUid.empty() && !sameUid(uid, expectedUid)) {
            *current = made(otherTag(tag, expectedUid));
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
    // Optional command: a refusal is an answer
    if (!ok && code != SP_ERR_TAG_ERROR && code != SP_ERR_READ_FAILED)
        return true;
    if (ok) {
        const JsonValue data = jsonValue(reply.message, SP_KEY_DATA);
        if (data.kind != JsonValue::Kind::Missing)
            jsonInsert(&m_s.nfcV, type5::KeySystemInfo, data);
    }
    Answer found;
    found.set = m_s.nfcV;
    *current = made(found);
    return true;
}

bool Splitter::takeBambu(const Current &current, Next *next)
{
    if (m_s.done > 0) {
        const Bytes data = looseHex(stringAt(current.message, SP_KEY_DATA));
        for (size_t i = 0; i + 16 <= data.size(); i += 16)
            m_s.blocks.push_back(toHex(data.substr(i, 16)));
        return true;
    }
    // UID first, then 16 sectors with its keys
    next->keep = true;
    m_s.uid = stringAt(current.message, SP_KEY_UID);
    const std::string type = stringAt(current.message, SP_KEY_TYPE);
    if (type != "MIFARE_1K" && type != "MIFARE_4K") {
        Answer wrong = errorAnswer(SP_ERR_WRONG_TAG, "Not a MIFARE Classic tag");
        jsonInsert(&wrong.set, SP_KEY_UID, jsonString(m_s.uid));
        jsonInsert(&wrong.set, SP_KEY_TYPE, jsonString(type));
        *next = finish(std::move(*next), wrong);
        return false;
    }
    const std::vector<Bytes> keys = bambu::Dump::deriveKeysA(looseHex(m_s.uid), m_hmac);
    if (keys.size() != 16) {
        *next = finish(std::move(*next), errorAnswer(SP_ERR_INTERNAL, "No UID for the Bambu keys"));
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
    Current current{{}, reply.message};
    current.answer.from = From::Current;
    if (m_s.findMs > 0 && m_s.done == 0) {
        if (!findTag(reply, expectedUid, nowMs, &next, &current))
            return next;
        if (m_s.kind == Kind::Find)
            return finish(std::move(next), current.answer);
    }
    const std::string code = stringAt(current.message, SP_KEY_CODE);
    if (stringAt(current.message, SP_KEY_STATUS) == SP_ST_ERROR) {
        if (m_s.kind == Kind::BambuRead && m_s.done > 0) {
            // Names the sector and the likely reason
            const int b = intAt(current.message, SP_KEY_BLOCK, -1);
            if (code == SP_ERR_AUTH_FAILED)
                return finish(std::move(next),
                              errorAnswer(b == 0 ? "no_data" : SP_ERR_READ_FAILED,
                                          "Bambu key not accepted at sector " + std::to_string(b / 4)
                                              + " (not an original Bambu tag?)"));
            if (code == SP_ERR_READ_FAILED && b >= 0)
                return finish(std::move(next),
                              errorAnswer(SP_ERR_READ_FAILED, "Read error at block " + std::to_string(b) + " (sector "
                                                                  + std::to_string(b / 4) + ")"));
        }
        // MIFARE Classic goes on with another key
        const bool nextKey = stringAt(m_s.command, SP_KEY_CMD) == SP_CMD_MFC_WRITE && code == SP_ERR_AUTH_FAILED;
        // "no_tag" would mean nothing was written
        if (m_s.kind == Kind::Write && m_s.done > 0 && !nextKey && code != SP_ERR_VERIFY_FAILED)
            jsonInsert(&current.answer.set, SP_KEY_CODE, jsonString(SP_ERR_WRITE_FAILED));
        return finish(std::move(next), current.answer);
    }
    switch (m_s.kind) {
    case Kind::Write:
        m_s.bytes += intAt(current.message, SP_KEY_BYTES);
        break;
    case Kind::MfcRead:
    case Kind::NtagRead:
        next.keep = m_s.done == 0;
        m_s.data += looseHex(stringAt(current.message, SP_KEY_DATA));
        break;
    case Kind::BambuRead:
        if (!takeBambu(current, &next))
            return next;
        break;
    case Kind::None:
    case Kind::Find:
        break;
    }
    ++m_s.done;
    if (m_s.kind == Kind::NtagRead && m_s.done == 1) {
        // Remaining user memory from the page count
        const int userPages = std::clamp(intAt(current.message, SP_KEY_PAGES), 0, NtagMaxPages) - 9;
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
    Answer answer;
    answer.from = m_s.kind == Kind::Write ? From::Current : From::Kept;
    if (m_s.kind == Kind::Write) {
        jsonInsert(&answer.set, SP_KEY_BYTES, jsonNumber(m_s.bytes));
    } else if (m_s.kind == Kind::BambuRead) {
        answer.blocks = m_s.blocks; // select reply and blocks
    } else {
        jsonInsert(&answer.set, SP_KEY_DATA, jsonString(toHex(m_s.data)));
        if (m_s.kind == Kind::MfcRead)
            jsonInsert(&answer.set, SP_KEY_BLOCK, jsonValue(m_s.command, SP_KEY_BLOCK));
        else
            answer.removed.push_back(SP_KEY_PAGE);
    }
    return finish(std::move(next), answer);
}

} // namespace osc

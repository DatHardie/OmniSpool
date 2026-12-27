#include "OscMagicClone.h"

#include "OscMfc.h"
#include "OscProtocol.h"
#include "OscReply.h"
#include "OscSplitter.h"

#include <algorithm>

namespace osc::magicclone {

namespace {

const char Ack[] = "0A"; // 4-bit ACK, ISO 14443-3 / MF1S50

Step field(bool on)
{
    return {{{SP_KEY_CMD, jsonString(SP_CMD_FIELD)}, {SP_KEY_ON, jsonBool(on)}},
            {},
            0,
            on ? OSC_STEP("magicclone", "Switch the field on") : OSC_STEP("magicclone", "Switch the field off"),
            {}};
}

Step raw(const Bytes &data, int bits, bool crc, const std::string &expect, const Text &step)
{
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_RAW)}, {SP_KEY_DATA, jsonString(toHex(data))}};
    if (bits)
        jsonInsert(&cmd, SP_KEY_BITS, jsonNumber(bits));
    if (crc)
        jsonInsert(&cmd, SP_KEY_CRC, jsonBool(true));
    return {cmd, expect, 0, step, {}};
}

// Field reset, Gen 1 unlock 40/43
std::vector<Step> unlock()
{
    std::vector<Step> steps{field(false), field(true),
            raw(Bytes(1, char(0x40)), 7, false, Ack, OSC_STEP("magicclone", "Unlock the tag (Gen 1, command 40)")),
            raw(Bytes(1, char(0x43)), 0, false, Ack, OSC_STEP("magicclone", "Unlock the tag (Gen 1, command 43)")),
            // ReadBlock0: boundTo() names the UID
            raw(Bytes("\x30\x00", 2), 0, true, {}, OSC_STEP("magicclone", "Check that the same tag is on the reader"))};
    for (int i = 2; i < int(steps.size()); ++i)
        steps[size_t(i)].back = i; // nothing is written yet
    return steps;
}

} // namespace

std::vector<Step> ufuidWrite(const Bytes &blocks, int firstBlock)
{
    std::vector<Step> steps = unlock();
    for (int b = 0; size_t(b) * 16 < blocks.size(); ++b) {
        const int block = firstBlock + b;
        //: %1 = block number
        steps.push_back(raw(Bytes("\xA0", 1) + char(block), 0, true, Ack,
                            OSC_STEP("magicclone", "Block %1: start writing").arg(block)));
        steps.back().back = 0;
        //: %1 = block number
        steps.push_back(raw(slice(blocks, size_t(b) * 16, 16), 0, true, Ack,
                            OSC_STEP("magicclone", "Block %1: send the data").arg(block)));
        steps.back().back = 1; // the unlocked session goes on
    }
    steps.push_back(field(false));
    return steps;
}

std::vector<Step> ufuidSeal()
{
    std::vector<Step> steps = unlock();
    steps.push_back(raw(Bytes("\xE1\x00", 2), 0, true, {}, OSC_STEP("magicclone", "Seal the tag, step 1 of 2")));
    steps.push_back(raw(Bytes("\x85\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x08", 16), 0,
                        true, {}, OSC_STEP("magicclone", "Seal the tag, step 2 of 2")));
    steps.push_back(field(false));
    return steps;
}

std::vector<Step> cuidWrite(const Bytes &blocks, const std::string &targetUid, int maxLine,
                            const std::vector<bool> &rest)
{
    const int count = int(blocks.size() / 16);
    if (count < 2)
        return {};
    // Transport key; the reader writes trailers last
    const auto write = [&blocks](int first, int n, const std::string &uid) {
        return JsonObject{{SP_KEY_CMD, jsonString(SP_CMD_MFC_WRITE)},
                          {SP_KEY_BLOCK, jsonNumber(first)},
                          {SP_KEY_KEY, jsonString("FFFFFFFFFFFF")},
                          {SP_KEY_DATA, jsonString(toHex(slice(blocks, size_t(first) * 16, size_t(n) * 16)))},
                          {SP_KEY_UID, jsonString(uid)}};
    };
    // Afterwards the card answers with this UID
    const std::string cloneUid = toHex(blocks.substr(0, 4));
    JsonObject first = write(0, 1, targetUid);
    jsonInsert(&first, SP_KEY_BLOCK0, jsonBool(true));
    //: %1 = UID
    const Text firstText = OSC_STEP("magicclone", "Block 0: write UID %1").arg(cloneUid);
    std::vector<Step> steps;
    if (rest.empty())
        steps.push_back({first, {}, 0, firstText, {}});
    const auto lacks = [&rest](int block) { return rest.empty() || rest[size_t(block / 4)]; };
    for (int block = 1; block < count;) {
        int end = std::min(count, (block / 4 + 1) * 4); // whole sectors
        if (!lacks(block)) {
            block = end;
            continue;
        }
        while (end + 4 <= count && lacks(end) && end + 4 - block <= mfc::MaxBlocks
               && lineSize(write(block, end + 4 - block, cloneUid)) <= maxLine)
            end += 4;
        //: %1 = first block, %2 = last block
        const Text text = OSC_STEP("magicclone", "Blocks %1 to %2: write and read back").arg(block).arg(end - 1);
        steps.push_back({write(block, end - block, cloneUid), {}, 0, text, {}});
        block = end;
    }
    return steps;
}

std::vector<Step> gtuWrite(const Bytes &blocks, const Bytes &password, int firstBlock)
{
    std::vector<Step> steps;
    for (int b = 0; size_t(b) * 16 < blocks.size(); ++b) {
        // CF pwd CD block data, answer 9000+CRC
        const Bytes frame = Bytes("\xCF", 1) + password + Bytes("\xCD", 1) + char(firstBlock + b)
                          + slice(blocks, size_t(b) * 16, 16);
        //: %1 = block number
        Step step = raw(frame, 0, true, "9000FD07", OSC_STEP("magicclone", "Block %1: write (Gen 4)").arg(firstBlock + b));
        jsonInsert(&step.command, SP_KEY_WUPA, jsonBool(true));
        jsonInsert(&step.command, SP_KEY_TIMEOUT, jsonNumber(GtuTimeoutMs));
        step.timeoutMs = 5000;
        step.back = 0;
        steps.push_back(step);
    }
    steps.push_back(field(false));
    return steps;
}

// Backdoors take any card
std::vector<Step> boundTo(const std::string &uid, std::vector<Step> steps, const std::string &newUid)
{
    std::vector<std::string> uids{uid};
    if (!newUid.empty() && newUid != uid)
        uids.push_back(newUid); // after block 0 is written
    for (Step &s : steps) {
        const JsonValue wupa = jsonValue(s.command, SP_KEY_WUPA);
        if ((wupa.kind == JsonValue::Kind::Bool && wupa.text == "true")
            || stringAt(s.command, SP_KEY_DATA) == ReadBlock0)
            s.uids = uids;
    }
    steps.insert(steps.begin(), Step{{{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}},
                                     {},
                                     0,
                                     OSC_STEP("magicclone", "Check that the same tag is on the reader"),
                                     uids,
                                     0});
    return steps;
}

bool nothingWritten(bool backdoor, int failedStep, const std::string &code)
{
    // Up to ReadBlock0 of boundTo()
    return (failedStep == 0 || (backdoor && failedStep <= 5 && code == SP_ERR_TAG_MISMATCH))
           && (notSentToTag(code) || code == SP_ERR_BUSY);
}

} // namespace osc::magicclone

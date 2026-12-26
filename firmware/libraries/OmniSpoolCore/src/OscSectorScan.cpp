#include "OscSectorScan.h"

#if OSC_FEATURE_SECTOR_SCAN

#include "OscBytes.h"
#include "OscGate.h"
#include "OscProtocol.h"

namespace osc::sectorscan {

std::vector<Text> check(const taganalysis::Report &report)
{
    if (report.family == taganalysis::Family::None)
        return {taganalysis::noTagText()};
    if (report.family != taganalysis::Family::Classic)
        return {OSC_TR("writecheck", "The sector scan needs a MIFARE Classic tag.")};
    return {};
}

Question question()
{
    return {"sector-scan", Question::Kind::Question, OSC_TR("SectorScan", "Sector scan"),
            OSC_TR("SectorScan", "The scan tries keys on every sector and writes the first block of each sector back "
                                 "unchanged to see whether writing works."),
            OSC_TR("SectorScan", "Start scan"), {}};
}

Start start(const tagid::Identity &identity, const HmacSha256 &hmac)
{
    Start s;
    s.command = {{SP_KEY_CMD, jsonString(SP_CMD_SCAN)}, {SP_KEY_UID, jsonString(identity.uid)}};
    std::string keys;
    // Bambu keys A, sectors 0-15: 1K tags only
    if (identity.classicBlocks() == 64) {
        for (const Bytes &key : bambu::Dump::deriveKeysA(looseHex(identity.uid), hmac))
            keys += toHex(key);
    }
    if (!keys.empty()) {
        jsonInsert(&s.command, SP_KEY_KEYS, jsonString(keys));
        s.keysSent = true;
        s.log.push_back(
            OSC_TR("SectorScan", "Trying the Bambu keys derived from UID %1 first.").arg(identity.uid));
    }
    s.log.push_back(gate::keepTagHint());
    return s;
}

} // namespace osc::sectorscan

#endif // OSC_FEATURE_SECTOR_SCAN

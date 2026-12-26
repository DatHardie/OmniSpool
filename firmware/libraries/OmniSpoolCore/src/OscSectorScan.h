#ifndef OSC_SECTORSCAN_H
#define OSC_SECTORSCAN_H

#include "OscBambu.h"
#include "OscFeatures.h"
#include "OscJson.h"
#include "OscQuestion.h"
#include "OscTagAnalysis.h"
#include "OscText.h"

#include <vector>

#if OSC_FEATURE_SECTOR_SCAN

// Tries keys on every MIFARE Classic sector
namespace osc::sectorscan {

// Why the analysed tag cannot be scanned
std::vector<Text> check(const taganalysis::Report &report);
// Asked before it starts
Question question();

struct Start
{
    JsonObject command;
    bool keysSent = false; // Bambu keys go first
    std::vector<Text> log;
};
// It writes blocks back: only on this tag
Start start(const tagid::Identity &identity, const HmacSha256 &hmac);

} // namespace osc::sectorscan

#endif // OSC_FEATURE_SECTOR_SCAN

#endif // OSC_SECTORSCAN_H

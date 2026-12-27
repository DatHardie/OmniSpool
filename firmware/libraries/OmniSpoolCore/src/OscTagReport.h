#ifndef OSC_TAGREPORT_H
#define OSC_TAGREPORT_H

#include "OscFeatures.h"
#include "OscJson.h"
#include "OscTagAnalysis.h"
#include "OscTagReset.h"
#include "OscText.h"

#include <string>
#include <vector>

#if OSC_FEATURE_TAG_REPORT

// What a tag holds, as lines of text
namespace osc::tagreport {

// One labelled entry of the summary
struct Field
{
    Text label;
    std::vector<Text> lines;
};

std::vector<Field> summary(const taganalysis::Report &report);
// "Reset:" entry for describe()
Field resetField(const tagreset::Plan &plan);
// Summary, then the sectors; columns need the translation
std::vector<std::string> describe(const taganalysis::Report &report, const std::vector<Field> &extra,
                                  const Text::Translator &translate);
// "Modes:" entry for describe()
Field modesField(const tagid::Identity &identity);
std::vector<Text> tagInfoLines(const tagid::Identity &identity);
// sectors: the objects of a "scan" answer
std::vector<Text> scanLines(const std::string &uid, const std::string &type,
                            const std::vector<JsonObject> &sectors);
int scanWritable(const std::vector<JsonObject> &sectors);
std::vector<Text> ntagLines(const ntag::TagInfo &tag);
std::vector<Text> type5Lines(const taganalysis::Report &report);
// keys: key A per sector, as hex
std::vector<Text> bambuKeyLines(const std::string &uid, const std::vector<std::string> &keys);

} // namespace osc::tagreport

#endif // OSC_FEATURE_TAG_REPORT

#endif // OSC_TAGREPORT_H

#ifndef OSC_WRITECHECK_H
#define OSC_WRITECHECK_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscQuestion.h"
#include "OscTagAnalysis.h"
#include "OscTagIdentity.h"
#include "OscTagProtection.h"
#include "OscText.h"

#include <string>
#include <vector>

namespace osc::opt {
struct Request;
struct Spec;
} // namespace osc::opt

// May a mode write the analysed tag?
// Reasons against a mode; empty allows it
namespace osc::writecheck {

std::vector<Text> openSpool(const taganalysis::Report &report, const Bytes &ndefMessage,
                            TagProtection protection = TagProtection::Keep);
std::vector<Text> openSpoolUnprotect(const taganalysis::Report &report);
// The reason of openSpoolUnprotect for unprotected tags
Text noPassword(); // Meaning::NotProtected
// A password protects the tag; none tried fits
// NFC-V: true for every password, none is tried
bool passwordUnknown(const taganalysis::Report &report);
Text unknownPassword(); // Meaning::PasswordUnknown
// MIFARE Classic: open except for the directory
bool directoryPasswordUnknown(const taganalysis::Report &report);
// AUTHLIM: locks itself after too many wrong ones
bool countsPasswords(const taganalysis::Report &report);
// None removes a password; name may be empty
Question removesPassword(const std::string &name);
// Other data on the tag would be lost
Question overwrites(const char *id, taganalysis::Content content, const Text &detail);
std::vector<Text> bambuClone(const taganalysis::Report &report);
// Also allows to finish a stopped clone
std::vector<Text> bambuClone(const taganalysis::Report &report, const bambu::Dump &dump);
// Sectors such a clone lacks, else empty
std::vector<bool> cloneRest(const taganalysis::Report &report, const bambu::Dump &dump);
// Used Gen 2 too: the probe needs keys
tagid::ClonePath clonePath(const taganalysis::Report &report, Text *reason);
// Written with the transport key: reset it first
bool cloneNeedsReset(const taganalysis::Report &report);
// passwordSaved: as for tagreset::plan
std::vector<Text> reset(const taganalysis::Report &report, bool passwordSaved = false);
// One block of an NFC-V tag
std::vector<Text> type5Block(const taganalysis::Report &report, int block, const Bytes &data);
// ICODE SLIX2 without system information; else empty
Text protectionUntold(const taganalysis::Report &report);
#if OSC_FEATURE_BLOCK_WRITE
// As type5Block, for writes that send no password
std::vector<Text> type5BlockOpen(const taganalysis::Report &report, int block, const Bytes &data);
#endif
// OpenPrintTag data and protection
std::vector<Text> openPrintTag(const opt::Spec &spec, const taganalysis::Report &report, const opt::Request &request);
// Raw data without protection: OscTigerTagFlow.h
std::vector<Text> tigerTag(const taganalysis::Report &report);
std::vector<Text> openPrintTagUnprotect(const opt::Spec &spec, const taganalysis::Report &report);

} // namespace osc::writecheck

#endif // OSC_WRITECHECK_H

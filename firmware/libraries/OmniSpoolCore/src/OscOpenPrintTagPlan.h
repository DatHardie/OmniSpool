#ifndef OSC_OPENPRINTTAGPLAN_H
#define OSC_OPENPRINTTAGPLAN_H

#include "OscBytes.h"
#include "OscOpenPrintTag.h"
#include "OscTagAnalysis.h"
#include "OscTagProtection.h"
#include "OscText.h"

#include <optional>
#include <string>
#include <vector>

// OpenPrintTag data of an analysed tag
namespace osc::opt {

// NFC-V tags: use taganalysis::protectionOf
std::optional<TagProtection> type5Protection(const taganalysis::Report &report);

// The data of an analysed tag
struct Reading
{
    Record record;
    std::optional<Fields> data[3]; // by region, empty: not present
    Fields unknown[3];
    std::vector<std::string> invalid; // for Request::keepInvalid
    std::optional<TagProtection> protection;
    std::string code; // empty on success
    Text message;     // the error, else what was read
};
Reading read(const Spec &spec, const taganalysis::Report &report);

struct Request
{
    Fields main; // by field name, null removes
    Fields aux;
    Fields unknownMain; // hex key: hex value
    Fields unknownAux;
    bool clear = false; // new spool: empty main and aux
    TagProtection protection = TagProtection::Keep;
    bool unprotectOnly = false;
    std::string newInstanceUuid; // always set it: for a reused tag
    // Fields with invalid values on the read tag
    std::vector<std::string> keepInvalid; // main.<name>, aux.<name>
    std::string readUid;                  // applies only to this tag
    bool erase = false; // no data, no password; else unused
};

struct Plan
{
    std::vector<Text> blockers;
    std::vector<Text> warnings;
    bool initialize = false; // new layout
    bool overwrite = false;  // ask before replacing content
    bool keepsMain = false;  // overwrite: only other data is lost
    bool replace = false;    // ask before replacing OpenPrintTag data
    bool others = false;     // records in front of the data stay
    std::string othersUri;   // of the first one, may be empty
    Bytes image;             // tag data after writing
    std::vector<int> blocks; // to write, block 0 last
    Fields main;             // as written
    Fields aux;
    int auxBlock = -1;       // page pointer for protection
    bool wasProtected = false;
    bool needsPassword = false; // writes into a protected page
    bool unprotect = false;
    bool protect = false;
    bool lock = false;
    std::vector<int> lockBlocks;
    bool invalidateCc = false; // new layout over a valid CC
    bool resumesLock = false;  // only the lock is missing
};

// Errors of the data alone
std::vector<Text> inputErrors(const Spec &spec, const Request &request);
// Goes on with a lock that stopped
Plan plan(const Spec &spec, const taganalysis::Report &report, const Request &request);

} // namespace osc::opt

#endif // OSC_OPENPRINTTAGPLAN_H

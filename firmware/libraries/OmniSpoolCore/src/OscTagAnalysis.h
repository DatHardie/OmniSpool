#ifndef OSC_TAGANALYSIS_H
#define OSC_TAGANALYSIS_H

#include "OscBytes.h"
#include "OscJson.h"
#include "OscNtag.h"
#include "OscTagIdentity.h"
#include "OscTagKeys.h"
#include "OscTagProtection.h"
#include "OscText.h"
#include "OscTigerTag.h"
#include "OscType5.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace osc::bambu {
struct Dump;
}
namespace osc::mfc {
struct Mad;
}
namespace osc::opt {
struct Spec;
}

// What is on a tag: chip, keys, content
namespace osc::taganalysis {

enum class Family { None, Classic, Ntag, Type5, Other };

enum class SectorKind { Unread, Transport, Mad, Ndef, Bambu, Other };

struct Sector
{
    int index = 0;
    tagkeys::Key keyA; // empty: no known key opens it
    tagkeys::Key keyB; // empty: not known
    bool keyBReadable = false;
    Bytes access; // 3 bytes, empty if not read
    std::uint8_t gpb = 0;
    Bytes blocks; // as read, empty if not read
    SectorKind kind = SectorKind::Unread;

    bool opened() const { return !keyA.isEmpty(); }
    // C1C2C3 of the trailer, -1 unknown
    int trailerCondition() const;
};

enum class Content { Unknown, Empty, OpenSpool, Ndef, Bambu, Partial, OpenPrintTag, TigerTag };

struct Report
{
    tagid::Identity identity;
    Family family = Family::None;
    // MIFARE Classic
    std::vector<Sector> sectors;
    int block0Writable = -1; // -1 not checked
    // Magic Classic claiming another type in block 0
    Bytes wrongTypeBlock0; // read with "anytype"
    Bytes wrongTypeKey;
    bool wrongTypeKeyB = false;
    bool wrongType() const { return !wrongTypeBlock0.empty(); }
    // NTAG213/215/216
    ntag::TagInfo ntag;
    Bytes ntagPassword; // verified PWD+PACK, if needed
    std::vector<Bytes> ntagRefused; // saved ones the tag or a sector refused
    // Other Type 2: from page 0, as read
    Bytes type2;
    // NFC-V
    type5::Memory type5;
    // Content found
    Content content = Content::Unknown;
    Text contentDetail;
    // Only with content TigerTag
    tiger::Data tiger;
    tiger::Signature tigerSignature = tiger::Signature::None;
};

SectorKind classify(const Sector &sector);
// Sets kinds and content from the raw data
// Without spec: no details of OpenPrintTag data
void evaluate(Report *report, const JsonParser &parseJson, const opt::Spec *spec);
// MIFARE Classic directory; ok false: none, or damaged
mfc::Mad directoryOf(const Report &report);
// NDEF message as read; found: false if none
Bytes ndefMessage(const Report &report, bool *found);
// All sectors of a Bambu tag, else invalid
bambu::Dump bambuDump(const Report &report);
// TigerTag data area, empty if not read
Bytes tigerArea(const Report &report);
// Password, Lock or None; empty: unknown
std::optional<TagProtection> protectionOf(const Report &report);
// NXP data sheet Rev. 3.2, 8.5.6 Tables 5-7
Bytes ntagDeliveryData(const std::string &type, int bytes);
Text contentName(Content content);
// e.g. "0–3, 5"
std::string sectorList(const std::vector<int> &sectors);
// "Sector 3: ..." or "Sectors 3–5: ..."
Text sectorText(const std::vector<int> &sectors, const Text &reason);
// "mfcwprobe": 1 writable, 0 not, -1 untold
int probeAnswer(const Reply &reply);
// Reasons several checks give
Text noTagText();
Text lockedForGoodText();
Text notReadText();      // NTAG
Text memoryUnreadText(); // NFC-V
// For sectorText()
Text noKeyFitsText();
Text accessUnreadText();
Text keyBNeededText();

// Sectors grouped by reason, numbers sorted
class SectorReasons
{
public:
    void add(int sector, const Text &reason);
    bool empty() const { return m_groups.empty(); }
    std::vector<Text> list() const;

private:
    struct Group
    {
        std::string key; // rendered reason
        Text reason;
        std::vector<int> sectors;
    };
    std::vector<Group> m_groups;
};

} // namespace osc::taganalysis

#endif // OSC_TAGANALYSIS_H

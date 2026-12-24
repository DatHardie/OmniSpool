#include "OscGate.h"

#include "OscTagIdentity.h"

#include <algorithm>

namespace osc::gate {

namespace {

// A reset does not change the kind of tag
bool fitsAfterReset(const std::string &mode, const taganalysis::Report &report)
{
    tagid::Identity identity = report.identity;
    if (report.wrongType())
        identity.type = "MIFARE_1K"; // the reset repairs it
    if (mode == "Bambu Lab") // clone target
        return identity.classicBlocks() == 64 && identity.uidBytes() == 4;
    for (const tagid::ModeFit &fit : tagid::modes(identity)) {
        if (tagid::modeName(fit.mode).render() == mode)
            return fit.possible;
    }
    return true; // no rule for this mode
}

// Still refused after a reset
bool stays(const Text &reason)
{
    return reason.meaning() == Text::Meaning::Stays || reason.meaning() == Text::Meaning::NotProtected;
}

} // namespace

Text checking(const std::string &mode)
{
    //: %1 = mode, e.g. OpenSpool
    const Text text = OSC_TR("WriteGate", "%1: checking the tag ... (place it on the reader)")
                          .arg(mode);
    return text;
}

Verdict failed(const std::string &mode, const std::string &error, const std::string &code)
{
    Verdict v;
    v.code = code;
    //: %1 = mode, %2 = reason
    v.message = OSC_TR("WriteGate", "%1: nothing written. %2").arg(mode).arg(error);
    return v;
}

Verdict decide(const std::string &mode, const taganalysis::Report &report, const std::vector<Text> &reasons)
{
    Verdict v;
    if (!reasons.empty()) {
        v.code = Refused;
        //: %1 = mode, %2 = reasons
        v.message = OSC_TR("WriteGate", "%1: nothing written. %2").arg(mode).arg(joined(reasons));
        // NFC-V: helps rarely, the reason says so
        if (report.family != taganalysis::Family::Type5 && fitsAfterReset(mode, report)
            && std::none_of(reasons.begin(), reasons.end(), stays))
            v.reset = tagreset::plan(report);
        return v;
    }
    v.cleared = true;
    v.warning = tagid::originWarning(report.identity);
    return v;
}

bool isCheckedTag(const tagid::Identity &checked, const std::string &uid)
{
    return !uid.empty() && uid == checked.uid;
}

Text tagChanged()
{
    return OSC_TR("WriteGate", "The tag changed after the check; nothing written.");
}

Text keepTagHint(bool sectors)
{
    if (!sectors)
        return OSC_TR("WriteGate", "Keep the tag on the reader until writing is done.");
    return OSC_TR("WriteGate", "Keep the tag on the reader until writing is done. Removed too early, it can "
                               "become unusable for good.");
}

} // namespace osc::gate

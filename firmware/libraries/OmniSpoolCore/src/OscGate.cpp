#include "OscGate.h"

#include "OscTagIdentity.h"

namespace osc::gate {

Text checking(const std::string &mode)
{
    //: %1 = mode, e.g. OpenSpool
    const Text text = OSC_TR("WriteGate", "%1: checking the tag before writing ... (place the tag on the reader)")
                          .arg(mode);
    return text;
}

Verdict failed(const std::string &mode, const std::string &error, const std::string &code)
{
    Verdict v;
    v.code = code;
    //: %1 = mode, %2 = reason
    v.message = OSC_TR("WriteGate", "%1: tag check failed, nothing written: %2").arg(mode).arg(error);
    return v;
}

Verdict decide(const std::string &mode, const taganalysis::Report &report, const std::vector<std::string> &reasons)
{
    Verdict v;
    if (!reasons.empty()) {
        std::string all;
        for (const std::string &reason : reasons)
            all += (&reason == &reasons.front() ? "" : " ") + reason;
        v.code = Refused;
        //: %1 = mode, %2 = reasons
        v.message = OSC_TR("WriteGate", "%1 cannot write this tag, nothing written: %2").arg(mode).arg(all);
        v.reset = tagreset::plan(report);
        return v;
    }
    v.cleared = true;
    //: %1 = UID, %2 = chip, %3 = content
    v.message = OSC_TR("WriteGate", "Tag %1 checked (%2, content %3).")
                    .arg(report.identity.uid)
                    .arg(report.identity.chipName())
                    .arg(taganalysis::contentName(report.content));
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

Text keepTagHint()
{
    return OSC_TR("WriteGate", "Keep the tag on the reader until writing is done; removing it while a sector "
                               "is written can make that sector unusable for good.");
}

} // namespace osc::gate

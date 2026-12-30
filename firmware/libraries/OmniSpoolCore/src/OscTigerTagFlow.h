#ifndef OSC_TIGERTAGFLOW_H
#define OSC_TIGERTAGFLOW_H

#include "OscFeatures.h"
#include "OscFlow.h"
#include "OscReply.h"
#include "OscTagAnalysis.h"
#include "OscTagIdentity.h"
#include "OscTigerTag.h"

#include <string>
#include <vector>

// Writing a TigerTag onto an NTAG21x
namespace osc::tigertag {

// Values no reader understands; empty: fine
std::vector<Text> inputErrors(const tiger::Data &data);
// Before any write onto a certified tag
Question losesSignature();
#if OSC_FEATURE_READ_FLOWS
// Why the analysed tag gives no TigerTag
struct Reading
{
    std::string code; // empty: it is one
    Text message;
};
Reading read(const taganalysis::Report &report);
#endif

class WriteFlow
{
public:
    struct Result
    {
        tagid::Identity identity;
        bool signatureLost = false; // of a certified tag
    };

    // false: *error says what is wrong
    // keepsPair: the same filament keeps time and number
    bool start(tiger::Data data, Text *error, bool keepsPair = false);
    // Reasons against this tag; empty: cleared() may follow
    std::vector<Text> check(const taganalysis::Report &report);
    FlowNext refused(const std::string &code, const Text &message);
    FlowNext cleared();
    FlowNext answered(bool yes);
    FlowNext reply(const Reply &reply);
    FlowNext noAnswer();
    FlowNext notSent();

    const Result &result() const { return m_result; }
    const tiger::Data &data() const { return m_data; } // as written

private:
    enum class State { Idle, Checking, Checked, Asking, Writing };

    FlowNext write();
    FlowNext fail(const std::string &code, const Text &message);

    State m_state = State::Idle;
    tiger::Data m_data;
    tiger::Data m_given;
    bool m_keepsPair = false;
    taganalysis::Report m_report;
    Result m_result;
};

} // namespace osc::tigertag

#endif // OSC_TIGERTAGFLOW_H

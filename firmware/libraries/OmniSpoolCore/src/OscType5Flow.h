#ifndef OSC_TYPE5FLOW_H
#define OSC_TYPE5FLOW_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscFlow.h"
#include "OscReply.h"
#include "OscTagAnalysis.h"
#include "OscTagIdentity.h"
#include "OscText.h"

#include <string>
#include <vector>

#if OSC_FEATURE_BLOCK_WRITE

namespace osc::type5 {

// Writes one NFC-V block, reads it back
class WriteFlow
{
public:
    // Then the write gate
    void start(int block, Bytes data);
    // Reasons against it, for the write gate
    std::vector<Text> check(const taganalysis::Report &report);
    // The gate refused, or the analysis failed
    FlowNext refused(const std::string &code, const Text &message);
    // The gate cleared the tag
    FlowNext cleared();
    FlowNext answered(bool yes);
    FlowNext reply(const Reply &reply);
    // The command could not be sent
    FlowNext notSent();
    // Timeout, or the connection closed
    FlowNext noAnswer();

    const tagid::Identity &identity() const { return m_identity; }
    // The block as found
    const Bytes &before() const { return m_before; }

private:
    enum class State { Idle, Checking, Checked, Asking, Write, Verify };

    FlowNext send(State state, const Text &description, const Bytes &data);
    FlowNext onWritten(const Reply &reply, bool answer);
    FlowNext onReadBack(const Reply &reply, bool answer);
    FlowNext end(FlowNext::Kind kind, const std::string &code, const Text &message);

    State m_state = State::Idle;
    int m_block = 0;
    Bytes m_data;
    tagid::Identity m_checked; // the tag the gate saw
    Bytes m_found;
    tagid::Identity m_identity;
    Bytes m_before;
};

} // namespace osc::type5

#endif // OSC_FEATURE_BLOCK_WRITE

#endif // OSC_TYPE5FLOW_H

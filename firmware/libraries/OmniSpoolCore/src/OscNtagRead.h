#ifndef OSC_NTAGREAD_H
#define OSC_NTAGREAD_H

#include "OscFeatures.h"
#include "OscFlow.h"
#include "OscNtag.h"
#include "OscReply.h"
#include "OscTagIdentity.h"

#if OSC_FEATURE_TAG_REPORT

namespace osc::ntag {

// Reads one NTAG by its UID, never writes
class ReadFlow
{
public:
    FlowNext start();
    FlowNext reply(const Reply &reply);
    // The command could not be sent
    FlowNext notSent();
    // Timeout, or the connection closed
    FlowNext noAnswer();

    const tagid::Identity &identity() const { return m_identity; }
    // Valid after success
    const TagInfo &tag() const { return m_tag; }

private:
    enum class State { Idle, Select, Read };
    FlowNext send(State state, JsonObject command);
    FlowNext otherTag();
    // shown: the reader's text is logged already
    FlowNext fail(const std::string &code, const Text &error, bool shown);

    tagid::Identity m_identity;
    TagInfo m_tag;
    State m_state = State::Idle;
};

} // namespace osc::ntag

#endif // OSC_FEATURE_TAG_REPORT

#endif // OSC_NTAGREAD_H

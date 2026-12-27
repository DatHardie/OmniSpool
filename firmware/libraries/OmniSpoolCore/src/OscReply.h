#ifndef OSC_REPLY_H
#define OSC_REPLY_H

#include "OscJson.h"
#include "OscText.h"

#include <string>
#include <vector>

namespace osc {

// Reader reply: flat members, lists beside them
struct Reply
{
    JsonObject message;
    std::vector<JsonObject> tags; // objects in "tags" (i15inv)
    bool hasMagic = false;
    std::vector<std::string> magic; // strings in "magic" (select)
    std::vector<std::string> blocks; // "blocks" (bamburead)

    bool isOk() const; // status "ok"
#if OSC_FEATURE_READ_FLOWS || OSC_FEATURE_TAG_REPORT
    bool isError() const; // status "error"
#endif
    std::string code() const;
};

// Failures no reader reports
namespace code {
inline constexpr char NoAnswer[] = "no_answer";
inline constexpr char Declined[] = "declined";
inline constexpr char Failed[] = "failed";
} // namespace code

// None, several or another: no command sent
bool notSentToTag(const std::string &code);
// Writing failed, or only its answer
bool maybeWritten(const std::string &code);
#if OSC_FEATURE_PC_EXTRAS
// Reader command after which the tag may differ
bool changesTag(const JsonObject &command);
#endif
// Tag codes, for flows that show them
std::vector<std::string> tagErrors();

// Common codes translated, else the reader's text
Text errorText(const JsonObject &message);
// The same where its text adds nothing
Text shownError(const JsonObject &message);
// No reply within the time limit
Text noAnswerText();
// The command could not be sent
Text notAcceptedText();
// Answered with No before the first write
Text cancelledText();

} // namespace osc

#endif // OSC_REPLY_H

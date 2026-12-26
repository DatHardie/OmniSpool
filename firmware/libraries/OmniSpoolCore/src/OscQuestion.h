#ifndef OSC_QUESTION_H
#define OSC_QUESTION_H

#include "OscText.h"

#include <string>

namespace osc {

// Question before a risky step, default no
struct Question
{
    enum class Kind { Question, Warning };
    std::string id; // stable name, e.g. for --confirm
    Kind kind = Kind::Question;
    Text title;
    Text text;
    Text acceptText; // empty: Yes and No
    Text checkText;  // must be ticked before accepting
};

// Cannot be undone: a yes is not enough
inline bool isFinal(const std::string &questionId)
{
    for (const char *id : {"lock-permanent", "magic-fuid", "magic-ufuid", "reset-unrecoverable", "ntag-cc",
                           "tigertag-signed"}) {
        if (questionId == id)
            return true;
    }
    return false;
}

// An NTAG gets its one-time format
inline Text formatsForGood()
{
    return OSC_TR("OsdMode", "This tag is not formatted yet. Writing formats it; this cannot be undone.");
}

inline Question asksFormat(const Text &text)
{
    return {"ntag-cc", Question::Kind::Warning, OSC_TR("OsdMode", "Format tag"), text,
            OSC_TR("OpenSpoolTab", "Write tag"), OSC_TR("OsdMode", "I know that this cannot be undone.")};
}

// Button and tick before a permanent lock
inline void asksLock(Question *question)
{
    question->acceptText = OSC_TR("OsdMode", "Write and lock");
    question->checkText = OSC_TR("OsdMode", "I know that this tag can never be changed again.");
}

} // namespace osc

#endif // OSC_QUESTION_H

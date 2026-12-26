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

// Cannot be undone: a plain yes is not enough
inline bool isFinal(const std::string &questionId)
{
    for (const char *id : {"lock-permanent", "magic-fuid", "magic-ufuid", "reset-unrecoverable", "ntag-cc",
                           "tigertag-signed"}) {
        if (questionId == id)
            return true;
    }
    return false;
}

} // namespace osc

#endif // OSC_QUESTION_H

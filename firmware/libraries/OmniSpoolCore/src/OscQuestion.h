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

} // namespace osc

#endif // OSC_QUESTION_H

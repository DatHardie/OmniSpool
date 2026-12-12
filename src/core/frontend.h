#ifndef FRONTEND_H
#define FRONTEND_H

#include <QString>

#include <functional>

// What flows need from a GUI or CLI

// Question before a risky step, default no
struct Question
{
    enum class Kind { Question, Warning };
    QString id; // stable name, e.g. for --confirm
    Kind kind = Kind::Question;
    QString title;
    QString text;
    QString acceptText; // empty: Yes and No
    QString checkText;  // must be ticked before accepting
};

class Asker
{
public:
    virtual ~Asker() = default;
    // answer(true) only after an explicit yes
    virtual void ask(const Question &question, std::function<void(bool)> answer) = 0;
};

// Next step suggested after a failure
struct Hint
{
    enum class Kind { Reset, Analyse };
    Kind kind = Kind::Analyse;
    QString uid; // tag for Reset
};

#endif // FRONTEND_H

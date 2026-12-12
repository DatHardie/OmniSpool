#ifndef DIALOGASKER_H
#define DIALOGASKER_H

#include "core/frontend.h"

#include <QPointer>
#include <QWidget>

// Asks with a modal message box
class DialogAsker : public Asker
{
public:
    explicit DialogAsker(QWidget *parent)
        : m_parent(parent)
    {
    }
    void ask(const Question &question, std::function<void(bool)> answer) override;

private:
    QPointer<QWidget> m_parent;
};

#endif // DIALOGASKER_H

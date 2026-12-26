#include "dialogasker.h"

#include "uihelpers.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QMessageBox>
#include <QPushButton>

void DialogAsker::ask(const Question &question, std::function<void(bool)> answer)
{
    const QMessageBox::Icon icon = question.kind == Question::Kind::Warning ? QMessageBox::Warning
                                                                           : QMessageBox::Question;
    bool yes = false;
    if (question.acceptText.isEmpty()) {
        QMessageBox box(icon, question.title, ui::breakable(question.text), QMessageBox::Yes | QMessageBox::No,
                        m_parent);
        box.setDefaultButton(QMessageBox::No);
        yes = box.exec() == QMessageBox::Yes;
    } else {
        QMessageBox box(icon, question.title, ui::breakable(question.text), QMessageBox::Cancel, m_parent);
        QPushButton *accept = box.addButton(question.acceptText, QMessageBox::AcceptRole);
        box.setDefaultButton(QMessageBox::Cancel);
        if (!question.checkText.isEmpty()) {
            auto *check = new QCheckBox(question.checkText, &box);
            box.setCheckBox(check);
            const auto offer = [accept](bool on) {
                accept->setEnabled(on);
                accept->setToolTip(on ? QString()
                                      : QCoreApplication::translate("DialogAsker", "Tick the box above first."));
            };
            offer(false);
            QObject::connect(check, &QCheckBox::toggled, accept, offer);
        }
        box.exec();
        yes = box.clickedButton() == accept;
    }
    answer(yes);
}

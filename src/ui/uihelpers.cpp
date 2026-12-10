#include "uihelpers.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardItemModel>

namespace ui {

QString plannedText(const QString &text)
{
    //: Suffix for features that are not implemented yet
    return QCoreApplication::translate("Planned", "%1 (planned)").arg(text);
}

QPushButton *plannedButton(const QString &text, QWidget *parent)
{
    auto *button = new QPushButton(plannedText(text), parent);
    button->setEnabled(false);
    button->setToolTip(QCoreApplication::translate("Planned", "Not implemented yet."));
    return button;
}

void addComboItem(QComboBox *combo, const QString &text, const QVariant &data, bool enabled)
{
    combo->addItem(enabled ? text : plannedText(text), data);
    if (enabled)
        return;
    auto *model = qobject_cast<QStandardItemModel *>(combo->model());
    if (model)
        model->item(combo->count() - 1)->setEnabled(false);
}

QPlainTextEdit *outputView(QWidget *parent)
{
    auto *view = new QPlainTextEdit(parent);
    view->setReadOnly(true);
    view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    return view;
}

QString resetHint()
{
    return QCoreApplication::translate("Hints", "Hint: Diagnostics → Tools → Reset tag shows what "
                                                "is on the tag and resets it where possible.");
}

QString analysisHint()
{
    return QCoreApplication::translate("Hints", "Hint: Diagnostics → Tag analysis → Analyse tag "
                                                "shows what is on the tag.");
}

} // namespace ui

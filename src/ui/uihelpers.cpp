#include "uihelpers.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardItemModel>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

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

namespace {

LogLink linked(const QString &pattern, const QString &link, const QUrl &href)
{
    LogLink l;
    l.text = pattern.arg(link);
    l.start = pattern.indexOf(u"%1");
    l.length = l.start < 0 ? 0 : link.size();
    l.href = href.toString();
    return l;
}

QUrl target(const char16_t *action)
{
    QUrl url;
    url.setScheme(QString::fromUtf16(LinkScheme));
    url.setPath(QString::fromUtf16(action));
    return url;
}

} // namespace

LogLink resetHint(const QString &uid)
{
    QUrl url = target(LinkReset);
    if (!uid.isEmpty())
        url.setQuery(QUrlQuery{{u"uid"_s, uid}});
    //: %1 = link to the reset
    return linked(QCoreApplication::translate("Hints", "Hint: %1 shows what is on the tag and resets "
                                                       "it where possible."),
                  QCoreApplication::translate("Hints", "Diagnostics → Tools → Reset tag"), url);
}

LogLink analysisHint()
{
    //: %1 = link to the analysis
    return linked(QCoreApplication::translate("Hints", "Hint: %1 shows what is on the tag."),
                  QCoreApplication::translate("Hints", "Diagnostics → Tag analysis → Analyse tag"),
                  target(LinkAnalyse));
}

} // namespace ui

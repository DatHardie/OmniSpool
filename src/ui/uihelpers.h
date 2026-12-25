#ifndef UIHELPERS_H
#define UIHELPERS_H

#include "core/frontend.h"

#include <QString>
#include <QVariant>

#include <functional>

class QComboBox;
class QObject;
class QPlainTextEdit;
class ReaderConnection;
class QPushButton;
class QWidget;

// Shared parts of the user interface
namespace ui {

// Log line with one clickable part
struct LogLink
{
    QString text;
    qsizetype start = -1; // -1: no link
    qsizetype length = 0;
    QString href;
};

// Targets of log links
inline constexpr char16_t LinkScheme[] = u"omnispool";
inline constexpr char16_t LinkReset[] = u"reset";
inline constexpr char16_t LinkAnalyse[] = u"analyse";

QString plannedText(const QString &text);
void addComboItem(QComboBox *combo, const QString &text, const QVariant &data, bool enabled);
// A text set by the program shows its start
void showStart(QComboBox *editable);
QPlainTextEdit *outputView(QWidget *parent);
// Log after every tag that cannot be written
LogLink resetHint(const QString &uid);
// Log after a tag that cannot be read or reset
LogLink analysisHint();
// Log line for a hint of a flow
LogLink linkFor(const Hint &hint);
// Runs now, or after mouse release and dialogs
void whenInputFree(QObject *context, std::function<void()> run);
// Connected and no action running
bool readerFree(const ReaderConnection *connection);
// Enabled only while readerFree()
void needsReader(QWidget *widget, ReaderConnection *connection);

} // namespace ui

#endif // UIHELPERS_H

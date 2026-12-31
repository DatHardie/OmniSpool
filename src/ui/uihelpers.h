#ifndef UIHELPERS_H
#define UIHELPERS_H

#include "core/frontend.h"

#include <QColor>
#include <QString>
#include <QStringList>

#include <functional>

class QComboBox;
class QDate;
class QDialog;
class QHBoxLayout;
class QLineEdit;
class QObject;
class QPlainTextEdit;
class ReaderConnection;
class QPushButton;
class QScrollArea;
class QToolButton;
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

// For long entries, whole only in the list
QComboBox *cutCombo(QWidget *parent);
// Its data: the entry without a note
inline constexpr int NameRole = Qt::UserRole + 1;
// As high as its content; scrolls if needed
QScrollArea *scrollArea(QWidget *content);
// Fields without focus leave the wheel alone
void scrollWithWheel(QWidget *content);
// Text set by the program shows its start
void showStart(QComboBox *editable);
// Width that shows every one in full
int entryWidth(const QComboBox *combo, const QStringList &entries);
// Text of a dialog: long words can wrap
QString breakable(QString text);
// Short, but with the whole year
QString dateText(const QDate &date);
// Room for texts that wrap, as they change
void fitHeight(QDialog *dialog);
// "from – to", both equally wide
QHBoxLayout *rangeRow(QWidget *from, QWidget *to);
// Shows the code of edit, opens a dialog
// alpha: the code may have 8 digits
QToolButton *colorButton(QLineEdit *edit, bool alpha = false);
// Color of a typed code; invalid if incomplete
QColor codeColor(const QString &code);
QPlainTextEdit *outputView(QWidget *parent);
// Log after every tag that cannot be written
LogLink resetHint(const QString &uid);
// Log after an unreadable or unresettable tag
LogLink analysisHint();
// Log line for a hint of a flow
LogLink linkFor(const Hint &hint);
// Runs now, or after mouse release and dialogs
void whenInputFree(QObject *context, std::function<void()> run);
// Connected and no action running
bool readerFree(const ReaderConnection *connection);
// Enabled only while readerFree() and ready()
// Disabled: the tooltip tells why; missing: not ready()
// Returned: to call when ready() changes
std::function<void()> needsReader(QWidget *widget, ReaderConnection *connection, std::function<bool()> ready = {},
                                  const QString &missing = {});

} // namespace ui

#endif // UIHELPERS_H

#ifndef UIHELPERS_H
#define UIHELPERS_H

#include <QString>
#include <QVariant>

class QComboBox;
class QPlainTextEdit;
class QPushButton;
class QWidget;

// Gemeinsame Bausteine der Oberflaeche
namespace ui {

QString plannedText(const QString &text);
QPushButton *plannedButton(const QString &text, QWidget *parent);
void addComboItem(QComboBox *combo, const QString &text, const QVariant &data, bool enabled);
QPlainTextEdit *outputView(QWidget *parent);
// Log after every tag that cannot be written
QString resetHint();
// Log after a tag that cannot be read
QString analysisHint();

} // namespace ui

#endif // UIHELPERS_H

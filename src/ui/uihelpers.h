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

} // namespace ui

#endif // UIHELPERS_H

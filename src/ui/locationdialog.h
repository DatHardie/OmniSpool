#ifndef LOCATIONDIALOG_H
#define LOCATIONDIALOG_H

#include "core/spoolmanclient.h"

#include <QDialog>

class QComboBox;

// Where a spool is kept
class LocationDialog : public QDialog
{
    Q_OBJECT

public:
    LocationDialog(const SpoolmanSpool &spool, const QStringList &places, QWidget *parent);

    QString location() const; // empty: none

private:
    QComboBox *m_place;
};

#endif // LOCATIONDIALOG_H

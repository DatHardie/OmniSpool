#ifndef WEIGHDIALOG_H
#define WEIGHDIALOG_H

#include "core/spoolmanclient.h"

#include <QDialog>

class QDoubleSpinBox;
class QLabel;
class QPushButton;

// Weighs what is left on a spool
class WeighDialog : public QDialog
{
    Q_OBJECT

public:
    WeighDialog(const SpoolmanSpool &spool, QWidget *parent);

    // In g, once accepted
    double scale() const;
    double emptySpool() const;

private:
    void updateLeft();

    SpoolmanSpool m_spool;
    double m_shownEmpty = 0; // as m_empty rounds it
    QDoubleSpinBox *m_scale;
    QDoubleSpinBox *m_empty;
    QLabel *m_left;
    QLabel *m_note; // beside it
    QPushButton *m_save;
};

#endif // WEIGHDIALOG_H

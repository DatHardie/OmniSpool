#ifndef NEWSPOOLDIALOG_H
#define NEWSPOOLDIALOG_H

#include "core/spoolmanlink.h"

#include <QDialog>

#include <vector>

class QButtonGroup;
class QLabel;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QVBoxLayout;

// Brings the spool of a tag into Spoolman
class NewSpoolDialog : public QDialog
{
    Q_OBJECT

public:
    NewSpoolDialog(const osc::spoolman::Offer &offer, QWidget *parent);

    // The same object for every try
    osc::spoolman::Offer &offer() { return m_offer; }
    const osc::spoolman::Choice &choice() const; // once one is marked
    int weight() const; // g, 0: unknown

    // Locked until end()
    void begin();
    // Closes it, or tells why and tries again
    void end(const SpoolmanLink::Result &result, int spoolId);
    // Something is saved, or maybe
    bool isChanged() const { return m_changed; }
    int spoolId() const { return m_spoolId; }

    void reject() override; // not while it saves

signals:
    void createWanted();

private:
    void showChoices(std::vector<osc::spoolman::Choice> choices, int chosen);
    void showStart();
    void updateState();
    void chooseOther();
    void takeFilament(int id);

    osc::spoolman::Offer m_offer;
    std::vector<osc::spoolman::Choice> m_choices; // the rows
    QWidget *m_rows;
    QVBoxLayout *m_rowsLayout;
    QScrollArea *m_area; // around them
    QButtonGroup *m_group;
    QSpinBox *m_weight;
    int m_start = 0; // weight as proposed
    QLabel *m_note;
    QPushButton *m_create;
    QPushButton *m_cancel;
    QPushButton *m_close; // instead, after a failure
    bool m_saving = false;
    bool m_failed = false;
    QString m_failure;
    bool m_changed = false;
    int m_spoolId = 0;
};

#endif // NEWSPOOLDIALOG_H

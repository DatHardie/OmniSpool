#ifndef DATABASEROW_H
#define DATABASEROW_H

#include <QWidget>

class QLabel;

// Date of a tab's database, opens the dialog
class DatabaseRow : public QWidget
{
    Q_OBJECT

public:
    // name: start of the object names
    DatabaseRow(const QString &name, QWidget *parent);

    // Empty date: not there
    void showDate(const QString &date);

signals:
    void opened();

private:
    QLabel *m_info;
};

#endif // DATABASEROW_H

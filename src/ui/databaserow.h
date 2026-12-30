#ifndef DATABASEROW_H
#define DATABASEROW_H

#include "widgets.h"

// Shown while a tag type has no database
class DatabaseRow : public ui::Card
{
    Q_OBJECT

public:
    // name: start of the object names
    DatabaseRow(const QString &name, QWidget *parent);

    // Empty date: not there
    void showDate(const QString &date);

signals:
    void wanted(); // load it now
};

#endif // DATABASEROW_H

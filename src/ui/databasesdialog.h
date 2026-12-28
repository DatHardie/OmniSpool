#ifndef DATABASESDIALOG_H
#define DATABASESDIALOG_H

#include <OscDatabase.h>

#include <QDialog>
#include <QMap>

class DatabaseSender;
class DatabaseTransfer;
class DatabaseUpdate;
class Databases;
class QLabel;
class QProgressBar;
class QPushButton;
class ReaderConnection;

// Loads all databases, sends them to a display
class DatabasesDialog : public QDialog
{
    Q_OBJECT

public:
    DatabasesDialog(Databases *databases, ReaderConnection *connection, QWidget *parent = nullptr);

    void reject() override; // stops what runs

signals:
    void logMessage(const QString &text);

private:
    void watch(DatabaseTransfer *transfer);
    void onFinished(const DatabaseTransfer *transfer);
    void showDates();
    void say(const QString &text);
    void updateControls();
    DatabaseTransfer *running() const; // nullptr: none

    Databases *m_databases;
    ReaderConnection *m_connection;
    DatabaseUpdate *m_update;
    DatabaseSender *m_sender;
    QMap<osc::database::Kind, QLabel *> m_dates;
    QPushButton *m_load;
    QPushButton *m_send;
    QProgressBar *m_bar;
    QLabel *m_status;
    QPushButton *m_cancel;
};

#endif // DATABASESDIALOG_H

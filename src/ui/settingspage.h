#ifndef SETTINGSPAGE_H
#define SETTINGSPAGE_H

#include "core/releasecheck.h"
#include "dialogasker.h"

#include <OscDatabase.h>

#include <QList>
#include <QMap>
#include <QWidget>

#include <functional>

class DatabaseSender;
class DatabaseTransfer;
class DatabaseUpdate;
class Databases;
class PasswordStore;
class PasswordTransfer;
class QComboBox;
class QLabel;
class QPushButton;
class QVBoxLayout;
class ReaderConnection;
class SpoolmanTab;

namespace ui {
class Card;
class ElidedLabel;
}

// Used tags, databases, the program, tag passwords
class SettingsPage : public QWidget
{
    Q_OBJECT

public:
    using Kind = osc::database::Kind;

    // spoolman: has the server and its buttons
    SettingsPage(Databases *databases, ReaderConnection *connection, PasswordStore *passwords, SpoolmanTab *spoolman,
                 QWidget *parent = nullptr);

    // From the web; waits for a running one
    void loadDatabases(const QList<Kind> &kinds);

signals:
    void logMessage(const QString &text);
    void finished(bool ok);
    void usedChanged(const QString &id, bool used); // usedtags::id()
    // Empty text: over; total 0: not known
    void stepDone(const QString &text); // of a task
    void task(const QString &text, int done, int total, bool web);
    // Empty: nothing runs
    void cancelOffered(const std::function<void()> &cancel, bool web);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void buildTags(QVBoxLayout *column);
    void buildDisplay(QVBoxLayout *column);
    void buildProgram(QVBoxLayout *column);
    void buildPasswords(QVBoxLayout *column);
    void addTag(QVBoxLayout *column, const QString &id, const QString &name, QLabel *note);
    void onUsed(const QString &id, bool used);
    void watch(DatabaseTransfer *transfer);
    void onFinished(const DatabaseTransfer *transfer);
    bool isRunning() const;
    void showDates();
    void showPasswords();
    void updateControls();
    void checkVersion();
    void onVersion(ReleaseCheck::Outcome outcome, const QString &message);
    void exportPasswords();
    void importPasswords();
    void sendPasswords();
    void deletePassword(const QString &name);

    Databases *m_databases;
    ReaderConnection *m_connection;
    PasswordStore *m_passwords;
    SpoolmanTab *m_spoolman;
    DatabaseUpdate *m_update;
    DatabaseSender *m_sender;
    PasswordTransfer *m_passwordTransfer;
    ReleaseCheck *m_release;
    QList<Kind> m_waiting; // to load after this one
    QMap<Kind, QLabel *> m_dates;
    QPushButton *m_load;
    QPushButton *m_send;
    ui::ElidedLabel *m_server;
    ui::Card *m_serverCard;
    QPushButton *m_version;
    bool m_pageOffered = false; // m_version opens it
    QVBoxLayout *m_passwordRows;
    QPushButton *m_export;
    QPushButton *m_sendPasswords;
    DialogAsker m_asker{this};
};

#endif // SETTINGSPAGE_H

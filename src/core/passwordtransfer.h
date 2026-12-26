#ifndef PASSWORDTRANSFER_H
#define PASSWORDTRANSFER_H

#include "frontend.h"

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

class PasswordStore;
class ReaderAction;
class ReaderConnection;
class ReaderInfo;

// Saved tag passwords to the display device (pwdsave)
// Asked there; the reader gets them unencrypted
class PasswordTransfer : public QObject
{
    Q_OBJECT

public:
    static QString nothingToSendText();
    static QString savedText(int added, int renamed);
    // Who can read what is sent
    static QString warningText();
    // Question password-send for count passwords
    static Question question(int count);
    // What to do after start()
    static QString confirmText();
    // The same as step of the process
    static QString confirmStep();
    static constexpr int AskMs = 60000;  // for the tap on the screen
    static constexpr int SaveMs = 15000; // after it
    // Codes failure() tells, not the connection
    static QStringList quietErrors();
    struct Failure
    {
        QString code; // empty: saved
        QString message;
        bool logged = false; // the connection logged why
    };
    // From the reply of the device
    static Failure failure(const ReaderConnection &connection, const QJsonObject &reply);

    struct Result
    {
        QString code; // empty: saved
        QString message;
        bool logged = false; // the connection logged why
        int count = 0; // passwords sent
        int added = 0;
        int renamed = 0;
    };

    PasswordTransfer(ReaderConnection *connection, PasswordStore *store, QObject *parent = nullptr);
    static bool isSupported(const ReaderInfo &info);
    static QString notSupportedMessage();
    // false: nothing sent, error says why
    bool start(const QStringList &names, QString *error);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void finished(bool ok);

private:
    void sendNext();
    void onReply(const QJsonObject &reply);
    void finish(const QString &code, const QString &message, bool logged = false);

    ReaderConnection *m_connection;
    PasswordStore *m_store;
    ReaderAction *m_action;
    QList<QJsonObject> m_lines;
    qsizetype m_next = 0;
    int m_process = 0;
    bool m_running = false;
    bool m_collecting = false; // from the password store
    int m_run = 0;
    Result m_result;
};

#endif // PASSWORDTRANSFER_H

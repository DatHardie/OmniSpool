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

    struct Result
    {
        QString code; // empty: saved
        QString message;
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
    void finish(const QString &code, const QString &message);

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

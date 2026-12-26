#ifndef SPOOLMANTRANSFER_H
#define SPOOLMANTRANSFER_H

#include "frontend.h"

#include <QJsonObject>
#include <QObject>
#include <QString>

#include <functional>

class ReaderAction;
class ReaderConnection;
class ReaderInfo;
class SpoolmanLink;

// Server and login to the display device (spoolsave)
// Asked there; the reader gets them unencrypted
class SpoolmanTransfer : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        QString code; // empty: saved
        QString message;
        bool logged = false; // the connection logged why
        QString server; // as sent
        QString user;
        bool withPassword = false;
        bool ok() const { return code.isEmpty(); }
    };
    using Done = std::function<void(const Result &result)>;

    SpoolmanTransfer(ReaderConnection *connection, SpoolmanLink *spoolman, Asker *asker, QObject *parent = nullptr);
    static bool isSupported(const ReaderInfo &info);
    static QString notSupportedMessage();
    static QString savedText();
    // Who can read what is sent
    static QString warningText();
    // Why no device could use it; empty: fine
    static QString addressProblem(const QString &server);
    // Server and login of the link; asks spoolman-send
    void start(Done done);

signals:
    void logMessage(const QString &text);

private:
    // False after finish()
    bool readerReady();
    // The same for a reader present at start()
    bool readerKept();
    void prepare();
    void send();
    void onReply(const QJsonObject &reply);
    void finish(const QString &code, const QString &message, bool logged = false);

    ReaderConnection *m_connection;
    SpoolmanLink *m_spoolman;
    Asker *m_asker;
    ReaderAction *m_action;
    QJsonObject m_line;
    int m_process = 0;
    bool m_sending = false;
    Done m_done; // set while it runs
    Result m_result;
};

#endif // SPOOLMANTRANSFER_H

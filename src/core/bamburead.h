#ifndef BAMBUREAD_H
#define BAMBUREAD_H

#include "bambudumpstore.h"
#include "frontend.h"
#include "tagidentity.h"

#include <QObject>

class ReaderAction;
class ReaderConnection;

// Reads an original Bambu tag, keeps its dump
class BambuRead : public QObject
{
    Q_OBJECT

public:
    enum class Stored { NotSaved, Saved, AlreadyStored, Differs, SaveFailed };
    struct Result
    {
        tagid::Identity identity;
        BambuDump dump; // the stored one if it matches
        Stored stored = Stored::NotSaved;
        QString path;   // file of a new scan
        QString code;   // error code, empty on success
        QString message; // reader's error text
    };

    // store may be null: nothing is compared or saved
    BambuRead(ReaderConnection *connection, BambuDumpStore *store, QObject *parent = nullptr);
    // false: not started, the connection logged why
    bool start(bool save = true);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void hint(const Hint &hint);
    // error empty: already logged by the connection
    void finished(bool ok, const QString &error);

private:
    void onRead(const QJsonObject &response);
    void fail(const QString &code, const QString &error);
    // Error reply, already logged by the connection
    void failReader(const QJsonObject &response);

    ReaderConnection *m_connection;
    BambuDumpStore *m_store;
    ReaderAction *m_read;
    Result m_result;
    bool m_save = true;
    bool m_running = false;
};

#endif // BAMBUREAD_H

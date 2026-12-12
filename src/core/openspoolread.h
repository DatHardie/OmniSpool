#ifndef OPENSPOOLREAD_H
#define OPENSPOOLREAD_H

#include "mfc.h"
#include "ntag.h"
#include "openspool.h"
#include "tagidentity.h"

#include <QObject>

class MfcNdefJob;
class ReaderAction;
class ReaderConnection;

// Reads OpenSpool data from NTAG or MIFARE Classic
class OpenSpoolRead : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        tagid::Identity identity; // empty with old firmware
        ntag::TagInfo ntag;       // NTAG only
        bool protectionKnown = false;
        mfc::Protection protection = mfc::Protection::None;
        OpenSpoolData data;
        QString code; // error code, empty on success
        QString message; // reader's error text
    };

    explicit OpenSpoolRead(ReaderConnection *connection, QObject *parent = nullptr);
    // false: not started, the connection logged why
    bool start();
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    // error empty: already logged by the connection
    void finished(bool ok, const QString &error);

private:
    void onSelected(const QJsonObject &response);
    void onNtag(const QJsonObject &response);
    void onMfcFinished(bool ok, const QString &error, const QByteArray &message);
    void decode(const QByteArray &message);
    void fail(const QString &code, const QString &error);
    // Error reply, already logged by the connection
    void failReader(const QJsonObject &response);

    ReaderConnection *m_connection;
    ReaderAction *m_select;
    ReaderAction *m_ntag;
    MfcNdefJob *m_mfc;
    Result m_result;
    bool m_running = false;
};

#endif // OPENSPOOLREAD_H

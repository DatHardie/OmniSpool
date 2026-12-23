#ifndef OPENSPOOLREAD_H
#define OPENSPOOLREAD_H

#include "mfc.h"
#include "ntag.h"
#include "openspool.h"
#include "tagidentity.h"
#include "tagprotection.h"

#include <OscOpenSpoolFlow.h>

#include <QObject>

#include <optional>

class MfcNdefJob;
class ReaderAction;
class ReaderConnection;

// Reads OpenSpool data from NTAG or MIFARE Classic
// The steps come from osc::openspool::ReadFlow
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
        // MIFARE Classic: strongest of all sectors; empty: unknown
        std::optional<TagProtection> tagProtection() const;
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
    void proceed(const osc::FlowNext &next);

    ReaderAction *m_action;
    MfcNdefJob *m_mfc;
    osc::openspool::ReadFlow m_flow;
    Result m_result;
    bool m_running = false;
};

#endif // OPENSPOOLREAD_H

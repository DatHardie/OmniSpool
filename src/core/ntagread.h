#ifndef NTAGREAD_H
#define NTAGREAD_H

#include "ntag.h"
#include "tagidentity.h"

#include <OscNtagRead.h>

#include <QObject>

class ReaderAction;
class ReaderConnection;

// Reads one NTAG by its UID, never writes
class NtagRead : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        tagid::Identity identity;
        ntag::TagInfo ntag;
        QString code;    // error code, empty on success
        QString message; // error text
    };

    explicit NtagRead(ReaderConnection *connection, QObject *parent = nullptr);
    // false: not sent, the connection logged why
    bool start();
    const Result &result() const { return m_result; }

signals:
    // error empty: already logged by the connection
    void finished(bool ok, const QString &error);

private:
    void proceed(const osc::FlowNext &next);

    ReaderAction *m_action;
    osc::ntag::ReadFlow m_flow;
    Result m_result;
};

#endif // NTAGREAD_H

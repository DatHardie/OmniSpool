#ifndef NTAGREAD_H
#define NTAGREAD_H

#include "ntag.h"
#include "tagidentity.h"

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
    void onAnswer(const QJsonObject &response);
    void fail(const QString &code, const QString &message, bool logged);

    ReaderAction *m_action;
    Result m_result;
    bool m_reading = false; // the select is answered
};

#endif // NTAGREAD_H

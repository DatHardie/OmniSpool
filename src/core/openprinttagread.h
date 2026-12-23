#ifndef OPENPRINTTAGREAD_H
#define OPENPRINTTAGREAD_H

#include "openprinttag.h"
#include "taganalysis.h"

#include <QJsonObject>
#include <QObject>

class ReaderConnection;
class TagAnalyzer;

// Reads OpenPrintTag data from an NFC-V tag
class OpenPrintTagRead : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        taganalysis::Report report;
        opt::Record record;
        QJsonObject data;    // meta, main, aux by field name
        QJsonObject unknown; // per region: hex key, hex value
        QStringList invalid; // for opt::Request::keepInvalid
        QJsonValue protection = QJsonValue::Null;
        QString code; // error code, empty on success
        QString message;
    };

    explicit OpenPrintTagRead(ReaderConnection *connection, QObject *parent = nullptr);
    // false: not started, see result().message
    bool start();
    bool isRunning() const;
    const Result &result() const { return m_result; }
    // Same JSON as "openprinttag read"
    static QJsonObject json(const Result &result);
    static QStringList lines(const Result &result);

signals:
    void logMessage(const QString &text);
    void finished(bool ok);

private:
    void onAnalysed(bool ok, const QString &error);
    void end(const QString &code, const QString &text);

    ReaderConnection *m_connection;
    TagAnalyzer *m_analyzer;
    Result m_result;
};

#endif // OPENPRINTTAGREAD_H

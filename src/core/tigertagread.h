#ifndef TIGERTAGREAD_H
#define TIGERTAGREAD_H

#include "taganalysis.h"

#include <QObject>
#include <QString>

class ReaderConnection;
class TagAnalyzer;

// Reads a TigerTag from an NFC Forum Type 2 tag
class TigerTagRead : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        taganalysis::Report report;
        QString code; // error code, empty on success
        QString message;
    };

    explicit TigerTagRead(ReaderConnection *connection, QObject *parent = nullptr);
    // false: not started, see result().message
    bool start();
    bool isRunning() const;
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void finished(bool ok);

private:
    void onAnalysed(bool ok, const QString &error);

    TagAnalyzer *m_analyzer;
    Result m_result;
};

#endif // TIGERTAGREAD_H

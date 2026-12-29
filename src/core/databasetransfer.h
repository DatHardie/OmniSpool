#ifndef DATABASETRANSFER_H
#define DATABASETRANSFER_H

#include <OscDatabase.h>

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QString>

// Databases on their way: WebUpdate, DatabaseSender
class DatabaseTransfer : public QObject
{
    Q_OBJECT

public:
    using Kind = osc::database::Kind;

    struct Result
    {
        QString code; // of the first failure; empty: ok
        QString message;
        bool logged = false;  // the connection logged why
        QList<Kind> changed;  // new at their goal
    };

    explicit DatabaseTransfer(QObject *parent = nullptr);

    virtual void cancel() = 0; // finished() follows; whole ones stay
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }
    // "Bambu Lab: 1.2 of 3.1 MB, about 10 s left"
    virtual QString progressText() const;

signals:
    // Bytes; total 0: not known yet
    void progress(qint64 done, qint64 total);
    // One database is there, or was already
    void logMessage(const QString &text);
    void finished(bool ok);

protected:
    void begin();
    // Now this one; empty: all
    void beginPart(const QString &name);
    // work: part of total after the download
    void setProgress(qint64 done, qint64 total, qint64 work = 0);
    // Only the first failure counts
    void fail(const QString &code, const QString &message, bool logged = false);
    void failCancelled();
    void end();

    Result m_result;

private:
    bool m_running = false;
    QString m_part;
    qint64 m_done = 0;
    qint64 m_total = 0;
    qint64 m_work = 0;
    QElapsedTimer m_clock;
    osc::database::TimeLeft m_left;
};

#endif // DATABASETRANSFER_H

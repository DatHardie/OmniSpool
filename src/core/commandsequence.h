#ifndef COMMANDSEQUENCE_H
#define COMMANDSEQUENCE_H

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QStringList>

class ReaderConnection;

// Runs reader commands, stops at first failure
class CommandSequence : public QObject
{
    Q_OBJECT

public:
    struct Step
    {
        QJsonObject command;
        QString expect; // expected reply "data" in hex, empty: any
        int timeoutMs = 0;
        QString text; // status bar step
        QStringList uids; // allowed reply "uid", empty: any
    };

    explicit CommandSequence(ReaderConnection *connection, QObject *parent = nullptr);

    bool start(const QString &description, const QList<Step> &steps);
    bool isRunning() const { return m_index >= 0; }

signals:
    void progress(int done, int total);
    void finished(bool ok, const QString &error);

private:
    void sendCurrent();
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    void finish(bool ok, const QString &error);

    ReaderConnection *m_connection;
    int m_process = 0; // status bar token
    QString m_description;
    QList<Step> m_steps;
    int m_index = -1;
    int m_sent = 0;
    bool m_answered = false;
};

#endif // COMMANDSEQUENCE_H

#ifndef READERACTION_H
#define READERACTION_H

#include <QJsonObject>
#include <QObject>
#include <QStringList>

class ReaderConnection;

// Sends one command, reports exactly one result
class ReaderAction : public QObject
{
    Q_OBJECT

public:
    ReaderAction(ReaderConnection *connection, const QString &name, QObject *parent = nullptr);
    // false: not sent, the connection logged why
    bool start(const QString &description, const QJsonObject &command, int timeoutMs = 0,
               const QStringList &quietErrors = {});
    bool isRunning() const { return m_running; }

signals:
    // Empty response: no answer (timeout, closed)
    void finished(const QJsonObject &response);

private:
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onBusyChanged(bool busy);
    void finish(const QJsonObject &response);

    ReaderConnection *m_connection;
    QString m_id;
    bool m_running = false;
    int m_sent = 0;
};

#endif // READERACTION_H

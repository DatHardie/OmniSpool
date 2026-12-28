#ifndef DATABASESENDER_H
#define DATABASESENDER_H

#include "databasetransfer.h"

#include <QByteArray>
#include <QJsonObject>

class Databases;
class ReaderAction;
class ReaderConnection;
class ReaderInfo;

// Newer databases to a display (dataget, datasave)
class DatabaseSender : public DatabaseTransfer
{
    Q_OBJECT

public:
    DatabaseSender(ReaderConnection *connection, Databases *databases, QObject *parent = nullptr);

    static bool isSupported(const ReaderInfo &info);
    static QString notSupportedMessage();
    // false: nothing sent, error says why
    bool start(const QList<Kind> &kinds, QString *error);
    void cancel() override;
    void setTimeout(int milliseconds) { m_timeoutMs = milliseconds; } // tests

private:
    enum class Step { Idle, Dates, Start, Data, Stop };
    // One file, as datasave takes it
    struct File
    {
        Kind kind;
        QString name;
        qint64 size = 0;
        QString sha256;
        QByteArray packed;
    };

    void send(Step step);
    void sendAgain(const QString &error);
    void onReply(const QJsonObject &reply);
    void onNoReply();
    void onError(const QJsonObject &reply, const QString &code);
    // Newer than on the card; false: unreadable
    bool collect(const QJsonObject &dates);
    bool add(Kind kind, const QString &name, const QString &path);
    void nextFile();
    void stop(const QString &code, const QString &message);
    void finish();

    ReaderConnection *m_connection;
    Databases *m_databases;
    ReaderAction *m_action;
    int m_process = 0;
    int m_timeoutMs = 0; // 0: as the step needs
    Step m_step = Step::Idle;
    QList<Kind> m_kinds;
    QList<File> m_files; // the first one is on its way
    qsizetype m_offset = 0;
    qsizetype m_block = 0;
    qint64 m_sent = 0; // whole files
    qint64 m_all = 0;
    int m_tries = 0; // of the same line
    bool m_again = false; // this file a second time
    bool m_cancelled = false;
    QString m_error; // the first one of a line
};

#endif // DATABASESENDER_H

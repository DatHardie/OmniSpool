#ifndef DATABASESENDER_H
#define DATABASESENDER_H

#include "databasetransfer.h"

#include <QByteArray>
#include <QJsonObject>
#include <QMap>

class DatabaseUpdate;
class ReaderAction;
class ReaderConnection;
class ReaderInfo;

// Newest original files to a display (dataget, datasave)
class DatabaseSender : public DatabaseTransfer
{
    Q_OBJECT

public:
    explicit DatabaseSender(ReaderConnection *connection, QObject *parent = nullptr);

    static bool isSupported(const ReaderInfo &info);
    static QString notSupportedMessage();
    // false: nothing sent, error says why
    // onlyUsed: of tag types on its start screen
    bool start(const QList<Kind> &kinds, QString *error, bool onlyUsed = false);
    void cancel() override;
    QString progressText() const override;
    // yyyy-MM-dd, of the display's data; empty: none
    QString date(Kind kind) const { return m_dates.value(kind).left(10); }
    void setTimeout(int milliseconds) { m_timeoutMs = milliseconds; } // tests

private:
    enum class Step { Idle, Dates, Load, Start, Data, Stop };
    // One file, as datasave takes it
    struct File
    {
        Kind kind;
        QString date; // of the kind, once this is there
        QString name;
        qint64 size = 0;
        QString sha256;
        QByteArray packed;
        bool needed = false; // the one before is useless without
    };

    void send(Step step);
    void sendAgain(const QString &error);
    void onReply(const QJsonObject &reply);
    void onNoReply();
    void onError(const QJsonObject &reply, const QString &code);
    void onLoaded();
    // Newer than on the card; false: unreadable
    bool collect();
    void nextFile();
    // Between two files that belong together: not yet
    bool isStopping() const { return m_cancelled && (m_files.isEmpty() || !m_files.first().needed); }
    void stop(const QString &code, const QString &message);
    void finish();

    ReaderConnection *m_connection;
    DatabaseUpdate *m_update;
    ReaderAction *m_action;
    int m_process = 0;
    int m_timeoutMs = 0; // 0: as the step needs
    Step m_step = Step::Idle;
    QMap<Kind, QString> m_dates; // full, of the display
    QList<File> m_files; // the first one is on its way
    qsizetype m_offset = 0;
    qsizetype m_block = 0;
    qint64 m_sent = 0; // whole files
    qint64 m_all = 0;
    int m_tries = 0; // of the same line
    bool m_again = false; // this file a second time
    bool m_cancelled = false;
    bool m_onlyUsed = false;
    QString m_error; // the first one of a line
};

#endif // DATABASESENDER_H

#ifndef BAMBUCLONE_H
#define BAMBUCLONE_H

#include "bambudumpstore.h"
#include "frontend.h"
#include "tagidentity.h"

#include <QObject>

#include <functional>

class CommandSequence;
class ReaderAction;
class ReaderConnection;
class WriteGate;

// Writes a Bambu dump onto a magic card
class BambuClone : public QObject
{
    Q_OBJECT

public:
    enum class Ams { NotChecked, Safe, Writable, NoResult, Skipped };
    struct Result
    {
        BambuDump dump;
        tagid::Identity card; // as identified before writing
        tagid::ClonePath path = tagid::ClonePath::None;
        bool verified = false;
        Ams ams = Ams::NotChecked;
        QString code;    // empty on success
        QString message; // last text, for the CLI
    };

    BambuClone(ReaderConnection *connection, Asker *asker, QObject *parent = nullptr);
    // false: not started, reason in the log
    bool start(const BambuDump &dump);
    // AMS check of block 0 alone
    bool checkAms(const BambuDump &dump);
    bool isRunning() const { return m_running; }
    const Result &result() const { return m_result; }

signals:
    void logMessage(const QString &text);
    void hint(const Hint &hint);
    // Block 0 writable: the GUI shows it
    void amsWarning(const QString &text);
    // All texts went through logMessage before
    void finished(bool ok);

private:
    enum class Step { Select, Clone, Verify, SealCheck, AmsA, AmsB };
    void onSelected(const QJsonObject &response);
    void confirm(const Question &question, std::function<void()> next);
    void writeCuid(const QString &targetUid);
    void onSequenceFinished(bool ok, const QString &error);
    void onReply(const QJsonObject &response);
    void onVerified(const QJsonObject &response);
    bool startAms();
    void probeBlock0(bool keyB);
    void onAmsProbe(bool keyB, const QJsonObject &response);
    bool send(Step step, const QString &description, const QJsonObject &command);
    void succeed();
    void fail(const QString &code, const QString &text, bool resetHint = false);

    ReaderConnection *m_connection;
    Asker *m_asker;
    WriteGate *m_gate;
    CommandSequence *m_sequence;
    ReaderAction *m_action;
    Result m_result;
    Step m_step = Step::Select;
    bool m_sealing = false;
    bool m_running = false;
    QString m_readerError; // text of the last error reply
};

#endif // BAMBUCLONE_H

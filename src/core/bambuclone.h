#ifndef BAMBUCLONE_H
#define BAMBUCLONE_H

#include "bambudumpstore.h"
#include "frontend.h"
#include "passwordnames.h"
#include "tagidentity.h"

#include <OscBambuFlow.h>

#include <QObject>

#include <functional>

class CommandSequence;
class PasswordStore;
class ProcessBar;
class ReaderAction;
class ReaderConnection;
class WriteGate;

// Writes a Bambu dump onto a magic card
// The steps come from osc::bambu::CloneFlow
class BambuClone : public QObject
{
    Q_OBJECT

public:
    using Ams = osc::bambu::Ams;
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

    // passwords may be null
    BambuClone(ReaderConnection *connection, PasswordStore *passwords, Asker *asker, QObject *parent = nullptr);
    // false: not started, reason in the log
    // ownDump: by the UID of a stopped clone
    bool start(const BambuDump &dump, const std::function<BambuDump(const QString &uid)> &ownDump = {});
    // AMS check of block 0 alone
    bool checkAms();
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
    void proceed(const osc::FlowNext &next);
    osc::Text blocked() const;

    ReaderConnection *m_connection;
    Asker *m_asker;
    WriteGate *m_gate;
    CommandSequence *m_sequence;
    ReaderAction *m_action;
    ProcessBar *m_bar;
    PasswordNames m_names;
    osc::bambu::CloneFlow m_flow;
    Result m_result;
    bool m_running = false;
    int m_task = 0; // status bar token, from the first write
};

#endif // BAMBUCLONE_H

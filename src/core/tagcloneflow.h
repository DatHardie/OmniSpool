#ifndef TAGCLONEFLOW_H
#define TAGCLONEFLOW_H

#include "frontend.h"
#include "tagclone.h"

#include <QObject>

class PasswordStore;
class ReaderConnection;
class TagAnalyzer;
class WriteGate;

// Reads a tag, writes clones onto other tags
class TagCloneFlow : public QObject
{
    Q_OBJECT

public:
    struct Result
    {
        tagid::Identity target; // as found before writing
        tagclone::Method method = tagclone::Method::Memory;
        bool written = false;   // false: the clone was there already
        bool verified = false;
        bool sameUid = false;
        QString code;           // empty on success
        QString message;
    };

    // passwords may be null
    TagCloneFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                 QObject *parent = nullptr);
    // false: not started, see result()
    bool readSource();
    bool writeClone();
    bool isRunning() const { return m_step != Step::Idle; }
    // Kept until another tag is read
    const tagclone::Source &source() const { return m_source; }
    const Result &result() const { return m_result; }
    // Before writing plan of source onto target
    static Question question(const tagclone::Source &source, const tagclone::Plan &plan,
                             const taganalysis::Report &target);

signals:
    void logMessage(const QString &text);
    void hint(const Hint &hint);
    void finished(bool ok);

private:
    enum class Step { Idle, Source, Check, Write, Verify };
    bool begin(Step step);
    void onAnalysed(bool ok, const QString &error);
    void onCleared();
    void write(const osc::FlowNext &next);
    void onWritten(bool ok, const QString &error);
    // Copies the result of the flow
    void takeResult();
    void end(const osc::FlowNext &next);

    ReaderConnection *m_connection;
    Asker *m_asker;
    TagAnalyzer *m_analyzer;
    WriteGate *m_gate;
    CommandSequence *m_sequence;
    osc::tagclone::Flow m_flow;
    tagclone::Source m_source; // of the flow, in Qt types
    Result m_result;
    Step m_step = Step::Idle;
};

#endif // TAGCLONEFLOW_H

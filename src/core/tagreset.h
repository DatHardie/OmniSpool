#ifndef TAGRESET_H
#define TAGRESET_H

#include "commandsequence.h"
#include "mfcresetjob.h"
#include "taganalysis.h"

#include <QObject>
#include <QStringList>

// Back to the delivery state, per tag family
namespace tagreset {

enum class Strategy { None, Classic, Gen1Backdoor, Gen4Gtu, Ntag, WrongType };

struct Plan
{
    Strategy strategy = Strategy::None;
    QStringList steps;    // what will be written
    QStringList keeps;    // what stays as it is
    QStringList blockers; // why it is not possible
    bool strongConfirm = false; // cannot be recreated
    MfcResetJob::Request classic;           // Classic
    QList<CommandSequence::Step> sequence; // all others

    bool possible() const { return strategy != Strategy::None && blockers.isEmpty(); }
};

Plan plan(const taganalysis::Report &report);
// "Reset:" entry for taganalysis::describe
taganalysis::Field summary(const Plan &plan);
// One log line: tag, content, reset verdict
QString brief(const taganalysis::Report &report, const Plan &plan);
// Blocks 1 to the end in transport state
QByteArray transportImage(int tagBlocks);

} // namespace tagreset

// Runs a plan with the module of its family
class TagResetJob : public QObject
{
    Q_OBJECT

public:
    explicit TagResetJob(ReaderConnection *connection, QObject *parent = nullptr);

    // false: not started, see error
    bool start(const tagreset::Plan &plan, QString *error);
    bool isRunning() const;

signals:
    void progress(int done, int total);
    void finished(bool ok, const QString &error);

private:
    MfcResetJob *m_classic;
    CommandSequence *m_sequence;
};

#endif // TAGRESET_H

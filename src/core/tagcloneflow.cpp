#include "tagcloneflow.h"

#include "corebridge.h"
#include "protocol.h"
#include "readerconnection.h"
#include "taganalyzer.h"
#include "writegate.h"

#include <QPointer>

using namespace Qt::StringLiterals;

TagCloneFlow::TagCloneFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                           QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_asker(asker)
    , m_analyzer(new TagAnalyzer(connection, passwords, this))
    , m_gate(new WriteGate(connection, passwords, this))
    , m_sequence(new CommandSequence(connection, this))
{
    connect(m_analyzer, &TagAnalyzer::finished, this, &TagCloneFlow::onAnalysed);
    connect(m_gate, &WriteGate::logMessage, this, [this](const QString &text) {
        m_result.message = text;
        emit logMessage(text);
    });
    connect(m_gate, &WriteGate::hint, this, [this](const Hint &h) {
        // A reset does not change the kind of tag,
        // nor what an NTAG refuses
        const taganalysis::Report &target = m_gate->report();
        const int blocks = m_source.identity.classicBlocks();
        const bool fits = target.wrongType() ? blocks == 64 // becomes a 1K tag
                                             : blocks > 0 && target.identity.classicBlocks() == blocks;
        emit hint(fits ? h : Hint());
    });
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (m_step != Step::Check)
            return;
        m_result.code = m_gate->code();
        m_result.message = text;
        m_step = Step::Idle;
        emit finished(false);
    });
    connect(m_sequence, &CommandSequence::finished, this, &TagCloneFlow::onWritten);
}

bool TagCloneFlow::begin(Step step)
{
    if (isRunning())
        return false;
    m_result = Result();
    m_result.code = u"busy"_s;
    if (!m_connection->isOpen() || m_connection->isBusy())
        m_result.message = m_connection->blockedMessage();
    if (!m_result.message.isEmpty()) {
        emit logMessage(m_result.message);
        return false;
    }
    m_result.code.clear();
    m_step = step;
    return true;
}

bool TagCloneFlow::readSource()
{
    if (!begin(Step::Source))
        return false;
    m_source = tagclone::Source();
    m_analyzer->setMoreKeys({});
    m_analyzer->setProcessName(tr("Read the tag to clone"));
    QString error;
    if (m_analyzer->start(&error))
        return true;
    m_step = Step::Idle;
    m_result.code = u"busy"_s;
    m_result.message = error;
    emit logMessage(error);
    return false;
}

bool TagCloneFlow::writeClone()
{
    if (!m_source.isValid()) {
        if (!isRunning()) {
            m_flow.begin();
            takeResult();
            emit logMessage(m_result.message);
        }
        return false;
    }
    if (!begin(Step::Check))
        return false;
    m_flow.begin();
    m_gate->setMoreKeys(m_source.keys); // continues a stopped clone
    const auto check = [this](const taganalysis::Report &report) {
        return m_flow.check(taganalysis::toCore(report));
    };
    if (m_gate->start(tr("Clone"), check, [this] { onCleared(); }))
        return true;
    m_step = Step::Idle;
    m_result.code = u"busy"_s; // the gate logged why
    return false;
}

void TagCloneFlow::onAnalysed(bool ok, const QString &error)
{
    const osc::taganalysis::Report report = taganalysis::toCore(m_analyzer->report());
    if (m_step == Step::Source) {
        const osc::FlowNext next =
            m_flow.sourceRead(ok, report, m_analyzer->errorCode().toStdString(), corebridge::shown(error));
        m_source = tagclone::fromCore(m_flow.source());
        end(next);
    } else if (m_step == Step::Verify) {
        end(m_flow.verified(ok, report, corebridge::shown(error)));
    }
}

void TagCloneFlow::onCleared()
{
    if (m_step != Step::Check)
        return;
    const osc::FlowNext next = m_flow.cleared(taganalysis::toCore(m_gate->report()));
    if (next.kind != osc::FlowNext::Kind::Ask)
        return end(next);
    QPointer<TagCloneFlow> self(this);
    m_asker->ask(corebridge::toQuestion(next.question), [self](bool yes) {
        if (self && self->m_step == Step::Check)
            self->write(self->m_flow.answered(yes));
    });
}

Question TagCloneFlow::question(const tagclone::Source &source, const tagclone::Plan &plan,
                                const taganalysis::Report &target)
{
    return corebridge::toQuestion(
        osc::tagclone::question(tagclone::toCore(source), tagclone::toCore(plan), taganalysis::toCore(target)));
}

void TagCloneFlow::write(const osc::FlowNext &next)
{
    if (next.kind != osc::FlowNext::Kind::Run)
        return end(next);
    m_step = Step::Write;
    if (!m_sequence->start(corebridge::toQString(next.description), fromCore(m_flow.steps())))
        return end(m_flow.notStarted());
    for (const osc::Text &line : next.logStarted)
        emit logMessage(corebridge::toQString(line));
}

void TagCloneFlow::onWritten(bool ok, const QString &error)
{
    if (m_step != Step::Write)
        return;
    const osc::FlowNext next = m_flow.ended(ok, corebridge::shown(error), m_sequence->errorCode().toStdString(),
                                            m_sequence->failedStep());
    if (!m_flow.isVerifying())
        return end(next);
    m_step = Step::Verify;
    m_analyzer->setMoreKeys(m_source.keys);
    m_analyzer->setProcessName(corebridge::toQString(next.description));
    QString startError;
    if (m_analyzer->start(&startError))
        return;
    takeResult();
    m_result.code = u"verify_failed"_s;
    m_result.message = startError;
    m_step = Step::Idle;
    emit logMessage(startError);
    emit finished(false);
}

void TagCloneFlow::takeResult()
{
    const osc::tagclone::Flow::Result &r = m_flow.result();
    m_result.target = tagid::fromCore(r.target);
    m_result.method = r.method;
    m_result.written = r.written;
    m_result.verified = r.verified;
    m_result.sameUid = r.sameUid;
    m_result.code = corebridge::fromStd(r.code);
    m_result.message = corebridge::toQString(r.message);
}

void TagCloneFlow::end(const osc::FlowNext &next)
{
    const bool ok = next.kind == osc::FlowNext::Kind::Finished;
    takeResult();
    m_step = Step::Idle;
    if (ok || !m_result.message.isEmpty())
        emit logMessage(m_result.message);
    emit finished(ok);
}

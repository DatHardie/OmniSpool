#include "tagcloneflow.h"

#include "corebridge.h"
#include "protocol.h"
#include "readerconnection.h"
#include "taganalyzer.h"
#include "writecheck.h"
#include "writegate.h"

#include <QPointer>

using namespace Qt::StringLiterals;
using tagclone::Method;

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
    if (!m_connection->isOpen())
        m_result.message = tr("Connect to the reader first.");
    else if (m_connection->isBusy())
        m_result.message = tr("Another action is still running (%1).").arg(m_connection->currentAction());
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
            m_result = Result();
            m_result.code = u"no_data"_s;
            m_result.message = tr("Read the tag to clone first.");
            emit logMessage(m_result.message);
        }
        return false;
    }
    if (!begin(Step::Check))
        return false;
    m_gate->setMoreKeys(m_source.keys); // continues a stopped clone
    const auto check = [this](const taganalysis::Report &report) {
        return corebridge::shown(writecheck::tagClone(report, m_source));
    };
    if (m_gate->start(tr("Clone"), check, [this] { onCleared(); }))
        return true;
    m_step = Step::Idle;
    m_result.code = u"busy"_s; // the gate logged why
    return false;
}

void TagCloneFlow::onAnalysed(bool ok, const QString &error)
{
    if (m_step == Step::Source) {
        if (!ok) {
            fail(m_analyzer->errorCode(), tr("The tag could not be read: %1").arg(error));
            return;
        }
        m_source = tagclone::source(m_analyzer->report());
        const QString tag = tagid::describe(m_source.identity);
        if (!m_source.blockers.isEmpty()) {
            //: %1 = tag, %2 = reasons
            fail(u"not_possible"_s, tr("%1 cannot be cloned: %2").arg(tag, m_source.blockers.join(u' ')));
            return;
        }
        //: %1 = tag
        succeed((QStringList{tr("Ready to clone: %1.").arg(tag)} + m_source.notes).join(u' '));
        return;
    }
    if (m_step != Step::Verify)
        return;
    const taganalysis::Report &report = m_analyzer->report();
    if (ok && report.identity.uid == (m_plan.writesUid() ? m_source.identity.uid : m_result.target.uid)
        && tagclone::plan(m_source, report, m_plan.writesUid()).isDone()) {
        m_result.verified = true;
        m_result.sameUid = report.identity.uid == m_source.identity.uid;
        succeed(m_plan.method == Method::Gen1
                    //: %1 = UID
                    ? tr("OK: clone written and compared, UID %1. A UFUID tag is not sealed by this; the "
                         "Bambu Lab tab does that.").arg(report.identity.uid)
                    : tr("OK: clone written and compared, UID %1.").arg(report.identity.uid));
        return;
    }
    fail(u"verify_failed"_s, ok ? tr("The clone does not read back as written. Place the tag again and "
                                     "repeat writing; only what differs is written.")
                                : tr("The clone was written but could not be read back: %1").arg(error));
}

void TagCloneFlow::onCleared()
{
    if (m_step != Step::Check)
        return;
    const taganalysis::Report &report = m_gate->report();
    m_result.target = report.identity;
    m_plan = tagclone::plan(m_source, report);
    m_result.method = m_plan.method;
    if (m_plan.isDone()) {
        m_result.verified = true;
        m_result.sameUid = report.identity.uid == m_source.identity.uid;
        //: %1 = UID
        succeed(tr("Tag %1 already holds exactly this content; nothing written. Is the tag you cloned "
                   "still on the reader?").arg(report.identity.uid));
        return;
    }
    QPointer<TagCloneFlow> self(this);
    m_asker->ask(question(m_source, m_plan, report), [self](bool yes) {
        if (!self || self->m_step != Step::Check)
            return;
        if (yes)
            self->write();
        else
            self->fail(u"declined"_s, tr("Cancelled; nothing written."));
    });
}

Question TagCloneFlow::question(const tagclone::Source &source, const tagclone::Plan &plan,
                                const taganalysis::Report &target)
{
    //: %1 = tag that was read, %2 = tag on the reader
    QStringList text{tr("Write the clone of %1 onto tag %2?")
                         .arg(tagid::describe(source.identity), target.identity.uid)};
    if (target.content != taganalysis::Content::Empty)
        //: %1 = content, e.g. OpenSpool
        text << tr("The tag is not empty (content: %1); it is overwritten.")
                    .arg(taganalysis::contentName(target.content)
                         + (target.contentDetail.isEmpty() ? QString() : u", "_s + target.contentDetail));
    if (plan.writesUid())
        text << tr("The UID is copied, too: the tag gets UID %1.").arg(source.identity.uid);
    else if (target.identity.uid != source.identity.uid)
        text << tr("Only the content is copied: the tag keeps its UID %1.").arg(target.identity.uid);
    text << source.notes;
    if (plan.method == Method::Fuid)
        text << tr("A FUID tag takes the UID only once and keeps it for good.");
    if (source.bambu && plan.method == Method::Cuid)
        text << tr("The AMS writes to block 0 of Gen 2 (CUID) tags and can make them unusable (Bambu "
                   "Research Group RFID Tag Guide, issue #41).");
    else if (source.bambu && !plan.writesUid() && target.identity.uid != source.identity.uid)
        text << tr("The AMS derives the keys from the UID, so it cannot read this clone.");
    Question q;
    // A tag with it is no MIFARE Classic
    if (target.tigerSignature == osc::tiger::Signature::Valid
        && !osc::tiger::keepsSignature(corebridge::toBytes(target.ntag.data), corebridge::toBytes(source.data))) {
        q = corebridge::toQuestion(osc::tigertag::losesSignature());
        text.prepend(q.text);
        q.text = text.join(u"\n\n"_s);
        return q;
    }
    q.id = plan.method == Method::Fuid ? u"magic-fuid"_s : u"tag-clone"_s;
    q.kind = Question::Kind::Warning;
    q.title = tr("Clone tag");
    q.text = text.join(u"\n\n"_s);
    q.acceptText = tr("Write");
    return q;
}

void TagCloneFlow::write()
{
    m_step = Step::Write;
    if (!m_sequence->start(tr("Clone tag"), m_plan.steps)) {
        fail(u"busy"_s, tr("The reader did not accept the command."));
        return;
    }
    m_result.written = true;
    emit logMessage(tr("Writing the clone onto tag %1 ...").arg(m_result.target.uid));
    emit logMessage(WriteGate::keepTagHint());
}

void TagCloneFlow::onWritten(bool ok, const QString &error)
{
    if (m_step != Step::Write)
        return;
    if (!ok) {
        // No or another tag: nothing written yet
        const QString code = m_sequence->errorCode();
        // Gen 1: the UID is compared only before writing
        const bool checked = m_sequence->failedStep() == 0
                             || (m_plan.method == Method::Gen1 && code == proto::str(SP_ERR_TAG_MISMATCH));
        const bool busy = code == proto::str(SP_ERR_BUSY);
        if (checked && (busy || osc::notSentToTag(code.toStdString()))) {
            m_result.written = false;
            fail(code, busy || code == proto::str(SP_ERR_SEVERAL_TAGS)
                           ? ReaderConnection::errorText({{proto::str(SP_KEY_CODE), code}})
                       : code == proto::str(SP_ERR_NO_READER) ? error
                           : tr("The tag changed after the check; nothing written."));
            return;
        }
        fail(u"write_failed"_s, tr("Writing the clone stopped: %1 Place the tag again and repeat writing "
                                   "to continue.").arg(error));
        return;
    }
    m_step = Step::Verify;
    m_analyzer->setMoreKeys(m_source.keys);
    m_analyzer->setProcessName(tr("Compare the clone"));
    QString startError;
    if (!m_analyzer->start(&startError))
        fail(u"verify_failed"_s, startError);
}

void TagCloneFlow::succeed(const QString &message)
{
    m_result.message = message;
    m_step = Step::Idle;
    emit logMessage(message);
    emit finished(true);
}

void TagCloneFlow::fail(const QString &code, const QString &message)
{
    m_result.code = code.isEmpty() ? u"failed"_s : code;
    m_result.message = message;
    m_step = Step::Idle;
    if (!message.isEmpty())
        emit logMessage(message);
    emit finished(false);
}

#include "tagresetflow.h"
#include "writegate.h"

#include "taganalyzer.h"

#include <QPointer>

using namespace Qt::StringLiterals;

TagResetFlow::TagResetFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                           QObject *parent)
    : QObject(parent)
    , m_analyzer(new TagAnalyzer(connection, passwords, this))
    , m_job(new TagResetJob(connection, this))
    , m_asker(asker)
{
    connect(m_analyzer, &TagAnalyzer::finished, this, &TagResetFlow::onAnalysed);
    connect(m_job, &TagResetJob::finished, this, &TagResetFlow::onReset);
}

bool TagResetFlow::start(const QString &expectedUid, QString *error)
{
    if (m_running)
        return false;
    if (!m_analyzer->start(error))
        return false;
    m_result = Result();
    m_expected = expectedUid;
    m_running = true;
    return true;
}

void TagResetFlow::onAnalysed(bool ok, const QString &error)
{
    if (!m_running)
        return;
    if (!ok) {
        fail(u"failed"_s, error);
        return;
    }
    m_result.report = m_analyzer->report();
    m_result.plan = tagreset::plan(m_result.report);
    emit analysed(m_result.report, m_result.plan);
    const QString uid = m_result.report.identity.uid;
    if (!m_expected.isEmpty() && uid != m_expected) {
        //: %1 = UID on the reader, %2 = UID of the hint
        fail(u"tag_mismatch"_s, tr("Tag %1 is on the reader, but the hint was for tag %2; nothing "
                                   "was reset.")
                                    .arg(uid, m_expected));
        return;
    }
    if (!m_result.plan.possible()) {
        fail(u"not_possible"_s, tr("Reset not possible: %1").arg(m_result.plan.blockers.join(u' ')));
        return;
    }
    QPointer<TagResetFlow> self(this);
    m_asker->ask(question(), [self, uid](bool yes) {
        if (!self)
            return;
        if (!yes) {
            self->fail(u"declined"_s, tr("Reset cancelled; the tag was not changed."));
            return;
        }
        QString startError;
        if (!self->m_job->start(self->m_result.plan, &startError)) {
            self->fail(u"busy"_s, startError);
            return;
        }
        emit self->stepMessage(tr("Resetting tag %1 ...").arg(uid));
        emit self->stepMessage(WriteGate::keepTagHint());
    });
}

void TagResetFlow::onReset(bool ok, const QString &error)
{
    if (!m_running)
        return;
    const QString uid = m_result.report.identity.uid;
    if (!ok) {
        fail(u"reset_failed"_s, tr("Reset of tag %1 stopped: %2 Place the tag again and repeat "
                                   "the reset to continue.")
                                    .arg(uid, error));
        return;
    }
    m_result.message = tr("Tag %1 reset.").arg(uid);
    m_running = false;
    emit finished(true, {});
}

Question TagResetFlow::question() const
{
    QStringList keeps;
    for (const QString &k : m_result.plan.keeps)
        keeps << u"- "_s + k;
    Question q;
    q.id = m_result.plan.strongConfirm ? u"reset-unrecoverable"_s : u"reset"_s;
    q.kind = Question::Kind::Warning;
    q.title = tr("Reset tag");
    //: %1 = UID, %2 = what is written, %3 = what stays
    q.text = tr("Reset tag %1?\n\n%2\n\nStays:\n%3")
                 .arg(m_result.report.identity.uid, m_result.plan.steps.join(u'\n'),
                      keeps.join(u'\n'));
    q.acceptText = tr("Reset");
    if (m_result.plan.strongConfirm)
        q.checkText = tr("I know what I am doing and want to erase this tag.");
    return q;
}

void TagResetFlow::fail(const QString &code, const QString &message)
{
    m_result.code = code;
    m_result.message = message;
    m_running = false;
    emit finished(false, message);
}

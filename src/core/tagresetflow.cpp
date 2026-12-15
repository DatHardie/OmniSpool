#include "tagresetflow.h"

#include "writecheck.h"
#include "writegate.h"

#include <QPointer>

using namespace Qt::StringLiterals;

TagResetFlow::TagResetFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                           QObject *parent)
    : QObject(parent)
    , m_gate(new WriteGate(connection, passwords, this))
    , m_job(new TagResetJob(connection, this))
    , m_asker(asker)
{
    connect(m_gate, &WriteGate::logMessage, this, [this](const QString &text) { m_gateText = text; });
    connect(m_gate, &WriteGate::refused, this, [this] {
        // check() left its own code and text
        if (m_running)
            fail(m_result.code.isEmpty() ? m_gate->code() : m_result.code,
                 m_result.message.isEmpty() ? m_gateText : m_result.message);
    });
    connect(m_job, &TagResetJob::finished, this, &TagResetFlow::onReset);
}

bool TagResetFlow::start(const QString &expectedUid, QString *error)
{
    if (m_running)
        return false;
    m_result = Result();
    m_gateText.clear();
    if (!m_gate->start(tr("Reset"), [this](const taganalysis::Report &r) { return check(r); },
                       [this] { onCleared(); })) {
        *error = m_gateText;
        return false;
    }
    m_expected = expectedUid;
    m_running = true;
    return true;
}

// Reasons against it, each with code and text
QStringList TagResetFlow::check(const taganalysis::Report &report)
{
    m_result.report = report;
    m_result.plan = tagreset::plan(report);
    emit analysed(m_result.report, m_result.plan);
    const QString uid = report.identity.uid;
    if (!m_expected.isEmpty() && uid.compare(m_expected, Qt::CaseInsensitive) != 0) {
        m_result.code = u"tag_mismatch"_s;
        //: %1 = UID on the reader, %2 = UID of the hint
        m_result.message = tr("Tag %1 is on the reader, but the hint was for tag %2; nothing "
                              "was reset.")
                               .arg(uid, m_expected);
        return {m_result.message};
    }
    const QStringList blockers = writecheck::reset(report);
    if (!blockers.isEmpty()) {
        m_result.code = u"not_possible"_s;
        m_result.message = tr("Reset not possible: %1").arg(blockers.join(u' '));
    }
    return blockers;
}

void TagResetFlow::onCleared()
{
    if (!m_running)
        return;
    const QString uid = m_result.report.identity.uid;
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

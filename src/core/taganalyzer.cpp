#include "taganalyzer.h"

#include "bambudumpstore.h"
#include "corebridge.h"
#include "openprinttag.h"
#include "passwordnames.h"
#include "readerconnection.h"

#include <QPointer>
#include <QTimer>

namespace {

const QString ActionId = QStringLiteral("taganalysis");

osc::bambu::Dump savedDump(const std::string &uid)
{
    const BambuDump dump = BambuDumpStore().readDump(corebridge::fromStd(uid));
    return {corebridge::toStd(dump.uid), corebridge::toBytes(dump.data)};
}

} // namespace

TagAnalyzer::TagAnalyzer(ReaderConnection *connection, PasswordStore *passwords, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_passwords(passwords)
    , m_analyzer({corebridge::hmacSha256, corebridge::parseJsonObject, &opt::Spec::shipped().core(),
                  savedDump, [this] { return m_connection->readerInfo().hasFullRaw(); }})
{
    connect(m_connection, &ReaderConnection::actionFinished, this, &TagAnalyzer::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &TagAnalyzer::onBusyChanged);
}

bool TagAnalyzer::start(QString *error)
{
    if (isRunning()) {
        *error = tr("Another tag analysis is still running.");
        return false;
    }
    if (const QString reason = m_connection->blockedMessage(); !reason.isEmpty()) {
        *error = reason;
        return false;
    }
    m_report = {};
    m_errorCode.clear();
    ++m_run;
    m_process = m_connection->processes()->begin(m_processName.isEmpty() ? tr("Analyse tag")
                                                                           : m_processName);
    if (!send(m_analyzer.start(tagkeys::toCore(m_moreKeys)))) {
        m_state = State::Idle;
        m_connection->processes()->end(m_process);
        *error = corebridge::toQString(m_analyzer.notSent().error);
        return false;
    }
    return true;
}

void TagAnalyzer::setProcessName(const QString &name)
{
    m_processName = name;
}

bool TagAnalyzer::passwordSaved() const
{
    return m_passwords && !PasswordNames(m_passwords).namesForTag(corebridge::toStd(m_report.identity.uid)).empty();
}

bool TagAnalyzer::send(const osc::Analyzer::Next &next)
{
    m_state = State::Command;
    ++m_step;
    m_answered = false;
    m_connection->processes()->setStep(m_process, corebridge::toQString(next.step));
    return m_connection->startAction(ActionId, tr("Analyse tag"), corebridge::toQJsonObject(next.command), 0,
                                     corebridge::toQStringList(next.quiet));
}

void TagAnalyzer::proceed(const osc::Analyzer::Next &next)
{
    using Kind = osc::Analyzer::Next::Kind;
    if (next.total > 0)
        m_connection->processes()->progress(m_process, next.done, next.total);
    if (next.kind == Kind::Send) {
        if (!send(next))
            proceed(m_analyzer.notSent());
        return;
    }
    if (next.kind == Kind::Passwords) {
        // Stored passwords, also of a stopped write
        QStringList names;
        if (m_passwords)
            names = corebridge::toQStringList(PasswordNames(m_passwords).namesForTag(
                m_analyzer.report().identity.uid, corebridge::toStd(m_chosen)));
        m_saved.clear();
        fetchPasswords(names);
        return;
    }
    m_state = State::Idle;
    m_report = taganalysis::fromCore(m_analyzer.report());
    m_errorCode = corebridge::fromStd(next.code);
    m_connection->processes()->end(m_process);
    // Busy: closed while a password was fetched
    const bool closed = !m_connection->isOpen() && (next.code == osc::code::NoAnswer || next.code == SP_ERR_BUSY);
    if (closed)
        m_errorCode = proto::str(osc::code::NoAnswer);
    emit finished(next.kind == Kind::Finished,
                  closed ? ReaderConnection::lostText() : corebridge::toQString(next.error));
}

void TagAnalyzer::onBusyChanged(bool busy)
{
    if (busy || m_state != State::Command)
        return;
    // Timeout or close: no reply follows
    const int step = m_step;
    QTimer::singleShot(0, this, [this, step] {
        if (m_state == State::Command && m_step == step && !m_answered)
            proceed(m_analyzer.noAnswer());
    });
}

void TagAnalyzer::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionId || m_state != State::Command)
        return;
    m_answered = true;
    proceed(m_analyzer.reply(corebridge::toReply(response)));
}

void TagAnalyzer::fetchPasswords(QStringList names)
{
    if (names.isEmpty()) {
        proceed(m_analyzer.passwords(m_saved, m_tryLimited));
        return;
    }
    const QString name = names.takeFirst();
    m_state = State::Passwords;
    m_connection->processes()->setStep(m_process, tr("Fetch the stored tag password"));
    QPointer<TagAnalyzer> self(this);
    const int run = m_run;
    const auto done = [self, run, names](bool ok, const NtagPassword &pw, const QString &) {
        if (!self || self->m_run != run || self->m_state != State::Passwords)
            return;
        if (ok)
            self->m_saved.push_back(corebridge::toBytes(pw.pwd + pw.pack));
        self->fetchPasswords(names);
    };
    if (m_fetch)
        m_fetch(name, done);
    else
        m_passwords->fetch(name, done);
}

void TagAnalyzer::setPassword(const QString &name, PasswordStore::Fetch fetch)
{
    m_chosen = name;
    m_fetch = std::move(fetch);
}

#include "passwordtransfer.h"

#include "corebridge.h"
#include "passwordstore.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"

#include <QPointer>

using namespace Qt::StringLiterals;

PasswordTransfer::PasswordTransfer(ReaderConnection *connection, PasswordStore *store, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_store(store)
    , m_action(new ReaderAction(connection, u"passwords"_s, this))
{
    connect(m_action, &ReaderAction::finished, this, &PasswordTransfer::onReply);
    // While the password store asks the user
    connect(connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        if (open || !m_collecting)
            return;
        const Failure f = failure(*m_connection, {});
        finish(f.code, f.message, f.logged);
    });
}

QString PasswordTransfer::nothingToSendText()
{
    return tr("No saved passwords to send.");
}

QString PasswordTransfer::savedText(int added, int renamed)
{
    if (renamed == 0)
        //: %1 = new entries
        return tr("Passwords saved on the device: %1 new.").arg(added);
    //: %1 = new entries, %2 = of them renamed
    return tr("Passwords saved on the device: %1 new, %2 of them renamed (name already used).")
        .arg(added)
        .arg(renamed);
}

QString PasswordTransfer::warningText()
{
    return tr("Passwords go over USB in clear text. The device saves them encrypted, the key is on its microSD card: "
              "anyone who has the device and the card can read them.");
}

Question PasswordTransfer::question(int count)
{
    return {u"password-send"_s, Question::Kind::Question, tr("Send passwords"),
            tr("Send %n saved password(s) to the display device?", nullptr, count) + u' ' + warningText(), {}, {}};
}

QString PasswordTransfer::confirmText()
{
    //: %1 = seconds
    return tr("Confirm it on the screen of the device (%1 seconds).").arg(AskMs / 1000);
}

QString PasswordTransfer::confirmStep()
{
    return tr("Confirm on the screen of the device");
}

QStringList PasswordTransfer::quietErrors()
{
    return {proto::str(SP_ERR_NOT_ACCEPTED), proto::str(SP_ERR_NO_STORAGE), proto::str(SP_ERR_BUSY)};
}

PasswordTransfer::Failure PasswordTransfer::failure(const ReaderConnection &connection, const QJsonObject &reply)
{
    // Closed: the window or the connection tells it
    if (reply.isEmpty())
        return {proto::str(osc::code::NoAnswer),
                connection.isOpen() ? ReaderConnection::noAnswerText() : ReaderConnection::lostText(), true};
    if (reply.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK))
        return {};
    const QString code = ReaderConnection::errorCode(reply);
    return {code.isEmpty() ? QString(proto::str(osc::code::Failed)) : code, ReaderConnection::errorText(reply),
            !quietErrors().contains(code)};
}

bool PasswordTransfer::isSupported(const ReaderInfo &info)
{
    return info.isSupported() && info.supports(proto::str(SP_CMD_PWD_SAVE));
}

QString PasswordTransfer::notSupportedMessage()
{
    return tr("The connected reader cannot save passwords. This needs a display device (LCDWIKI ES3C40P) with "
              "current firmware, connected over USB.");
}

bool PasswordTransfer::start(const QStringList &names, QString *error)
{
    const auto refuse = [error](const QString &text) {
        *error = text;
        return false;
    };
    if (names.isEmpty())
        return refuse(tr("No password selected."));
    // m_running holds a process, so it counts
    if (const QString reason = m_connection->blockedMessage(true); !reason.isEmpty())
        return refuse(reason);
    if (!isSupported(m_connection->readerInfo()))
        return refuse(notSupportedMessage());
    for (const QString &name : names) {
        if (const QString problem = PasswordStore::deviceNameProblem(name); !problem.isEmpty())
            return refuse(problem);
    }
    m_running = m_collecting = true;
    const int run = ++m_run;
    m_result = {};
    m_result.count = int(names.size());
    m_lines.clear();
    m_next = 0;
    m_process = m_connection->processes()->begin(tr("Send passwords"));
    QPointer<PasswordTransfer> self(this);
    m_store->collect(names, [self, run](bool ok, const osc::pwexport::Content &content, const QString &problem) {
        if (!self || !self->m_collecting || self->m_run != run)
            return;
        self->m_collecting = false;
        if (!ok) {
            self->finish(u"password"_s, problem);
            return;
        }
        // One line per tag, at least one
        for (const osc::pwexport::Password &password : content.passwords) {
            const QJsonObject line{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_PWD_SAVE)},
                                   {proto::str(SP_KEY_NAME), corebridge::fromStd(password.name)},
                                   {proto::str(SP_KEY_PWD), corebridge::fromStd(osc::toHex(password.pwd))},
                                   {proto::str(SP_KEY_PACK), corebridge::fromStd(osc::toHex(password.pack))}};
            const qsizetype before = self->m_lines.size();
            for (const osc::pwexport::Links *links : {&content.linked, &content.pending}) {
                for (const auto &[uid, name] : *links) {
                    if (name != password.name)
                        continue;
                    QJsonObject withTag = line;
                    withTag.insert(proto::str(SP_KEY_UID), corebridge::fromStd(uid));
                    self->m_lines.append(withTag);
                }
            }
            if (self->m_lines.size() == before)
                self->m_lines.append(line);
        }
        if (self->m_lines.size() > osc::pwexport::MaxTransferLines) {
            self->finish(proto::str(SP_ERR_INVALID_ARGUMENT),
                         tr("Too many passwords and tags for one transfer (%1 of %2). Select fewer passwords.")
                             .arg(self->m_lines.size())
                             .arg(osc::pwexport::MaxTransferLines));
            return;
        }
        self->sendNext();
    });
    return true;
}

void PasswordTransfer::sendNext()
{
    QJsonObject line = m_lines.at(m_next);
    const bool last = m_next + 1 == m_lines.size();
    line.insert(proto::str(SP_KEY_INDEX), int(m_next));
    line.insert(proto::str(SP_KEY_COUNT), int(m_lines.size()));
    if (last)
        line.insert(proto::str(SP_KEY_TIMEOUT), AskMs);
    ProcessTracker *processes = m_connection->processes();
    processes->progress(m_process, int(m_next), int(m_lines.size()));
    processes->setStep(m_process, last ? confirmStep() : QString());
    if (!m_action->start(tr("Send passwords"), line, last ? AskMs + SaveMs : 0, quietErrors()))
        finish(proto::str(SP_ERR_BUSY), corebridge::toQString(osc::notAcceptedText()), true);
}

void PasswordTransfer::onReply(const QJsonObject &reply)
{
    if (!m_running)
        return;
    if (const Failure f = failure(*m_connection, reply); !f.code.isEmpty()) {
        finish(f.code, f.message, f.logged);
        return;
    }
    if (++m_next < m_lines.size()) {
        sendNext();
        return;
    }
    m_result.added = reply.value(proto::str(SP_KEY_ADDED)).toInt();
    m_result.renamed = reply.value(proto::str(SP_KEY_RENAMED)).toInt();
    finish({}, {});
}

void PasswordTransfer::finish(const QString &code, const QString &message, bool logged)
{
    m_running = m_collecting = false;
    m_lines.clear();
    m_result.code = code;
    m_result.message = message;
    m_result.logged = logged;
    m_connection->processes()->end(m_process);
    emit finished(code.isEmpty());
}

#include "spoolmantransfer.h"

#include "corebridge.h"
#include "passwordtransfer.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "spoolmanlink.h"

#include <OscSpoolman.h>

#include <QJsonDocument>
#include <QPointer>

#include <limits>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

Question question(const QString &server, const QString &user, bool withPassword)
{
    //: %1 = server address
    QString text = SpoolmanTransfer::tr("Save the Spoolman server %1 on the display device? It replaces "
                                        "the server and login saved there.").arg(server);
    if (user.isEmpty())
        text += u' ' + SpoolmanTransfer::tr("No login is sent.");
    if (withPassword)
        text += u' ' + SpoolmanTransfer::warningText();
    return {u"spoolman-send"_s, Question::Kind::Question, SpoolmanTransfer::tr("Send the Spoolman server"), text, {}, {}};
}

} // namespace

SpoolmanTransfer::SpoolmanTransfer(ReaderConnection *connection, SpoolmanLink *spoolman, Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_spoolman(spoolman)
    , m_asker(asker)
    , m_action(new ReaderAction(connection, u"spoolman"_s, this))
{
    connect(m_action, &ReaderAction::finished, this, &SpoolmanTransfer::onReply);
}

bool SpoolmanTransfer::isSupported(const ReaderInfo &info)
{
    return info.isSupported() && info.supports(proto::str(SP_CMD_SPOOL_SAVE));
}

QString SpoolmanTransfer::notSupportedMessage()
{
    return tr("The connected reader cannot save a Spoolman server. This needs a display device (LCDWIKI ES3C40P) with "
              "current firmware, connected over USB.");
}

QString SpoolmanTransfer::savedText()
{
    return tr("Spoolman server saved on the device.");
}

QString SpoolmanTransfer::warningText()
{
    return tr("The password goes over USB in clear text. The device saves it encrypted, the key is on its microSD card: "
              "anyone who has the device and the card can read it.");
}

QString SpoolmanTransfer::addressProblem(const QString &server)
{
    return corebridge::toQString(osc::spoolman::deviceProblem(corebridge::toStd(server), {}, {}));
}

bool SpoolmanTransfer::readerReady()
{
    if (const QString reason = m_connection->blockedMessage(true); !reason.isEmpty())
        finish(proto::str(SP_ERR_BUSY), reason);
    else if (!isSupported(m_connection->readerInfo()))
        finish(proto::str(SP_ERR_NOT_SUPPORTED), notSupportedMessage());
    else
        return true;
    return false;
}

bool SpoolmanTransfer::readerKept()
{
    if (m_connection->isOpen())
        return readerReady();
    const PasswordTransfer::Failure f = PasswordTransfer::failure(*m_connection, {});
    finish(f.code, f.message, f.logged);
    return false;
}

void SpoolmanTransfer::start(Done done)
{
    if (m_done)
        return;
    m_done = std::move(done);
    m_result = {};
    if (const QString problem = addressProblem(m_spoolman->server()); !problem.isEmpty())
        return finish(proto::str(SP_ERR_INVALID_ARGUMENT), problem);
    if (!readerReady())
        return;
    QPointer<SpoolmanTransfer> self(this);
    m_spoolman->prepareLogin([self] {
        if (self)
            self->prepare();
    });
}

void SpoolmanTransfer::prepare()
{
    if (!readerKept()) // the keychain can take long
        return;
    // Without it the device would lose its password
    if (const QString error = m_spoolman->loginError(); !error.isEmpty())
        return finish(u"password"_s, error);
    const std::string server = osc::spoolman::parseServer(corebridge::toStd(m_spoolman->server()), nullptr).text();
    const QString user = m_spoolman->client()->user();
    const QString password = user.isEmpty() ? QString() : m_spoolman->client()->password();
    const osc::Text problem =
        osc::spoolman::deviceProblem(server, corebridge::toStd(user), corebridge::toStd(password));
    if (!problem.isEmpty())
        return finish(proto::str(SP_ERR_INVALID_ARGUMENT), corebridge::toQString(problem));
    m_result.server = corebridge::fromStd(server);
    m_result.user = user;
    m_result.withPassword = !password.isEmpty();
    m_line = {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SPOOL_SAVE)},
              {proto::str(SP_KEY_URL), m_result.server},
              {proto::str(SP_KEY_TIMEOUT), PasswordTransfer::AskMs}};
    if (!user.isEmpty())
        m_line.insert(proto::str(SP_KEY_USER), user);
    if (!password.isEmpty())
        m_line.insert(proto::str(SP_KEY_PASSWORD), password);
    // The connection adds an id
    QJsonObject longest = m_line;
    longest.insert(proto::str(SP_KEY_ID), std::numeric_limits<int>::max());
    if (QJsonDocument(longest).toJson(QJsonDocument::Compact).size() > m_connection->readerInfo().maxLine())
        return finish(proto::str(SP_ERR_INVALID_ARGUMENT), corebridge::toQString(osc::spoolman::tooLongForDevice()));
    // Ask outside button and keychain callbacks
    QMetaObject::invokeMethod(this, [this] {
        QPointer<SpoolmanTransfer> self(this);
        m_asker->ask(question(m_result.server, m_result.user, m_result.withPassword), [self](bool yes) {
            if (!self)
                return;
            if (yes)
                self->send();
            else
                self->finish(proto::str(osc::code::Declined), {});
        });
    }, Qt::QueuedConnection);
}

void SpoolmanTransfer::send()
{
    if (!readerKept()) // the question can take long
        return;
    ProcessTracker *processes = m_connection->processes();
    m_process = processes->begin(tr("Send the Spoolman server"));
    m_sending = true;
    processes->setStep(m_process, PasswordTransfer::confirmStep());
    if (m_action->start(tr("Send the Spoolman server"), m_line, PasswordTransfer::AskMs + PasswordTransfer::SaveMs,
                        PasswordTransfer::quietErrors()))
        emit logMessage(PasswordTransfer::confirmText());
    else
        finish(proto::str(SP_ERR_BUSY), corebridge::toQString(osc::notAcceptedText()), true);
}

void SpoolmanTransfer::onReply(const QJsonObject &reply)
{
    if (!m_sending)
        return;
    const PasswordTransfer::Failure f = PasswordTransfer::failure(*m_connection, reply);
    finish(f.code, f.message, f.logged);
}

void SpoolmanTransfer::finish(const QString &code, const QString &message, bool logged)
{
    m_line = QJsonObject();
    m_result.code = code;
    m_result.message = message;
    m_result.logged = logged;
    if (std::exchange(m_sending, false))
        m_connection->processes()->end(m_process);
    const Result result = m_result;
    if (const Done done = std::exchange(m_done, {}))
        done(result);
}

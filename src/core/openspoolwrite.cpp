#include "openspoolwrite.h"

#include "mfc.h"
#include "mfcndefjob.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "writecheck.h"
#include "writegate.h"

#include <QPointer>

using namespace Qt::StringLiterals;

namespace {

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

QString status(const QJsonObject &response)
{
    return response.value(proto::str(SP_KEY_STATUS)).toString();
}

} // namespace

OpenSpoolWrite::OpenSpoolWrite(ReaderConnection *connection, PasswordStore *store, Asker *asker,
                               QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_store(store)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, store, this))
    , m_mfc(new MfcNdefJob(connection, this))
    , m_action(new ReaderAction(connection, u"openspool-write"_s, this))
{
    m_fetch = [this](const QString &name, PasswordStore::Fetched done) {
        m_store->fetch(name, std::move(done));
    };
    connect(m_gate, &WriteGate::logMessage, this, &OpenSpoolWrite::logMessage);
    connect(m_gate, &WriteGate::hint, this, &OpenSpoolWrite::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (!m_running)
            return;
        m_result.code = m_gate->code();
        m_result.message = text;
        if (m_request.removeOnly && m_gate->code() == u"refused"_s
            && writecheck::openSpoolUnprotect(m_gate->report())
                   == QStringList{writecheck::noPassword()}) {
            m_result.code = u"not_protected"_s;
            m_result.message = writecheck::noPassword();
        }
        stop();
        emit finished(false);
    });
    connect(m_mfc, &MfcNdefJob::logMessage, this, &OpenSpoolWrite::logMessage);
    connect(m_mfc, &MfcNdefJob::finished, this,
            [this](bool ok, const QString &error) { onMfcFinished(ok, error); });
    connect(m_action, &ReaderAction::finished, this, &OpenSpoolWrite::onReply);
    // Remember the last text for the CLI
    connect(this, &OpenSpoolWrite::logMessage, this,
            [this](const QString &text) { m_result.message = text; });
}

bool OpenSpoolWrite::start(const Request &request)
{
    if (m_running)
        return false;
    m_request = request;
    m_result = Result();
    m_tag = ntag::TagInfo();
    m_tagPwd.clear();
    m_readerError.clear();
    if (!request.removeOnly && request.protection == Protection::Password
        && request.passwordName.isEmpty()) {
        emit logMessage(tr("Choose or create a password first."));
        m_result.code = u"invalid_argument"_s;
        return false;
    }
    m_running = true;
    // The keychain may answer late, e.g. while locked
    m_task = m_connection->processes()->begin(
        request.removeOnly ? tr("Remove tag password") : tr("Write OpenSpool tag"), false);
    startGate();
    return true;
}

// After the check: names a writable block 0
void OpenSpoolWrite::askLock()
{
    QString text = tr("After writing, the tag is locked permanently and can never "
                      "be changed again. Continue?");
    if (m_gate->report().block0Writable == 1)
        text += u"\n\n"_s
                + tr("This is a magic tag: block 0 with the UID stays writable even after "
                     "locking, so the UID can still be changed.");
    QPointer<OpenSpoolWrite> self(this);
    m_asker->ask({u"lock-permanent"_s, Question::Kind::Warning, tr("Lock tag permanently"), text,
                  {}, {}},
                 [self](bool yes) {
                     if (!self)
                         return;
                     if (yes) {
                         self->selectTag();
                         return;
                     }
                     self->m_result.code = u"declined"_s;
                     self->m_result.message = tr("Cancelled.");
                     self->stop();
                     emit self->finished(false);
                 });
}

void OpenSpoolWrite::selectTag()
{
    send(Step::Select, tr("Identify tag"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}});
    if (m_running)
        emit logMessage(tr("Checking the tag ... (place the tag on the reader)"));
}

void OpenSpoolWrite::startGate()
{
    const QByteArray message = m_request.message;
    const Protection protection = m_request.protection;
    WriteGate::Check check = writecheck::openSpoolUnprotect;
    if (!m_request.removeOnly)
        check = [message, protection](const taganalysis::Report &r) {
            return writecheck::openSpool(r, message, protection);
        };
    const bool started = m_gate->start(u"OpenSpool"_s, check, [this] {
        if (!m_request.removeOnly && m_request.protection == Protection::Lock)
            askLock();
        else
            selectTag();
    });
    if (!started) {
        m_result.code = u"busy"_s; // the gate logged why
        stop();
        emit finished(false);
    }
}

void OpenSpoolWrite::send(Step step, const QString &description, const QJsonObject &command)
{
    m_step = step;
    if (!m_action->start(description, command)) {
        m_result.code = u"busy"_s; // the connection logged why
        stop();
        emit finished(false);
    }
}

void OpenSpoolWrite::onReply(const QJsonObject &response)
{
    if (!m_running)
        return;
    const bool ok = status(response) == proto::str(SP_ST_OK);
    const QString code = response.isEmpty() ? u"no_answer"_s : ReaderConnection::errorCode(response);
    m_readerError = response.value(proto::str(SP_KEY_ERROR)).toString();
    switch (m_step) {
    case Step::Select:
        if (!ok) {
            fail(code, {});
            return;
        }
        onSelected(response);
        return;
    case Step::Inspect: {
        const ntag::TagInfo tag = ntag::fromResponse(response);
        if (tag.isValid())
            onInspected(tag);
        else if (status(response) == proto::str(SP_ST_OK))
            fail(u"unexpected_reply"_s, tr("Unexpected answer from the reader (NTAG data)."));
        else
            fail(code, {});
        return;
    }
    case Step::Write:
        if (ok) {
            emit logMessage(tr("OpenSpool data written (%1 bytes, UID %2).")
                                .arg(response.value(proto::str(SP_KEY_BYTES)).toInt())
                                .arg(m_tag.uid));
            sendProtectionStep();
        } else if (code == proto::str(SP_ERR_AUTH_FAILED)) {
            fail(u"password_needed"_s, tr("The password does not fit this tag; nothing written."));
        } else if (code == proto::str(SP_ERR_NO_TAG) || code == proto::str(SP_ERR_TAG_MISMATCH)) {
            fail(code, ReaderConnection::errorText(response)); // nothing written
        } else {
            fail(code == proto::str(SP_ERR_VERIFY_FAILED) ? code : u"write_failed"_s,
                 tr("Writing failed. The tag may be partly written; write it again."), true);
        }
        return;
    case Step::Protect:
        if (ok) {
            protectedWith(m_request.passwordName, m_tag.uid);
            m_result.protection = Protection::Password;
            succeed();
        } else {
            failProtection(response.isEmpty() ? tr("The reader did not answer.")
                                              : ReaderConnection::errorText(response));
        }
        return;
    case Step::Unprotect:
    case Step::Lock:
        if (!ok && !m_request.removeOnly) {
            failProtection(response.isEmpty() ? tr("The reader did not answer.")
                                              : ReaderConnection::errorText(response));
            return;
        }
        if (!ok && code == proto::str(SP_ERR_AUTH_FAILED)) {
            fail(u"password_needed"_s, tr("The password does not fit this tag; nothing written."));
            return;
        }
        if (!ok) {
            // Sent: the tag may be half changed
            const bool open = response.isEmpty() || code == proto::str(SP_ERR_TAG_LOST);
            fail(open ? u"write_failed"_s : code,
                 response.isEmpty() ? tr("The reader did not answer.") : QString(), true);
            return;
        }
        m_store->clearUid(m_tag.uid);
        m_result.protection = m_step == Step::Lock ? Protection::Lock : Protection::None;
        emit logMessage(m_step == Step::Lock ? tr("Tag locked permanently.")
                                             : tr("Password protection removed from the tag."));
        succeed();
        return;
    }
}

void OpenSpoolWrite::onSelected(const QJsonObject &response)
{
    m_result.identity = tagid::fromResponse(response);
    const tagid::Identity &id = m_result.identity;
    emit logMessage(tagid::describe(id));
    if (!m_gate->isCheckedTag(id.uid)) {
        fail(proto::str(SP_ERR_TAG_MISMATCH), {}); // the gate logged it
        return;
    }
    if (id.sak == u"00"_s) {
        // Type 2: NTAG flow
        send(Step::Inspect, m_request.removeOnly ? tr("Remove tag password") : tr("Write OpenSpool tag"),
             {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}});
        return;
    }
    const int blocks = id.classicBlocks();
    if (blocks == 64 || blocks == 256) {
        if (id.uidBytes() == 7 && !m_request.removeOnly) {
            emit logMessage(tr("Note: this tag has a 7-byte UID. OpenSpool's firmware reads such "
                               "MIFARE Classic tags only if it is built with ESPHome 2026.10.0 "
                               "or newer."));
        }
        startMfc();
        return;
    }
    fail(proto::str(SP_ERR_WRONG_TAG),
         blocks == 20 ? tr("OmniSpool writes NDEF only on MIFARE Classic 1K and 4K.")
                      : tr("OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."),
         true);
}

void OpenSpoolWrite::startMfc()
{
    // Key B is PWD plus PACK
    const QString uid = m_result.identity.uid;
    QStringList names;
    for (const QString &n : {m_store->passwordForUid(uid), m_store->pendingPasswordForUid(uid),
                             m_request.passwordName}) {
        if (!n.isEmpty() && !names.contains(n))
            names << n;
    }
    QPointer<OpenSpoolWrite> self(this);
    fetchKeys(names, {}, [self](const QMap<QString, QByteArray> &keys) {
        if (!self)
            return;
        MfcNdefJob::Request request;
        request.uid = self->m_result.identity.uid;
        request.tagBlocks = self->m_result.identity.classicBlocks();
        request.keyBCandidates = keys.values();
        if (self->m_request.removeOnly) {
            request.kind = MfcNdefJob::Kind::Protect;
            request.protection = mfc::Protection::None;
        } else {
            request.kind = MfcNdefJob::Kind::Write;
            request.message = self->m_request.message;
            switch (self->m_request.protection) {
            case Protection::Keep:
                request.keepProtection = true;
                break;
            case Protection::None:
                request.protection = mfc::Protection::None;
                break;
            case Protection::Password:
                request.protection = mfc::Protection::Password;
                request.newKeyB = keys.value(self->m_request.passwordName);
                // Known even if this write stops half way
                if (self->m_store->contains(self->m_request.passwordName))
                    self->m_store->setPendingPasswordForUid(request.uid,
                                                            self->m_request.passwordName);
                break;
            case Protection::Lock:
                request.protection = mfc::Protection::Lock;
                break;
            }
        }
        QString error;
        if (!self->m_mfc->start(request, &error))
            self->fail(u"busy"_s, error);
        else
            emit self->logMessage(WriteGate::keepTagHint());
    });
}

void OpenSpoolWrite::fetchKeys(QStringList names, QMap<QString, QByteArray> keys,
                               std::function<void(const QMap<QString, QByteArray> &)> done)
{
    if (names.isEmpty()) {
        done(keys);
        return;
    }
    const QString name = names.takeFirst();
    QPointer<OpenSpoolWrite> self(this);
    m_fetch(name, [self, name, names, keys, done](bool ok, const NtagPassword &pw,
                                                  const QString &error) mutable {
        if (!self)
            return;
        if (!ok) {
            self->fail(u"password"_s, error);
            return;
        }
        keys.insert(name, pw.pwd + pw.pack);
        self->fetchKeys(names, keys, done);
    });
}

void OpenSpoolWrite::onMfcFinished(bool ok, const QString &error)
{
    if (!m_running)
        return;
    if (!ok) {
        // A reset cannot undo locked sectors
        if (m_mfc->lockIncomplete())
            fail(u"lock_incomplete"_s, error);
        else
            fail(m_mfc->errorCode(), error, m_mfc->errorCode() != u"no_answer"_s);
        return;
    }
    const QString uid = m_result.identity.uid;
    m_result.protection = m_mfc->protection() == mfc::Protection::Password ? Protection::Password
                          : m_mfc->protection() == mfc::Protection::Lock   ? Protection::Lock
                                                                           : Protection::None;
    if (m_request.removeOnly) {
        m_store->clearUid(uid);
        emit logMessage(tr("Password protection removed from the tag."));
        succeed();
        return;
    }
    emit logMessage(tr("OpenSpool data written to the MIFARE Classic tag (UID %1).").arg(uid));
    switch (m_request.protection) {
    case Protection::Keep:
        break;
    case Protection::None:
        m_store->clearUid(uid);
        break;
    case Protection::Lock:
        m_store->clearUid(uid);
        if (m_mfc->keptMadSectors().isEmpty())
            emit logMessage(tr("Tag locked permanently."));
        else
            emit logMessage(tr("Data sectors locked permanently. The directory (MAD) is not "
                               "locked: its key B is not known."));
        break;
    case Protection::Password:
        protectedWith(m_request.passwordName, uid);
        break;
    }
    succeed();
}

void OpenSpoolWrite::onInspected(const ntag::TagInfo &tag)
{
    m_tag = tag;
    emit logMessage(ntag::describe(tag));
    if (m_request.removeOnly) {
        if (!tag.isPasswordProtected()) {
            fail(u"not_protected"_s, writecheck::noPassword());
            return;
        }
        withTagPassword([this] {
            send(Step::Unprotect, tr("Remove tag password"),
                 {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_UNPROTECT)},
                  {proto::str(SP_KEY_UID), m_tag.uid},
                  {proto::str(SP_KEY_PWD), hex(m_tagPwd)}});
        });
        return;
    }
    const ntag::WritePlan plan = ntag::planWrite(tag, m_request.message);
    if (!plan.error.isEmpty()) {
        fail(u"not_possible"_s, plan.error, true);
        return;
    }
    if (plan.startPage == 3) {
        emit logMessage(tr("The tag is not NDEF formatted yet: writing the capability container "
                           "(one-time programmable) for the %1.").arg(tag.type));
    }
    withTagPassword([this] { sendWrite(); });
}

void OpenSpoolWrite::withTagPassword(std::function<void()> next)
{
    if (!m_tag.isPasswordProtected()) {
        next();
        return;
    }
    // Saved mapping before the chosen one
    QString name = m_store->passwordForUid(m_tag.uid);
    if (name.isEmpty())
        name = m_request.passwordName;
    if (name.isEmpty()) {
        fail(u"password_needed"_s,
             tr("The tag is password-protected. Choose its password and try again."));
        return;
    }
    emit logMessage(tr("The tag is password-protected, using password \"%1\".").arg(name));
    QPointer<OpenSpoolWrite> self(this);
    m_fetch(name, [self, next](bool ok, const NtagPassword &pw, const QString &error) {
        if (!self)
            return;
        if (!ok) {
            self->fail(u"password"_s, error);
            return;
        }
        self->m_tagPwd = pw.pwd;
        next();
    });
}

void OpenSpoolWrite::sendWrite()
{
    const ntag::WritePlan plan = ntag::planWrite(m_tag, m_request.message);
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_WRITE)},
                    {proto::str(SP_KEY_UID), m_tag.uid},
                    {proto::str(SP_KEY_PAGE), plan.startPage},
                    {proto::str(SP_KEY_DATA), hex(plan.bytes)}};
    if (!m_tagPwd.isEmpty())
        cmd.insert(proto::str(SP_KEY_PWD), hex(m_tagPwd));
    send(Step::Write, tr("Write OpenSpool tag"), cmd);
    if (m_running)
        emit logMessage(WriteGate::keepTagHint());
}

void OpenSpoolWrite::sendProtectionStep()
{
    QJsonObject cmd{{proto::str(SP_KEY_UID), m_tag.uid}};
    if (!m_tagPwd.isEmpty())
        cmd.insert(proto::str(SP_KEY_PWD), hex(m_tagPwd));
    switch (m_request.protection) {
    case Protection::Keep:
        m_result.protection = m_tag.isPasswordProtected() ? Protection::Password : Protection::None;
        succeed();
        return;
    case Protection::None:
        if (!m_tag.isPasswordProtected()) {
            succeed();
            return;
        }
        cmd.insert(proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_UNPROTECT));
        send(Step::Unprotect, tr("Remove tag password"), cmd);
        return;
    case Protection::Lock:
        cmd.insert(proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_LOCK));
        send(Step::Lock, tr("Lock tag permanently"), cmd);
        return;
    case Protection::Password:
        break;
    }
    QPointer<OpenSpoolWrite> self(this);
    m_fetch(m_request.passwordName, [self, cmd](bool ok, const NtagPassword &pw,
                                                const QString &error) {
        if (!self)
            return;
        if (!ok) {
            self->failProtection(error);
            return;
        }
        QJsonObject protect = cmd;
        protect.insert(proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_PROTECT));
        protect.insert(proto::str(SP_KEY_NEWPWD), hex(pw.pwd));
        protect.insert(proto::str(SP_KEY_PACK), hex(pw.pack));
        protect.insert(proto::str(SP_KEY_AUTH0), ntag::ProtectFromPage);
        self->send(Step::Protect, tr("Protect tag with password"), protect);
    });
}

void OpenSpoolWrite::protectedWith(const QString &name, const QString &uid)
{
    if (m_store->contains(name)) {
        m_store->setPasswordForUid(uid, name);
        emit logMessage(tr("Tag protected with password \"%1\" (saved).").arg(name));
    } else {
        m_store->clearUid(uid);
        emit logMessage(tr("Tag protected with password \"%1\". It is not saved: "
                           "write down all 12 digits.").arg(name));
    }
}

void OpenSpoolWrite::stop()
{
    m_running = false;
    m_connection->processes()->end(m_task);
}

void OpenSpoolWrite::succeed()
{
    stop();
    emit finished(true);
}

void OpenSpoolWrite::failProtection(const QString &reason)
{
    //: %1 = reason
    fail(u"protect_failed"_s,
         tr("The data is written, but the protection could not be changed: %1").arg(reason), true);
}

void OpenSpoolWrite::fail(const QString &code, const QString &text, bool resetHint)
{
    if (!text.isEmpty())
        emit logMessage(text);
    if (resetHint)
        emit hint({Hint::Kind::Reset, m_result.identity.uid});
    // Reader error instead of an older log line
    if (text.isEmpty() && !m_readerError.isEmpty())
        m_result.message = m_readerError;
    m_result.code = code.isEmpty() ? u"failed"_s : code;
    stop();
    emit finished(false);
}

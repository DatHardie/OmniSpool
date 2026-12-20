#include "openprinttagwrite.h"

#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "taganalysis.h"
#include "writecheck.h"
#include "writegate.h"

#include <QCoreApplication>
#include <QPointer>
#include <QUuid>

using namespace Qt::StringLiterals;
using namespace taganalysis;

namespace {

// Factory passwords: SL2S2602 9.2.3
const QByteArray FactoryReadWrite(4, '\0');
const QByteArray FactoryPrivacy(4, char(0x0F));

// Bytes per read, as in the analysis
constexpr int MaxReadBytes = 160;

bool changesTag(quint8 code)
{
    using namespace type5;
    switch (code) {
    case WriteSingle:
    case LockBlock:
    case WriteAfi:
    case LockAfi:
    case WriteDsfid:
    case LockDsfid:
    case ResetEas:
    case LockEas:
    case WritePassword:
    case ProtectPage:
        return true;
    default:
        return false;
    }
}

} // namespace

namespace opt {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("opt", text);
}

} // namespace

QStringList inputErrors(const Request &request)
{
    const Spec &spec = Spec::shipped();
    QStringList errors;
    QList<Entry> none;
    apply(spec, Region::Main, request.main, request.unknownMain, &none, &errors);
    none.clear();
    apply(spec, Region::Aux, request.aux, request.unknownAux, &none, &errors);
    return errors;
}

Plan plan(const Report &report, const Request &request)
{
    Plan p;
    const Spec &spec = Spec::shipped();
    if (report.family == Family::None) {
        p.blockers << tr("No tag identified.");
        return p;
    }
    if (report.family != Family::Type5) {
        p.blockers << tr("OpenPrintTag needs an NFC-V tag (ISO 15693).");
        return p;
    }
    const type5::Memory &memory = report.type5;
    if (!memory.isRead()) {
        p.blockers << tr("The memory of the tag could not be read.");
        return p;
    }
    const QString uid = report.identity.uid;
    const QByteArray data = memory.data(uid);
    const Record record = parseTag(data);
    const type5::NxpInfo &nxp = memory.nxp;
    const bool slix2 = type5::isSlix2(uid) && nxp.valid;
    const bool usable = record.found && !record.main.section.corrupt;
    p.wasProtected = nxp.isProtected();

    QJsonObject main = request.main;
    QJsonObject aux = request.aux;
    // An empty form field keeps an invalid value
    for (const QString &name : request.keepInvalid) {
        QJsonObject &o = name.startsWith(u"aux."_s) ? aux : main;
        const QString f = name.section(u'.', 1);
        if (request.readUid == uid && o.value(f).isNull())
            o.remove(f);
    }
    QJsonObject unknownOld;
    const QJsonObject before = usable ? toJson(spec, Region::Main, record.main.section, &unknownOld)
                                      : QJsonObject();
    const QString field = u"write_protection"_s;
    switch (request.protection) {
    case TagProtection::Password:
        main.insert(field, u"protect_page_unlockable"_s);
        break;
    case TagProtection::Lock:
        main.insert(field, u"irreversible"_s);
        break;
    case TagProtection::None:
        if (p.wasProtected || before.value(field).toString(u"no"_s) != u"no"_s)
            main.insert(field, u"no"_s);
        break;
    case TagProtection::Keep:
        // An emptied main keeps the field
        if (!main.contains(field) && (request.clear || !usable)) {
            if (before.contains(field))
                main.insert(field, before.value(field));
            else if (p.wasProtected)
                main.insert(field, u"protect_page_unlockable"_s);
        }
        break;
    }
    if (request.unprotectOnly && before.value(field).toString(u"no"_s) != u"no"_s)
        main.insert(field, u"no"_s);

    QList<Entry> mainEntries;
    QList<Entry> auxEntries;
    if (usable && !request.clear) {
        mainEntries = record.main.section.entries;
        if (record.aux.present && !record.aux.section.corrupt)
            auxEntries = record.aux.section.entries;
    }
    // A reused tag gets a new instance: 3.2.0.2
    const bool reused = report.content != Content::Empty && (request.clear || !usable);
    if (reused && !main.contains(u"instance_uuid"_s) && !request.newInstanceUuid.isEmpty())
        main.insert(u"instance_uuid"_s, request.newInstanceUuid);
    QStringList errors;
    apply(spec, Region::Main, main, request.unknownMain, &mainEntries, &errors);
    apply(spec, Region::Aux, aux, request.unknownAux, &auxEntries, &errors);
    p.blockers << errors;
    QJsonObject unknown;
    p.main = toJson(spec, Region::Main, Section{mainEntries, 0, false}, &unknown);
    p.aux = toJson(spec, Region::Aux, Section{auxEntries, 0, false}, &unknown);
    if (!request.unprotectOnly) {
        if (!p.main.contains(u"material_class"_s))
            p.blockers << tr("The field material_class is required.");
        p.warnings << relationErrors(p.main) << impliedTagWarnings(spec, p.main);
        if (const QStringList missing = missingRecommended(spec, p.main); !missing.isEmpty())
            //: %1 = field names
            p.warnings << tr("Recommended fields missing: %1.").arg(missing.join(u", "_s));
    }
    if (!p.blockers.isEmpty())
        return p;

    const QByteArray mainBytes = encodeSection(mainEntries, true);
    const QList<Entry> auxOld = usable && record.aux.present && !record.aux.section.corrupt
                                    ? record.aux.section.entries : QList<Entry>();
    // Order on the tag does not count
    const bool auxChanged = encodeSection(auxEntries, true) != encodeSection(auxOld, true);
    const QByteArray auxBytes = encodeSection(auxEntries, true);
    QByteArray image = data;
    Record target = record;
    QString error;
    // Removing protection alone changes no layout
    bool fits = (request.unprotectOnly && !usable)
                || (usable && writeArea(&image, record, Region::Main, mainBytes, &error));
    if (fits && usable && auxChanged)
        fits = writeArea(&image, record, Region::Aux, auxBytes, &error);
    if (!fits) {
        // Content of another kind or too small
        p.initialize = true;
        p.overwrite = report.content != Content::Empty;
        const Layout layout = layoutFor(int(data.size()), memory.blockSize, memory.multiple);
        QByteArray fresh = initialize(layout, &error);
        if (fresh.isEmpty()) {
            //: %1 = bytes
            p.blockers << tr("The tag is too small for OpenPrintTag (%1 bytes of user memory).")
                              .arg(data.size());
            return p;
        }
        target = parseTag(fresh);
        if (!writeArea(&fresh, target, Region::Main, mainBytes, &error)
            || (!auxEntries.isEmpty() && !writeArea(&fresh, target, Region::Aux, auxBytes, &error))) {
            p.blockers << error;
            return p;
        }
        image = fresh + data.mid(fresh.size());
    }

    const int size = memory.blockSize;
    QList<int> refused;
    QStringList reasons;
    for (int i = 0; i * size < image.size() && i < memory.blocks.size(); ++i) {
        const QByteArray wanted = image.mid(i * size, size);
        if (wanted == memory.blocks.at(i).data)
            continue;
        const QStringList against = writecheck::type5Block(report, i, wanted);
        if (!against.isEmpty()) {
            refused << i;
            reasons << against;
            continue;
        }
        p.blocks << i;
    }
    if (!refused.isEmpty())
        //: %1 = block list, %2 = first reason
        p.blockers << tr("Blocks that cannot be written: %1. %2")
                          .arg(sectorList(refused), reasons.first());
    // Old CC off first, new CC last
    if (p.initialize) {
        const int cc = data.isEmpty() ? 0 : quint8(data.at(0));
        const bool changed = p.blocks.removeOne(0);
        p.invalidateCc = (cc == 0xE1 || cc == 0xE2) && !refused.contains(0)
                         && writecheck::type5Block(report, 0, QByteArray(size, '\0')).isEmpty();
        if (changed || p.invalidateCc)
            p.blocks << 0;
    }
    p.image = image;

    // Page pointer: first block of aux
    const int auxStart = target.payloadStart + target.aux.offset;
    if (target.aux.present && auxStart % size == 0)
        p.auxBlock = auxStart / size;
    const bool auxLast = target.main.offset + target.main.size <= target.aux.offset;
    const bool pointerOk = p.auxBlock > 0 && p.auxBlock <= 0x4E && auxLast; // PROTECT PAGE range
    const QString onlySlix2 = tr("Protection is implemented for ICODE SLIX2 tags only.");
    const QString noAux = auxLast || p.auxBlock < 0
        ? tr("Protection needs an aux region that starts at a block border.")
        : tr("Protection needs the aux region behind the main region.");
    const QString locked = tr("The page protection of this tag is locked for good.");
    if (request.unprotectOnly) {
        if (!slix2 || !p.wasProtected)
            p.blockers << writecheck::noPassword();
        else if (nxp.protectionLocked())
            p.blockers << locked;
        p.unprotect = true;
    }
    switch (request.unprotectOnly ? TagProtection::Keep : request.protection) {
    case TagProtection::Password:
        if (!slix2)
            p.blockers << onlySlix2;
        else if (!pointerOk)
            p.blockers << noAux;
        else if (nxp.protectionLocked() && (nxp.pointer != p.auxBlock || nxp.conditions != 0x02))
            p.blockers << locked;
        p.protect = true;
        break;
    case TagProtection::Lock:
        if (!slix2)
            p.blockers << onlySlix2;
        else if (!pointerOk)
            p.blockers << noAux;
        p.lock = true;
        for (int i = 0; i < p.auxBlock; ++i) {
            if (i < memory.blocks.size() && memory.blocks.at(i).locked != 1)
                p.lockBlocks << i;
        }
        break;
    case TagProtection::None:
        if (p.wasProtected && nxp.protectionLocked())
            p.blockers << locked;
        p.unprotect = p.wasProtected;
        break;
    case TagProtection::Keep:
        // Protected page must end where aux starts
        if (p.wasProtected && nxp.pointer != p.auxBlock
            && (p.initialize || p.main.value(field) == u"protect_page_unlockable"_s)) {
            if (pointerOk && !nxp.protectionLocked())
                p.protect = true;
            else if (p.initialize)
                p.blockers << (pointerOk ? locked : noAux);
            else
                p.warnings << tr("The page protection does not end where the aux region starts.");
        }
        break;
    }
    // Writes need the password while protected
    if (!p.unprotect) {
        for (int i : p.blocks)
            p.needsPassword = p.needsPassword || nxp.writeProtected(i);
        for (int i : p.lockBlocks)
            p.needsPassword = p.needsPassword || nxp.writeProtected(i);
    }
    return p;
}

QJsonValue protectionOf(const Report &report)
{
    const type5::Memory &memory = report.type5;
    if (report.family != Family::Type5 || !memory.isRead())
        return QJsonValue::Null;
    const Record r = parseTag(memory.data(report.identity.uid));
    if (r.found) {
        const int end = r.payloadStart + (r.aux.present ? r.aux.offset : r.payloadSize);
        for (int i = 0; i * memory.blockSize < end && i < memory.blocks.size(); ++i) {
            if (memory.blocks.at(i).locked == 1)
                return u"lock"_s;
        }
    }
    if (memory.nxp.isProtected())
        return u"password"_s;
    for (const type5::Block &b : memory.blocks) {
        if (b.locked < 0)
            return QJsonValue::Null;
    }
    return u"none"_s;
}

} // namespace opt

OpenPrintTagWrite::OpenPrintTagWrite(ReaderConnection *connection, PasswordStore *store,
                                     Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_store(store)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, store, this))
    , m_action(new ReaderAction(connection, u"openprinttag-write"_s, this))
{
    m_fetch = [this](const QString &name, PasswordStore::Fetched done) {
        m_store->fetch(name, std::move(done));
    };
    connect(m_gate, &WriteGate::logMessage, this, &OpenPrintTagWrite::logMessage);
    connect(m_gate, &WriteGate::hint, this, &OpenPrintTagWrite::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (!m_running)
            return;
        m_result.code = m_gate->code();
        m_result.message = text;
        if (m_request.unprotectOnly && m_gate->code() == u"refused"_s
            && writecheck::openPrintTagUnprotect(m_gate->report())
                   == QStringList{writecheck::noPassword()}) {
            m_result.code = u"not_protected"_s;
            m_result.message = writecheck::noPassword();
        }
        stop();
        emit finished(false);
    });
    connect(m_action, &ReaderAction::finished, this, &OpenPrintTagWrite::onReply);
    connect(this, &OpenPrintTagWrite::logMessage, this,
            [this](const QString &text) { m_result.message = text; });
}

bool OpenPrintTagWrite::start(const opt::Request &request, const QString &passwordName)
{
    if (m_running)
        return false;
    m_request = request;
    m_passwordName = passwordName;
    m_result = Result();
    if (m_request.newInstanceUuid.isEmpty())
        m_request.newInstanceUuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QStringList errors = opt::inputErrors(m_request);
    if (!errors.isEmpty()) {
        m_result.code = u"invalid_argument"_s;
        emit logMessage(errors.join(u' '));
        return false;
    }
    if (!request.unprotectOnly && request.protection == TagProtection::Password
        && passwordName.isEmpty()) {
        m_result.code = u"invalid_argument"_s;
        emit logMessage(tr("Choose or create a password first."));
        return false;
    }
    m_running = true;
    m_task = m_connection->processes()->begin(
        request.unprotectOnly ? tr("Remove tag password") : tr("Write OpenPrintTag tag"), false);
    const opt::Request r = m_request;
    const WriteGate::Check check = [r](const Report &report) {
        return r.unprotectOnly ? writecheck::openPrintTagUnprotect(report)
                               : writecheck::openPrintTag(report, r);
    };
    if (!m_gate->start(u"OpenPrintTag"_s, check, [this] { onCleared(); })) {
        m_result.code = u"busy"_s; // the gate logged why
        stop();
        return false;
    }
    return true;
}

void OpenPrintTagWrite::onCleared()
{
    if (!m_running)
        return;
    const Report &report = m_gate->report();
    m_plan = opt::plan(report, m_request);
    m_uid = report.identity.uid;
    m_result.identity = report.identity;
    m_result.main = m_plan.main;
    m_result.aux = m_plan.aux;
    m_result.warnings = m_plan.warnings;
    for (const QString &w : m_plan.warnings)
        emit logMessage(tr("Warning: %1").arg(w));
    askOverwrite();
}

void OpenPrintTagWrite::askOverwrite()
{
    if (!m_plan.overwrite) {
        askLock();
        return;
    }
    const Report &report = m_gate->report();
    QString content = taganalysis::contentName(report.content);
    if (!report.contentDetail.isEmpty())
        content += u" ("_s + report.contentDetail + u')';
    QPointer<OpenPrintTagWrite> self(this);
    m_asker->ask({u"openprinttag-overwrite"_s, Question::Kind::Warning, tr("Overwrite tag"),
                  //: %1 = UID, %2 = content
                  tr("Tag %1 holds other data (%2). OmniSpool sets it up anew for OpenPrintTag; "
                     "the old content is lost. Continue?")
                      .arg(m_uid, content),
                  tr("Overwrite"), {}},
                 [self](bool yes) {
                     if (!self)
                         return;
                     if (yes)
                         self->askLock();
                     else
                         self->fail(u"declined"_s, tr("Cancelled; nothing written."));
                 });
}

void OpenPrintTagWrite::askLock()
{
    if (!m_plan.lock) {
        fetchPasswords();
        return;
    }
    QPointer<OpenPrintTagWrite> self(this);
    m_asker->ask({u"lock-permanent"_s, Question::Kind::Warning, tr("Lock tag permanently"),
                  tr("After writing, the OpenPrintTag data of the tag is locked permanently and "
                     "can never be changed again; only the aux region stays writable. Continue?"),
                  {}, {}},
                 [self](bool yes) {
                     if (!self)
                         return;
                     if (yes)
                         self->fetchPasswords();
                     else
                         self->fail(u"declined"_s, tr("Cancelled; nothing written."));
                 });
}

// Linked, pending, chosen, factory: as for MIFARE Classic
void OpenPrintTagWrite::fetchPasswords()
{
    const opt::Plan &p = m_plan;
    m_new.clear();
    m_try.clear();
    m_authed.clear();
    m_oldNames[0] = m_store->passwordForUid(m_uid);
    m_oldNames[1] = m_store->pendingPasswordForUid(m_uid);
    QStringList names;
    for (const QString &n : {m_oldNames[0], m_oldNames[1], m_passwordName}) {
        if (!n.isEmpty() && !names.contains(n))
            names << n;
    }
    if (p.wasProtected && (p.needsPassword || p.unprotect || p.protect || p.lock)
        && names.isEmpty()) {
        fail(u"password_needed"_s,
             tr("The tag is password-protected. Choose its password and try again."));
        return;
    }
    const bool setsNew = (p.protect || p.lock) && !m_passwordName.isEmpty();
    const bool authNeeded = p.unprotect || p.protect || setsNew
                            || (p.wasProtected && p.needsPassword);
    if (!authNeeded) {
        buildSteps();
        return;
    }
    if (p.wasProtected)
        emit logMessage(
            tr("The tag is password-protected, using password \"%1\".").arg(names.first()));
    fetchKnown(names, {});
}

void OpenPrintTagWrite::fetchKnown(QStringList names, QList<QByteArray> known)
{
    if (!m_running)
        return;
    if (!names.isEmpty()) {
        const QString name = names.takeFirst();
        QPointer<OpenPrintTagWrite> self(this);
        m_fetch(name, [self, name, names, known](bool ok, const NtagPassword &pw,
                                                 const QString &error) mutable {
            if (!self)
                return;
            if (!ok) {
                self->fail(u"password"_s, error);
                return;
            }
            if (name == self->m_passwordName)
                self->m_new = pw.pwd;
            known << pw.pwd;
            self->fetchKnown(names, known);
        });
        return;
    }
    const auto ordered = [this, &known](const QByteArray &factory) {
        QList<QByteArray> all;
        for (const QByteArray &k : m_plan.wasProtected ? known + QList{factory}
                                                        : QList{factory} + known) {
            if (!all.contains(k))
                all << k;
        }
        return all;
    };
    m_readWriteKnown = ordered(FactoryReadWrite);
    m_privacyKnown = ordered(FactoryPrivacy);
    if (!(m_plan.protect || m_plan.lock))
        m_new.clear();
    // Known even if this write stops half way
    if (!m_new.isEmpty() && m_store->contains(m_passwordName))
        m_store->setPendingPasswordForUid(m_uid, m_passwordName);
    buildSteps();
}

void OpenPrintTagWrite::addAuth(quint8 id, const QByteArray &password, Stage stage)
{
    m_steps << Step{tr("Get a random number"), type5::nxpRequest(type5::GetRandomNumber), stage};
    Step set{tr("Send the password"), {}, stage};
    set.passwordId = id;
    set.password = password;
    m_steps << set;
}

void OpenPrintTagWrite::addKnownAuth(quint8 id, Stage stage)
{
    addAuth(id, {}, stage);
    m_steps.last().knownPassword = true;
}

QByteArray OpenPrintTagWrite::known(quint8 id) const
{
    const bool readWrite = id == type5::ReadPassword || id == type5::WritePasswordId;
    return (readWrite ? m_readWriteKnown : m_privacyKnown).value(m_try.value(id));
}

void OpenPrintTagWrite::addWritePassword(quint8 id, const QByteArray &password, Stage stage)
{
    m_steps << Step{tr("Write a new password"),
                    type5::nxpRequest(type5::WritePassword, QByteArray(1, char(id)) + password), stage};
}

// Consecutive blocks, one request each
void OpenPrintTagWrite::addVerify()
{
    QList<int> blocks = m_plan.blocks;
    std::sort(blocks.begin(), blocks.end());
    const bool multiple = m_gate->report().type5.multiple;
    const int size = m_gate->report().type5.blockSize;
    for (int i = 0; i < blocks.size();) {
        int k = i;
        while (multiple && k + 1 < blocks.size() && blocks.at(k + 1) == blocks.at(k) + 1
               && (k + 2 - i) * size <= MaxReadBytes)
            ++k;
        Step s{tr("Read back"), type5::readRequest(blocks.at(i), k - i + 1, k > i, false), Stage::Data};
        s.verifyFirst = blocks.at(i);
        s.verifyCount = k - i + 1;
        m_steps << s;
        i = k + 1;
    }
}

void OpenPrintTagWrite::buildSteps()
{
    if (!m_running)
        return;
    using namespace type5;
    const Report &report = m_gate->report();
    const opt::Plan &p = m_plan;
    m_steps.clear();
    m_step = -1;
    m_written = false;
    m_locked = 0;
    m_skipLast = false;
    const type5::NxpInfo &nxp = report.type5.nxp;
    const QByteArray none = FactoryReadWrite;
    if (p.unprotect) {
        addKnownAuth(ReadPassword, Stage::Prepare);
        addKnownAuth(WritePasswordId, Stage::Prepare);
        m_steps << Step{tr("Remove the page protection"),
                        nxpRequest(ProtectPage, QByteArray(1, char(nxp.pointer)) + '\0'),
                        Stage::Prepare};
        addWritePassword(ReadPassword, none, Stage::Prepare);
        addWritePassword(WritePasswordId, none, Stage::Prepare);
    } else if (p.wasProtected && (p.needsPassword || p.protect)) {
        // Writing needs only the write password: Table 30
        if (p.protect || (nxp.conditions & 0x11))
            addKnownAuth(ReadPassword, Stage::Prepare);
        addKnownAuth(WritePasswordId, Stage::Prepare);
    }
    // AFI and DSFID 0 before locking them
    if (p.initialize || p.lock) {
        // AFI and DSFID 0: technical details 3.3
        if (report.identity.system.afi.size() == 1 && report.identity.system.afi.at(0) != 0)
            m_steps << Step{tr("Set AFI to 0"), QByteArray("\x27\x00", 2), Stage::Optional};
        if (report.identity.dsfid.size() == 1 && report.identity.dsfid.at(0) != 0)
            m_steps << Step{tr("Set DSFID to 0"), QByteArray("\x29\x00", 2), Stage::Optional};
    }
    const int size = report.type5.blockSize;
    if (p.invalidateCc)
        m_steps << Step{tr("Write block %1").arg(0),
                        QByteArray(1, char(WriteSingle)) + char(0) + QByteArray(size, '\0'),
                        Stage::Data};
    for (int i : p.blocks)
        m_steps << Step{tr("Write block %1").arg(i),
                        QByteArray(1, char(WriteSingle)) + char(i) + p.image.mid(i * size, size),
                        Stage::Data};
    addVerify();
    const bool hasNew = !m_new.isEmpty();
    if (p.protect) {
        if (!p.wasProtected) {
            addKnownAuth(ReadPassword, Stage::Protect);
            addKnownAuth(WritePasswordId, Stage::Protect);
        }
        // Always: the tag may hold another one
        if (hasNew) {
            addWritePassword(ReadPassword, m_new, Stage::Protect);
            addWritePassword(WritePasswordId, m_new, Stage::Protect);
            addAuth(ReadPassword, m_new, Stage::Protect);
            addAuth(WritePasswordId, m_new, Stage::Protect);
        }
        // A locked page protection refuses even the same
        if (nxp.pointer != p.auxBlock || nxp.conditions != 0x02)
            m_steps << Step{tr("Protect blocks 0 to %1 against writing").arg(p.auxBlock - 1),
                            nxpRequest(ProtectPage, QByteArray(1, char(p.auxBlock)) + char(0x02)),
                            Stage::Protect};
        Step check{tr("Check the page protection"), nxpRequest(NxpSystemInformation), Stage::Protect};
        check.checkPages = true;
        m_steps << check;
    }
    if (p.lock) {
        for (int i : p.lockBlocks)
            m_steps << Step{tr("Lock block %1").arg(i), QByteArray(1, char(LockBlock)) + char(i),
                            Stage::Protect};
        m_steps << Step{tr("Lock AFI"), QByteArray(1, char(LockAfi)), Stage::Optional}
                << Step{tr("Lock DSFID"), QByteArray(1, char(LockDsfid)), Stage::Optional}
                << Step{tr("Switch EAS off"), nxpRequest(ResetEas), Stage::Optional}
                << Step{tr("Lock EAS"), nxpRequest(LockEas), Stage::Optional};
    }
    // Privacy and destroy last: wrong ones mute
    // Always: a stopped run may have left any
    if ((p.protect || p.lock) && hasNew) {
        for (quint8 id : {PrivacyPassword, DestroyPassword}) {
            addKnownAuth(id, Stage::Last);
            addWritePassword(id, m_new, Stage::Last);
        }
    } else if (p.unprotect) {
        for (quint8 id : {PrivacyPassword, DestroyPassword}) {
            addKnownAuth(id, Stage::Last);
            addWritePassword(id, FactoryPrivacy, Stage::Last);
        }
    }
    if (p.lock && !hasNew)
        m_result.warnings << tr("The privacy and destroy passwords stay as they are; choose a "
                                "password to change them.");
    if (m_steps.isEmpty()) {
        emit logMessage(tr("Tag %1 already holds this data; nothing written.").arg(m_uid));
        succeed();
        return;
    }
    emit logMessage(tr("Keep the tag on the reader until writing is done."));
    next();
}

void OpenPrintTagWrite::next()
{
    if (!m_running)
        return;
    while (++m_step < m_steps.size()) {
        Step &s = m_steps[m_step];
        if (m_skipLast && s.stage == Stage::Last)
            continue;
        m_connection->processes()->setStep(m_task, s.text);
        QJsonObject command;
        if (s.fieldOff) {
            command = {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_FIELD)},
                       {proto::str(SP_KEY_ON), false}};
        } else {
            if (s.passwordId) {
                // XOR with the random number twice: 9.5.3.2
                QByteArray x = s.knownPassword ? known(s.passwordId) : s.password;
                for (int i = 0; i < 4 && m_random.size() == 2; ++i)
                    x[i] = char(x.at(i) ^ m_random.at(i % 2));
                s.data = type5::nxpRequest(type5::SetPassword, QByteArray(1, char(s.passwordId)) + x);
            }
            command = type5::request(m_uid, s.data);
        }
        if (!m_action->start(s.text, command))
            fail(u"busy"_s, {});
        return;
    }
    succeed();
}

void OpenPrintTagWrite::onReply(const QJsonObject &response)
{
    if (!m_running || m_step < 0 || m_step >= m_steps.size())
        return;
    const Step &s = m_steps.at(m_step);
    if (s.fieldOff) {
        m_authed.clear();
        next();
        return;
    }
    const bool ok = response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK);
    const QByteArray data =
        QByteArray::fromHex(response.value(proto::str(SP_KEY_DATA)).toString().toLatin1());
    if (!ok || (s.data.startsWith(char(type5::GetRandomNumber)) && data.size() != 2)) {
        failStep(s, response);
        return;
    }
    if (s.data.startsWith(char(type5::GetRandomNumber)))
        m_random = data;
    if (s.knownPassword && !m_authed.contains(s.passwordId))
        m_authed << s.passwordId;
    const quint8 code = s.data.isEmpty() ? 0 : quint8(s.data.at(0));
    if (code == type5::WritePassword && s.data.size() > 2)
        m_authed.removeAll(quint8(s.data.at(2))); // now the new one
    m_written = m_written || changesTag(code);
    if (s.stage == Stage::Data && code == type5::WriteSingle)
        ++m_result.blocksWritten;
    if (code == type5::LockBlock)
        ++m_locked;
    if (s.verifyFirst >= 0) {
        const int size = m_gate->report().type5.blockSize;
        const QByteArray wanted = m_plan.image.mid(s.verifyFirst * size, s.verifyCount * size);
        if (data != wanted) {
            //: %1 = first block
            fail(u"verify_failed"_s,
                 tr("Block %1 and the following read back other data than written; write the "
                    "tag again.").arg(s.verifyFirst), true);
            return;
        }
    }
    if (s.checkPages) {
        const type5::NxpInfo info = type5::parseNxpInfo(data);
        if (info.pointer != m_plan.auxBlock || info.conditions != 0x02) {
            fail(u"protect_failed"_s,
                 tr("The data is written, but the tag does not report the page protection."));
            return;
        }
    }
    next();
}

// After a wrong password: field off, next candidate
bool OpenPrintTagWrite::tryNextPassword(const Step &step)
{
    const quint8 id = step.passwordId;
    const bool readWrite = id == type5::ReadPassword || id == type5::WritePasswordId;
    const int tries = int((readWrite ? m_readWriteKnown : m_privacyKnown).size());
    if (!step.knownPassword || m_try.value(id) + 1 >= tries)
        return false;
    m_try[id] = m_try.value(id) + 1;
    const QList<Step> rest = m_steps.mid(m_step + 1);
    m_steps = m_steps.mid(0, m_step + 1);
    Step off{tr("Switch the RF field off"), {}, Stage::Optional};
    off.fieldOff = true;
    m_steps << off;
    // The field reset forgets all passwords given
    for (quint8 again : m_authed + QList<quint8>{id})
        addKnownAuth(again, step.stage);
    m_steps << rest;
    emit logMessage(tr("The password does not fit; trying the next known one."));
    return true;
}

void OpenPrintTagWrite::failStep(Step step, const QJsonObject &response)
{
    const QString code = response.isEmpty() ? u"no_answer"_s : ReaderConnection::errorCode(response);
    QString reason = ReaderConnection::errorText(response);
    if (code == proto::str(SP_ERR_TAG_ERROR))
        //: %1 = step, %2 = error code of the tag, hex
        reason = tr("%1: the tag refused (error %2).")
                     .arg(step.text, response.value(proto::str(SP_KEY_TAGCODE)).toString());
    const bool notSent = code == proto::str(SP_ERR_NO_TAG) || code == proto::str(SP_ERR_TAG_MISMATCH);
    // A wrong password mutes the tag: tag_lost
    if (step.passwordId && code == proto::str(SP_ERR_TAG_LOST)) {
        if (tryNextPassword(step)) {
            next();
            return;
        }
        Step off{tr("Switch the RF field off"), {}, Stage::Optional};
        off.fieldOff = true;
        m_steps.insert(m_step + 1, off);
        if (step.stage == Stage::Last) {
            m_skipLast = true;
            m_result.warnings << tr("The privacy and destroy passwords could not be changed.");
            emit logMessage(tr("Warning: %1").arg(m_result.warnings.last()));
            next();
            return;
        }
        m_steps = m_steps.mid(0, m_step + 2);
        m_result.code = u"password_needed"_s;
        m_result.message = tr("The password does not fit this tag.");
        if (m_written || step.stage == Stage::Protect)
            m_result.code = u"protect_failed"_s;
        m_skipLast = false;
        next(); // switches the field off, then ends
        return;
    }
    switch (step.stage) {
    case Stage::Optional:
    case Stage::Last:
        //: %1 = step, %2 = reason
        m_result.warnings << tr("%1 failed: %2").arg(step.text, reason);
        emit logMessage(tr("Warning: %1").arg(m_result.warnings.last()));
        if (step.stage == Stage::Last)
            m_skipLast = true;
        next();
        return;
    case Stage::Prepare:
        if (m_written)
            fail(u"write_failed"_s,
                 tr("Preparing the tag stopped half way; run it again. %1").arg(reason), true);
        else if (notSent)
            fail(code, reason);
        else
            fail(u"write_failed"_s, tr("Preparing the tag failed; no data written. %1").arg(reason));
        return;
    case Stage::Data:
        if (!m_written && notSent)
            fail(code, reason);
        else
            fail(u"write_failed"_s,
                 tr("Writing failed; the tag may be partly written, write it again. %1").arg(reason),
                 true);
        return;
    case Stage::Protect:
        // Sent LOCK BLOCK may have locked
        if (m_plan.lock && (m_locked > 0 || (step.data.startsWith(char(type5::LockBlock)) && !notSent)))
            fail(u"lock_incomplete"_s,
                 tr("The data is written; the permanent lock stopped half way: %1").arg(reason),
                 true);
        else
            fail(u"protect_failed"_s,
                 tr("The data is written, the protection is not: %1 Write the tag again.")
                     .arg(reason));
        return;
    }
}

void OpenPrintTagWrite::succeed()
{
    // A failed password ends here
    if (!m_result.code.isEmpty()) {
        fail(m_result.code, m_result.message);
        return;
    }
    const opt::Plan &p = m_plan;
    m_result.initialized = p.initialize;
    if ((p.protect || p.lock) && !m_new.isEmpty()) {
        if (m_store->contains(m_passwordName)) {
            m_store->setPasswordForUid(m_uid, m_passwordName);
            emit logMessage(tr("Tag protected with password \"%1\" (saved).").arg(m_passwordName));
        } else {
            m_store->clearUid(m_uid);
            emit logMessage(tr("Tag protected with password \"%1\". It is not saved: write down "
                               "its first 8 digits.").arg(m_passwordName));
        }
    } else if (p.unprotect) {
        m_store->clearUid(m_uid);
    }
    // Privacy and destroy unchanged: old name stays known
    if (m_skipLast) {
        for (const QString &name : m_oldNames) {
            if (!name.isEmpty() && name != m_passwordName && m_store->contains(name)) {
                m_store->setPendingPasswordForUid(m_uid, name);
                break;
            }
        }
    }
    if (p.protect)
        m_result.protection = TagProtection::Password;
    else if (p.lock)
        m_result.protection = TagProtection::Lock;
    else if (p.unprotect)
        m_result.protection = TagProtection::None;
    else {
        const QJsonValue now = opt::protectionOf(m_gate->report());
        m_result.protection = now == u"lock"_s       ? TagProtection::Lock
                              : now == u"password"_s ? TagProtection::Password
                                                     : TagProtection::None;
    }
    m_result.message = m_request.unprotectOnly
        //: %1 = UID
        ? tr("Protection of tag %1 removed.").arg(m_uid)
        //: %1 = blocks, %2 = UID
        : tr("OpenPrintTag data written (%1 blocks) and read back, tag %2.")
              .arg(m_result.blocksWritten)
              .arg(m_uid);
    emit logMessage(m_result.message);
    stop();
    emit finished(true);
}

void OpenPrintTagWrite::fail(const QString &code, const QString &text, bool hintAnalyse)
{
    if (!text.isEmpty())
        emit logMessage(text);
    if (hintAnalyse)
        emit hint({Hint::Kind::Analyse, m_uid});
    m_result.code = code.isEmpty() ? u"failed"_s : code;
    if (!text.isEmpty())
        m_result.message = text;
    stop();
    emit finished(false);
}

void OpenPrintTagWrite::stop()
{
    m_running = false;
    m_connection->processes()->end(m_task);
}

#include "passwordstore.h"

#include "corebridge.h"
#include "exportcrypto.h"

#include <OscPasswordExportJson.h>
#include <OscTagKeys.h>

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QSettings>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

const auto NamesKey = "ntag/passwordNames"_L1;
const auto UidGroup = "ntag/uidPassword"_L1;
const auto PendingGroup = "ntag/uidPending"_L1;
const auto KeychainFailed = "password"_L1;

QString secretKey(const QString &name)
{
    return u"ntag-password/"_s + name;
}

QString uidKey(const QString &uid)
{
    return UidGroup + u'/' + uid.toUpper();
}

QString pendingKey(const QString &uid)
{
    return PendingGroup + u'/' + uid.toUpper();
}

QByteArray randomBytes(int count)
{
    QByteArray out(count, '\0');
    for (char &c : out)
        c = char(QRandomGenerator::system()->bounded(256));
    return out;
}

} // namespace

NtagPassword NtagPassword::generate(const QString &name)
{
    const QByteArray drawn = corebridge::toQByteArray(osc::tagkeys::drawPassword(
        [](std::size_t count) { return corebridge::toBytes(randomBytes(int(count))); }));
    return {name, drawn.left(4), drawn.mid(4)};
}

// Fixed PACK: 8 digits give one key B
NtagPassword NtagPassword::fromHex(const QString &name, const QString &digits)
{
    osc::Bytes pwd, pack;
    if (!osc::tagkeys::typedPassword(corebridge::toStd(digits), &pwd, &pack))
        return {};
    return {name, corebridge::toQByteArray(pwd), corebridge::toQByteArray(pack)};
}

QString NtagPassword::digits() const
{
    return QString::fromLatin1((pwd + pack).toHex().toUpper());
}

PasswordStore::PasswordStore(std::unique_ptr<SecretBackend> backend, QObject *parent)
    : QObject(parent)
    , m_backend(std::move(backend))
{
}

PasswordStore::~PasswordStore() = default;

bool PasswordStore::isPersistent() const
{
    return m_backend->isPersistent();
}

QStringList PasswordStore::names() const
{
    // Without system store, remembered names are useless
    if (!isPersistent())
        return m_sessionNames;
    QStringList list = QSettings().value(NamesKey).toStringList();
    list.sort(Qt::CaseInsensitive);
    return list;
}

bool PasswordStore::contains(const QString &name) const
{
    return names().contains(name);
}

void PasswordStore::addUnsaved(const NtagPassword &password)
{
    m_unsaved.insert(password.name, password);
    emit changed();
}

QStringList PasswordStore::takenNames() const
{
    return names() + unsavedNames();
}

void PasswordStore::setNames(const QStringList &names)
{
    if (isPersistent())
        QSettings().setValue(NamesKey, names);
    else
        m_sessionNames = names;
    emit changed();
}

QStringList PasswordStore::linked(const QString &key) const
{
    return isPersistent() ? QSettings().value(key).toStringList() : m_sessionLinks.value(key);
}

bool PasswordStore::setLinked(const QString &key, const QStringList &names)
{
    if (!isPersistent()) {
        if (names.isEmpty())
            m_sessionLinks.remove(key);
        else
            m_sessionLinks.insert(key, names);
        return true;
    }
    QSettings settings;
    if (names.isEmpty())
        settings.remove(key);
    else
        settings.setValue(key, names);
    settings.sync();
    return settings.status() == QSettings::NoError;
}

QStringList PasswordStore::linkedUids(QLatin1StringView group) const
{
    if (isPersistent()) {
        QSettings settings;
        settings.beginGroup(group);
        return settings.childKeys();
    }
    QStringList uids;
    const QString prefix = group + u'/';
    for (const QString &key : m_sessionLinks.keys()) {
        if (key.startsWith(prefix))
            uids << key.mid(prefix.size());
    }
    return uids;
}

QString PasswordStore::nothingToExportText()
{
    return tr("No saved passwords to export.");
}

QString PasswordStore::noMatchText()
{
    return tr("The passwords do not match.");
}

QString PasswordStore::exportedText(const QString &path)
{
    //: %1 = file
    return tr("Tag passwords exported (encrypted): %1").arg(path);
}

QString PasswordStore::importedText(int added, int renamed)
{
    if (renamed == 0)
        //: %1 = new entries
        return tr("Tag passwords imported: %1 new.").arg(added);
    //: %1 = new entries, %2 = of them renamed
    return tr("Tag passwords imported: %1 new, %2 of them renamed (name already used).").arg(added).arg(renamed);
}

void PasswordStore::add(const NtagPassword &password, Done done)
{
    m_errorCode.clear();
    if (!password.isValid()) {
        done(false, tr("Invalid password entry."));
        return;
    }
    if (contains(password.name)) {
        done(false, tr("A password named \"%1\" already exists.").arg(password.name));
        return;
    }
    // The settings may have lost this name
    QPointer<PasswordStore> self(this);
    m_backend->read(secretKey(password.name), [self, password, done](bool found, const QByteArray &data,
                                                                     const QString &error) {
        if (!self)
            return;
        if (!found && error != SecretBackend::notFoundText()) {
            // Unreadable store: never write blindly
            self->m_errorCode = KeychainFailed;
            done(false, tr("Saving in the password store failed: %1").arg(error));
            return;
        }
        const QByteArray secret = password.pwd + password.pack;
        if (found && data != secret) {
            done(false, tr("The system password store already holds another password named \"%1\" "
                           "for OmniSpool. Choose another name; it stays unchanged.")
                            .arg(password.name));
            return;
        }
        self->write(password, done);
    });
}

void PasswordStore::write(const NtagPassword &password, Done done)
{
    QPointer<PasswordStore> self(this);
    m_backend->write(secretKey(password.name), password.pwd + password.pack,
                     [self, password, done](bool ok, const QByteArray &, const QString &error) {
                         if (!ok || !self) {
                             if (self)
                                 self->m_errorCode = KeychainFailed;
                             done(false, tr("Saving in the password store failed: %1").arg(error));
                             return;
                         }
                         self->setNames(self->names() << password.name);
                         done(true, {});
                     });
}

void PasswordStore::fetch(const QString &name, Fetched done)
{
    m_errorCode.clear();
    if (!contains(name)) {
        done(false, {}, tr("No saved password named \"%1\".").arg(name));
        return;
    }
    QPointer<PasswordStore> self(this);
    m_backend->read(secretKey(name), [self, name, done](bool ok, const QByteArray &data,
                                                        const QString &error) {
        if (!ok || data.size() != 6) {
            if (self)
                self->m_errorCode = KeychainFailed;
            done(false, {}, tr("Reading \"%1\" from the password store failed: %2")
                                .arg(name, ok ? tr("invalid entry") : error));
            return;
        }
        done(true, {name, data.left(4), data.mid(4)}, {});
    });
}

void PasswordStore::remove(const QString &name, Done done)
{
    m_errorCode.clear();
    QPointer<PasswordStore> self(this);
    m_backend->remove(secretKey(name), [self, name, done](bool ok, const QByteArray &,
                                                         const QString &error) {
        if (!ok || !self) {
            if (self)
                self->m_errorCode = KeychainFailed;
            done(false, tr("Deleting from the password store failed: %1").arg(error));
            return;
        }
        QStringList list = self->names();
        list.removeAll(name);
        for (const auto group : {UidGroup, PendingGroup}) {
            for (const QString &uid : self->linkedUids(group)) {
                const QString key = group + u'/' + uid;
                QStringList left = self->linked(key);
                if (left.removeAll(name))
                    self->setLinked(key, left);
            }
        }
        self->setNames(list);
        done(true, {});
    });
}

QString PasswordStore::passwordForUid(const QString &uid) const
{
    const QString name = linked(uidKey(uid)).value(0);
    return contains(name) ? name : QString();
}

void PasswordStore::setPasswordForUid(const QString &uid, const QString &name)
{
    setLinked(uidKey(uid), {name});
    setLinked(pendingKey(uid), {});
}

void PasswordStore::clearUid(const QString &uid)
{
    setLinked(uidKey(uid), {});
    setLinked(pendingKey(uid), {});
}

QStringList PasswordStore::pendingPasswordsForUid(const QString &uid) const
{
    QStringList known = linked(pendingKey(uid));
    known.removeIf([this](const QString &name) { return !contains(name); });
    return known;
}

bool PasswordStore::addPendingPasswordForUid(const QString &uid, const QString &name)
{
    QStringList all = linked(pendingKey(uid));
    if (!all.contains(name))
        all << name;
    return setLinked(pendingKey(uid), all);
}

struct PasswordStore::CollectState
{
    ~CollectState() { osc::pwexport::wipe(&content); }
    QStringList names;
    osc::pwexport::Content content;
    Collected done;
};

struct PasswordStore::ImportState
{
    ~ImportState()
    {
        osc::pwexport::wipe(&saved);
        osc::pwexport::wipe(&file);
    }
    QStringList names; // saved ones, to read
    osc::pwexport::Content saved;
    osc::pwexport::Content file;
    osc::pwexport::Merge merge;
    size_t next = 0; // of merge.added
    int renamed = 0;
    Imported done;
};

void PasswordStore::exportTo(const QString &path, const QString &passphrase, Done done, bool forDevice,
                             bool overwrite)
{
    m_errorCode.clear();
    if (!exportcrypto::available()) {
        done(false, exportcrypto::unavailableText());
        return;
    }
    if (forDevice) {
        for (const QString &name : names()) {
            if (const QString problem = deviceNameProblem(name); !problem.isEmpty()) {
                done(false, problem);
                return;
            }
        }
    }
    collect(names(), [path, passphrase, done = std::move(done), forDevice, overwrite](
                         bool ok, const osc::pwexport::Content &content, const QString &problem) {
        if (!ok) {
            done(false, problem);
            return;
        }
        QString error;
        const QByteArray file = exportcrypto::encrypt(corebridge::toQByteArray(osc::pwexport::contentText(content)),
                                                      passphrase, &error, forDevice);
        if (file.isEmpty()) {
            done(false, error);
            return;
        }
        if (!overwrite) {
            // Fails if the file appeared meanwhile
            QFile created(path);
            const bool open = created.open(QIODevice::WriteOnly | QIODevice::NewOnly);
            if (!open || created.write(file) != file.size() || !created.flush()) {
                const QString reason = created.errorString();
                if (open)
                    created.remove();
                done(false, tr("Writing %1 failed: %2").arg(path, reason));
                return;
            }
            done(true, {});
            return;
        }
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly) || out.write(file) != file.size() || !out.commit()) {
            done(false, tr("Writing %1 failed: %2").arg(path, out.errorString()));
            return;
        }
        done(true, {});
    });
}

QString PasswordStore::deviceNameProblem(const QString &name)
{
    return corebridge::toQString(osc::pwexport::deviceNameProblem(corebridge::toStd(name)));
}

QString PasswordStore::typedName()
{
    return u"--password-stdin"_s;
}

QString PasswordStore::nameProblem(const QString &name, const QStringList &taken)
{
    const QStringList all = taken + QStringList{typedName()};
    return corebridge::toQString(
        osc::tagkeys::nameProblem(corebridge::toStd(name.trimmed()), corebridge::toStrings(all)));
}

QString PasswordStore::digitsProblem(const QString &digits)
{
    return corebridge::toQString(osc::tagkeys::digitsProblem(corebridge::toStd(digits)));
}

Question PasswordStore::removeQuestion(const QString &name)
{
    return {u"password-remove"_s, Question::Kind::Question,
            QCoreApplication::translate("NtagProtectionBox", "Delete password"),
            QCoreApplication::translate("NtagProtectionBox", "Delete the saved password \"%1\"? Tags protected with it "
                                                             "can then only be changed if you know the password.")
                .arg(name),
            {}, {}};
}

void PasswordStore::collect(const QStringList &names, Collected done)
{
    auto state = std::make_shared<CollectState>();
    state->names = names;
    state->content.passwords.reserve(size_t(names.size())); // no copies while it grows
    state->done = std::move(done);
    collectNext(state);
}

void PasswordStore::collectNext(std::shared_ptr<CollectState> state)
{
    osc::pwexport::Content &content = state->content;
    // Backend is asynchronous: read one by one
    if (const auto index = qsizetype(content.passwords.size()); index < state->names.size()) {
        QPointer<PasswordStore> self(this);
        fetch(state->names.at(index), [self, state](bool ok, const NtagPassword &pw, const QString &error) {
            if (!ok || !self) {
                state->done(false, {}, error);
                return;
            }
            state->content.passwords.push_back(
                {corebridge::toStd(pw.name), corebridge::toBytes(pw.pwd), corebridge::toBytes(pw.pack)});
            self->collectNext(state);
        });
        return;
    }
    addLinks(state->names, &content);
    state->done(true, content, {});
}

// Tags of these passwords
void PasswordStore::addLinks(const QStringList &names, osc::pwexport::Content *content) const
{
    for (const QString &uid : linkedUids(UidGroup)) {
        if (const QString name = linked(uidKey(uid)).value(0); names.contains(name))
            content->linked.emplace_back(corebridge::toStd(uid), corebridge::toStd(name));
    }
    for (const QString &uid : linkedUids(PendingGroup)) {
        for (const QString &name : pendingPasswordsForUid(uid)) {
            if (names.contains(name))
                content->pending.emplace_back(corebridge::toStd(uid), corebridge::toStd(name));
        }
    }
}

void PasswordStore::importFrom(const QString &path, const QString &passphrase, Imported done)
{
    m_errorCode.clear();
    QFile in(path);
    if (!in.open(QIODevice::ReadOnly)) {
        done(false, 0, 0, tr("Reading %1 failed: %2").arg(path, in.errorString()));
        return;
    }
    QString error;
    const QByteArray plain = exportcrypto::decrypt(in.readAll(), passphrase, &error);
    if (plain.isEmpty()) {
        done(false, 0, 0, error);
        return;
    }
    auto state = std::make_shared<ImportState>();
    const osc::pwexport::State read =
        osc::pwexport::readContent(corebridge::Value(QJsonDocument::fromJson(plain).object()), &state->file);
    if (read != osc::pwexport::State::Ok) {
        done(false, 0, 0, corebridge::toQString(osc::pwexport::stateText(read)));
        return;
    }
    state->names = names();
    state->saved.passwords.reserve(size_t(state->names.size())); // no copies while it grows
    state->done = std::move(done);
    readSaved(state);
}

// Digits of every saved password, one by one
void PasswordStore::readSaved(std::shared_ptr<ImportState> state)
{
    osc::pwexport::Content &saved = state->saved;
    if (saved.passwords.size() == size_t(state->names.size())) {
        addLinks(state->names, &saved);
        for (const QString &name : unsavedNames())
            saved.passwords.push_back({corebridge::toStd(name), {}, {}});
        state->merge = osc::pwexport::merge(saved, state->file);
        osc::pwexport::wipe(&saved);
        importNext(state);
        return;
    }
    const QString name = state->names.at(qsizetype(saved.passwords.size()));
    QPointer<PasswordStore> self(this);
    m_backend->read(secretKey(name), [self, state, name](bool found, const QByteArray &data, const QString &error) {
        if (!self)
            return;
        if (!found && error != SecretBackend::notFoundText()) {
            self->m_errorCode = KeychainFailed;
            state->done(false, 0, 0, tr("Reading \"%1\" from the password store failed: %2").arg(name, error));
            return;
        }
        // Lost digits: only the name is taken
        osc::pwexport::Password password{corebridge::toStd(name), {}, {}};
        if (data.size() == 6) {
            password.pwd = corebridge::toBytes(data.left(4));
            password.pack = corebridge::toBytes(data.mid(4));
        }
        state->saved.passwords.push_back(std::move(password));
        self->readSaved(state);
    });
}

void PasswordStore::importNext(std::shared_ptr<ImportState> state)
{
    if (state->next == state->merge.added.size()) {
        finishImport(state);
        return;
    }
    const osc::pwexport::Merge::Added &added = state->merge.added[state->next];
    const osc::pwexport::Password &password = state->file.passwords[added.index];
    QPointer<PasswordStore> self(this);
    add({corebridge::fromStd(added.name), corebridge::toQByteArray(password.pwd), corebridge::toQByteArray(password.pack)},
        [self, state, renamed = added.renamed](bool ok, const QString &error) {
            if (!ok || !self) {
                state->done(false, int(state->next), state->renamed, error);
                return;
            }
            ++state->next;
            state->renamed += renamed;
            self->importNext(state);
        });
}

void PasswordStore::finishImport(const std::shared_ptr<ImportState> &state)
{
    for (const auto &[uid, name] : state->merge.linked) {
        if (contains(corebridge::fromStd(name)))
            setPasswordForUid(corebridge::fromStd(uid), corebridge::fromStd(name));
    }
    for (const auto &[uid, name] : state->merge.pending) {
        if (contains(corebridge::fromStd(name)))
            addPendingPasswordForUid(corebridge::fromStd(uid), corebridge::fromStd(name));
    }
    state->done(true, int(state->next), state->renamed, {});
}

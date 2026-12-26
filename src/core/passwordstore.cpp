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
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>

using namespace Qt::StringLiterals;

namespace {

const auto NamesKey = "ntag/passwordNames"_L1;
const auto UidGroup = "ntag/uidPassword"_L1;
const auto PendingGroup = "ntag/uidPending"_L1;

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
    static const QRegularExpression hex(u"^([0-9A-Fa-f]{8}|[0-9A-Fa-f]{12})\\z"_s);
    if (!hex.match(digits).hasMatch())
        return {};
    const QByteArray bytes = QByteArray::fromHex(digits.toLatin1());
    return {name, bytes.left(4), bytes.size() == 6 ? bytes.mid(4) : QByteArray(2, '\0')};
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

void PasswordStore::setNames(const QStringList &names)
{
    if (isPersistent())
        QSettings().setValue(NamesKey, names);
    else
        m_sessionNames = names;
    emit changed();
}

QString PasswordStore::nothingToExportText()
{
    return tr("No saved passwords to export.");
}

QString PasswordStore::exportedText(const QString &path)
{
    //: %1 = file
    return tr("NTAG passwords exported (encrypted): %1").arg(path);
}

QString PasswordStore::importedText(int added, int renamed)
{
    if (renamed == 0)
        //: %1 = new entries
        return tr("NTAG passwords imported: %1 new.").arg(added);
    //: %1 = new entries, %2 = of them renamed
    return tr("NTAG passwords imported: %1 new, %2 of them renamed (name already used).").arg(added).arg(renamed);
}

void PasswordStore::add(const NtagPassword &password, Done done)
{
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
                             done(false, tr("Saving in the password store failed: %1").arg(error));
                             return;
                         }
                         self->setNames(self->names() << password.name);
                         done(true, {});
                     });
}

void PasswordStore::fetch(const QString &name, Fetched done)
{
    if (!contains(name)) {
        done(false, {}, tr("No saved password named \"%1\".").arg(name));
        return;
    }
    m_backend->read(secretKey(name), [name, done](bool ok, const QByteArray &data,
                                                  const QString &error) {
        if (!ok || data.size() != 6) {
            done(false, {}, tr("Reading \"%1\" from the password store failed: %2")
                                .arg(name, ok ? tr("invalid entry") : error));
            return;
        }
        done(true, {name, data.left(4), data.mid(4)}, {});
    });
}

void PasswordStore::remove(const QString &name, Done done)
{
    QPointer<PasswordStore> self(this);
    m_backend->remove(secretKey(name), [self, name, done](bool ok, const QByteArray &,
                                                         const QString &error) {
        if (!ok || !self) {
            done(false, tr("Deleting from the password store failed: %1").arg(error));
            return;
        }
        QStringList list = self->names();
        list.removeAll(name);
        QSettings settings;
        for (const auto group : {UidGroup, PendingGroup}) {
            settings.beginGroup(group);
            for (const QString &uid : settings.childKeys()) {
                QStringList left = settings.value(uid).toStringList();
                if (!left.removeAll(name))
                    continue;
                if (left.isEmpty())
                    settings.remove(uid);
                else
                    settings.setValue(uid, left);
            }
            settings.endGroup();
        }
        self->setNames(list);
        done(true, {});
    });
}

QString PasswordStore::passwordForUid(const QString &uid) const
{
    const QString name = QSettings().value(uidKey(uid)).toString();
    return contains(name) ? name : QString();
}

void PasswordStore::setPasswordForUid(const QString &uid, const QString &name)
{
    QSettings settings;
    settings.setValue(uidKey(uid), name);
    settings.remove(pendingKey(uid));
}

void PasswordStore::clearUid(const QString &uid)
{
    QSettings settings;
    settings.remove(uidKey(uid));
    settings.remove(pendingKey(uid));
}

QStringList PasswordStore::pendingPasswordsForUid(const QString &uid) const
{
    QStringList known = QSettings().value(pendingKey(uid)).toStringList();
    known.removeIf([this](const QString &name) { return !contains(name); });
    return known;
}

bool PasswordStore::addPendingPasswordForUid(const QString &uid, const QString &name)
{
    QSettings settings;
    QStringList all = settings.value(pendingKey(uid)).toStringList();
    if (!all.contains(name))
        settings.setValue(pendingKey(uid), all << name);
    settings.sync();
    return settings.status() == QSettings::NoError;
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

void PasswordStore::exportTo(const QString &path, const QString &passphrase, Done done, bool forDevice)
{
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
    collect(names(), [path, passphrase, done = std::move(done), forDevice](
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
    if (osc::pwexport::isDeviceName(corebridge::toStd(name)))
        return {};
    return tr("The display device cannot store the name \"%1\": longer than %2 bytes or with control "
              "characters.").arg(name).arg(osc::pwexport::MaxDeviceName);
}

QString PasswordStore::nameProblem(const QString &name, const QStringList &taken)
{
    if (name.trimmed().isEmpty())
        return QCoreApplication::translate("NewPasswordDialog", "Enter a name.");
    if (taken.contains(name.trimmed()))
        return QCoreApplication::translate("NewPasswordDialog", "This name is already used.");
    return {};
}

QString PasswordStore::digitsProblem(const QString &digits)
{
    const NtagPassword password = NtagPassword::fromHex(u"x"_s, digits);
    if (!password.isValid())
        return QCoreApplication::translate("NewPasswordDialog", "The password needs 12 hex digits; with 8 the last "
                                                                "four count as 0000.");
    if (osc::tagkeys::isFactoryPwd(corebridge::toBytes(password.pwd)))
        return QCoreApplication::translate("NewPasswordDialog", "Tags come with the password FFFFFFFF; it protects "
                                                                "nothing. Choose other digits.");
    return {};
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
    QSettings settings;
    settings.beginGroup(UidGroup);
    for (const QString &uid : settings.childKeys()) {
        if (const QString name = settings.value(uid).toString(); names.contains(name))
            content->linked.emplace_back(corebridge::toStd(uid), corebridge::toStd(name));
    }
    settings.endGroup();
    settings.beginGroup(PendingGroup);
    for (const QString &uid : settings.childKeys()) {
        for (const QString &name : pendingPasswordsForUid(uid)) {
            if (names.contains(name))
                content->pending.emplace_back(corebridge::toStd(uid), corebridge::toStd(name));
        }
    }
    settings.endGroup();
}

void PasswordStore::importFrom(const QString &path, const QString &passphrase, Imported done)
{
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
    switch (osc::pwexport::readContent(corebridge::Value(QJsonDocument::fromJson(plain).object()), &state->file)) {
    case osc::pwexport::State::Ok:
        break;
    case osc::pwexport::State::Foreign:
        done(false, 0, 0, corebridge::toQString(osc::pwexport::stateText(osc::pwexport::State::Foreign)));
        return;
    default:
        done(false, 0, 0, tr("The password export contains an invalid entry."));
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

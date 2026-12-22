#include "passwordstore.h"

#include "corebridge.h"
#include "exportcrypto.h"

#include <OscPasswordExportJson.h>

#include <QFile>
#include <QHash>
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
    return {name, randomBytes(4), randomBytes(2)};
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
    // Ohne Systemspeicher sind gemerkte Namen wertlos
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

QString PasswordStore::uniqueName(const QString &name, const QStringList &taken)
{
    return corebridge::fromStd(osc::pwexport::uniqueName(corebridge::toStd(name), corebridge::toStrings(taken)));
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
    QList<NtagPassword> entries;
    qsizetype index = 0;
    osc::pwexport::Links linked;
    osc::pwexport::Links pending;
    QHash<QString, QString> renamed;
    int added = 0;
    int renamedCount = 0;
    Imported done;
};

void PasswordStore::exportTo(const QString &path, const QString &passphrase, Done done, bool forDevice)
{
    if (!exportcrypto::available()) {
        done(false, tr("This build has no encryption support (libsodium)."));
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
    // Backend arbeitet asynchron: Eintraege nacheinander lesen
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
    QSettings settings;
    settings.beginGroup(UidGroup);
    for (const QString &uid : settings.childKeys()) {
        if (const QString name = settings.value(uid).toString(); state->names.contains(name))
            content.linked.emplace_back(corebridge::toStd(uid), corebridge::toStd(name));
    }
    settings.endGroup();
    settings.beginGroup(PendingGroup);
    for (const QString &uid : settings.childKeys()) {
        for (const QString &name : pendingPasswordsForUid(uid)) {
            if (state->names.contains(name))
                content.pending.emplace_back(corebridge::toStd(uid), corebridge::toStd(name));
        }
    }
    settings.endGroup();
    state->done(true, content, {});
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
    osc::pwexport::Content content;
    switch (osc::pwexport::readContent(corebridge::Value(QJsonDocument::fromJson(plain).object()), &content)) {
    case osc::pwexport::State::Ok:
        break;
    case osc::pwexport::State::Foreign:
        done(false, 0, 0, tr("The file is not an OmniSpool password export."));
        return;
    default:
        done(false, 0, 0, tr("The password export contains an invalid entry."));
        return;
    }
    auto state = std::make_shared<ImportState>();
    for (const osc::pwexport::Password &p : content.passwords)
        state->entries.append({corebridge::fromStd(p.name), corebridge::toQByteArray(p.pwd), corebridge::toQByteArray(p.pack)});
    state->linked = std::move(content.linked);
    state->pending = std::move(content.pending);
    state->done = std::move(done);
    importNext(state);
}

void PasswordStore::importNext(std::shared_ptr<ImportState> state)
{
    if (state->index == state->entries.size()) {
        finishImport(state);
        return;
    }
    const NtagPassword pw = state->entries.at(state->index++);
    // Same name, or renamed by an earlier import: uniqueName()
    static const QRegularExpression number(u"^ \\([0-9]+\\)\\z"_s);
    QStringList known;
    for (const QString &name : names()) {
        if (name == pw.name)
            known.prepend(name);
        else if (name.startsWith(pw.name) && number.match(name.mid(pw.name.size())).hasMatch())
            known << name;
    }
    importUnlessKnown(state, pw, known);
}

void PasswordStore::importUnlessKnown(std::shared_ptr<ImportState> state, const NtagPassword &password, QStringList names)
{
    if (names.isEmpty()) {
        importAs(state, password, uniqueName(password.name, this->names()));
        return;
    }
    const QString name = names.takeFirst();
    QPointer<PasswordStore> self(this);
    fetch(name, [self, state, password, names, name](bool ok, const NtagPassword &existing, const QString &) {
        if (!self)
            return;
        if (!ok || existing.pwd != password.pwd || existing.pack != password.pack) {
            self->importUnlessKnown(state, password, names);
            return;
        }
        if (name != password.name)
            state->renamed.insert(password.name, name);
        self->importNext(state);
    });
}

void PasswordStore::importAs(std::shared_ptr<ImportState> state, const NtagPassword &password, const QString &name)
{
    NtagPassword entry = password;
    entry.name = name;
    QPointer<PasswordStore> self(this);
    add(entry, [self, state, name, original = password.name](bool ok, const QString &error) {
        if (!ok || !self) {
            state->done(false, state->added, state->renamedCount, error);
            return;
        }
        ++state->added;
        if (name != original) {
            ++state->renamedCount;
            state->renamed.insert(original, name);
        }
        self->importNext(state);
    });
}

void PasswordStore::finishImport(const std::shared_ptr<ImportState> &state)
{
    const auto nameOf = [&state](const std::string &text) {
        const QString original = corebridge::fromStd(text);
        return state->renamed.value(original, original);
    };
    for (const auto &[id, text] : state->linked) {
        const QString uid = corebridge::fromStd(id), name = nameOf(text), linked = passwordForUid(uid);
        if (!contains(name) || linked == name)
            continue;
        // Which one is right shows the tag
        if (linked.isEmpty() && pendingPasswordsForUid(uid).isEmpty())
            setPasswordForUid(uid, name);
        else
            addPendingPasswordForUid(uid, name);
    }
    for (const auto &[id, text] : state->pending) {
        const QString uid = corebridge::fromStd(id), name = nameOf(text);
        if (contains(name) && passwordForUid(uid) != name)
            addPendingPasswordForUid(uid, name);
    }
    state->done(true, state->added, state->renamedCount, {});
}

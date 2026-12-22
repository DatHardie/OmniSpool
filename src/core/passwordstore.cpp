#include "passwordstore.h"

#include "exportcrypto.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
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
const auto ExportFormat = "omnispool-ntag-passwords"_L1;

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
    QString candidate = name;
    for (int i = 2; taken.contains(candidate); ++i)
        candidate = u"%1 (%2)"_s.arg(name).arg(i);
    return candidate;
}

struct PasswordStore::ExportState
{
    QString path;
    QString passphrase;
    QStringList names;
    QList<NtagPassword> collected;
    Done done;
};

struct PasswordStore::ImportState
{
    QList<NtagPassword> entries;
    qsizetype index = 0;
    QJsonObject uids;
    QHash<QString, QString> renamed;
    int added = 0;
    int renamedCount = 0;
    Imported done;
};

void PasswordStore::exportTo(const QString &path, const QString &passphrase, Done done)
{
    if (!exportcrypto::available()) {
        done(false, tr("This build has no encryption support (libsodium)."));
        return;
    }
    auto state = std::make_shared<ExportState>();
    state->path = path;
    state->passphrase = passphrase;
    state->names = names();
    state->done = std::move(done);
    exportNext(state);
}

void PasswordStore::exportNext(std::shared_ptr<ExportState> state)
{
    // Backend arbeitet asynchron: Eintraege nacheinander lesen
    if (state->collected.size() < state->names.size()) {
        QPointer<PasswordStore> self(this);
        fetch(state->names.at(state->collected.size()),
              [self, state](bool ok, const NtagPassword &pw, const QString &error) {
                  if (!ok || !self) {
                      state->done(false, error);
                      return;
                  }
                  state->collected.append(pw);
                  self->exportNext(state);
              });
        return;
    }
    QJsonArray passwords;
    for (const NtagPassword &pw : std::as_const(state->collected)) {
        passwords.append(QJsonObject{{u"name"_s, pw.name},
                                     {u"pwd"_s, QString::fromLatin1(pw.pwd.toHex().toUpper())},
                                     {u"pack"_s, QString::fromLatin1(pw.pack.toHex().toUpper())}});
    }
    QJsonObject uids;
    QSettings settings;
    settings.beginGroup(UidGroup);
    for (const QString &uid : settings.childKeys()) {
        if (state->names.contains(settings.value(uid).toString()))
            uids.insert(uid, settings.value(uid).toString());
    }
    const QJsonObject plain{{u"format"_s, ExportFormat}, {u"version"_s, 1},
                            {u"passwords"_s, passwords}, {u"uids"_s, uids}};
    QString error;
    const QByteArray file = exportcrypto::encrypt(
        QJsonDocument(plain).toJson(QJsonDocument::Compact), state->passphrase, &error);
    if (file.isEmpty()) {
        state->done(false, error);
        return;
    }
    QSaveFile out(state->path);
    if (!out.open(QIODevice::WriteOnly) || out.write(file) != file.size() || !out.commit()) {
        state->done(false, tr("Writing %1 failed: %2").arg(state->path, out.errorString()));
        return;
    }
    state->done(true, {});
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
    const QJsonObject root = QJsonDocument::fromJson(plain).object();
    if (root.value(u"format").toString() != ExportFormat) {
        done(false, 0, 0, tr("The file is not an OmniSpool password export."));
        return;
    }
    auto state = std::make_shared<ImportState>();
    for (const QJsonValue &v : root.value(u"passwords").toArray()) {
        const QJsonObject o = v.toObject();
        const NtagPassword pw{o.value(u"name").toString().trimmed(),
                              QByteArray::fromHex(o.value(u"pwd").toString().toLatin1()),
                              QByteArray::fromHex(o.value(u"pack").toString().toLatin1())};
        if (!pw.isValid()) {
            done(false, 0, 0, tr("The password export contains an invalid entry."));
            return;
        }
        state->entries.append(pw);
    }
    state->uids = root.value(u"uids").toObject();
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
    QPointer<PasswordStore> self(this);
    const auto store = [self, state](const NtagPassword &entry, const QString &original) {
        self->add(entry, [self, state, entry, original](bool ok, const QString &error) {
            if (!ok || !self) {
                state->done(false, state->added, state->renamedCount, error);
                return;
            }
            ++state->added;
            if (entry.name != original) {
                ++state->renamedCount;
                state->renamed.insert(original, entry.name);
            }
            self->importNext(state);
        });
    };
    if (!contains(pw.name)) {
        store(pw, pw.name);
        return;
    }
    // Nichts ueberschreiben: anderes Passwort bekommt neuen Namen
    fetch(pw.name, [self, state, pw, store](bool ok, const NtagPassword &existing, const QString &) {
        if (!self)
            return;
        if (ok && existing.pwd == pw.pwd && existing.pack == pw.pack) {
            self->importNext(state);
            return;
        }
        NtagPassword copy = pw;
        copy.name = uniqueName(pw.name, self->names());
        store(copy, pw.name);
    });
}

void PasswordStore::finishImport(const std::shared_ptr<ImportState> &state)
{
    for (auto it = state->uids.begin(); it != state->uids.end(); ++it) {
        const QString original = it.value().toString();
        const QString name = state->renamed.value(original, original);
        const QString linked = passwordForUid(it.key());
        if (!contains(name) || linked == name)
            continue;
        // Which one is right shows the tag
        if (linked.isEmpty() && pendingPasswordsForUid(it.key()).isEmpty())
            setPasswordForUid(it.key(), name);
        else
            addPendingPasswordForUid(it.key(), name);
    }
    state->done(true, state->added, state->renamedCount, {});
}

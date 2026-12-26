#include "core/corebridge.h"
#include "core/exportcrypto.h"
#include "core/passwordstore.h"
#include "core/passwordtransfer.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "fakeserial.h"
#include "loopbackdevice.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <functional>
#include <memory>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

// QSKIP leaves only the function it is in
#define REQUIRE_CRYPTO() \
    do { \
        if (!exportcrypto::available()) \
            QSKIP("Build without libsodium"); \
    } while (false)

namespace {

class PersistentBackend : public MemorySecretBackend
{
public:
    bool isPersistent() const override { return true; }
};

// Like the system keychain: persistent and asynchronous
class AsyncPersistentBackend : public MemorySecretBackend
{
public:
    bool isPersistent() const override { return true; }
    void read(const QString &key, Done done) override
    {
        QTimer::singleShot(0, [this, key, done] { MemorySecretBackend::read(key, done); });
    }
    void write(const QString &key, const QByteArray &data, Done done) override
    {
        QTimer::singleShot(0, [this, key, data, done] { MemorySecretBackend::write(key, data, done); });
    }
};

class FailingBackend : public MemorySecretBackend
{
public:
    bool isPersistent() const override { return true; }
    void write(const QString &, const QByteArray &, Done done) override
    {
        done(false, {}, u"locked keyring"_s);
    }
};

// The keychain asks the user before it answers
class HoldingBackend : public MemorySecretBackend
{
public:
    bool hold = false;
    std::function<void()> waiting;
    void read(const QString &key, Done done) override
    {
        if (hold)
            waiting = [this, key, done] { MemorySecretBackend::read(key, done); };
        else
            MemorySecretBackend::read(key, done);
    }
};

struct Result
{
    bool finished = false;
    bool ok = false;
    QString error;
    NtagPassword password;
    int added = -1;
    int renamed = -1;
};

// The display: takes lines, answers the last
class FakeDisplay
{
public:
    explicit FakeDisplay(bool withCommand = true, bool atPort = false)
    {
        QJsonArray cmds{u"ping"_s, u"select"_s};
        if (withCommand)
            cmds.append(u"pwdsave"_s);
        const QByteArray ready =
            QJsonDocument(QJsonObject{{u"status"_s, u"ready"_s}, {u"device"_s, u"OmniSpool"_s},
                                      {u"mcu"_s, u"ESP32-S3"_s}, {u"fw"_s, 1016},
                                      {u"proto"_s, SP_PROTOCOL_VERSION}, {u"maxline"_s, 300},
                                      {u"cmds"_s, cmds}}).toJson(QJsonDocument::Compact) + '\n';
#ifdef Q_OS_LINUX
        if (atPort) {
            serial = std::make_unique<FakeSerial>();
            if (!connection.open(serial->name()) || !serial->feed(ready)
                || !QTest::qWaitFor([this] { return connection.readerInfo().isValid() && !connection.isBusy(); }))
                qWarning("pseudo terminal: no reader");
            serial->takeWritten();
            return;
        }
#else
        Q_UNUSED(atPort)
#endif
        connection.attachDevice(&device);
        device.feed(ready);
        device.takeWritten();
    }
    // The device disappears, the connection notices it
    void unplug()
    {
#ifdef Q_OS_LINUX
        serial->unplug();
#endif
    }
    // Next line of the transfer; empty: none
    QJsonObject line()
    {
        for (int i = 0; i < 100 && !written.endsWith('\n'); ++i) {
            QTest::qWait(1);
            written += device.takeWritten();
#ifdef Q_OS_LINUX
            if (serial)
                written += serial->takeWritten();
#endif
        }
        const QJsonObject o = QJsonDocument::fromJson(std::exchange(written, {})).object();
        id = o.value(u"id"_s);
        return o;
    }
    void answer(QJsonObject reply)
    {
        reply.insert(u"id"_s, id);
        reply.insert(u"cmd"_s, u"pwdsave"_s);
        device.feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
    }
#ifdef Q_OS_LINUX
    std::unique_ptr<FakeSerial> serial; // instead of device
#endif
    LoopbackDevice device;
    ReaderConnection connection;
    QByteArray written;
    QJsonValue id;
};

} // namespace

class TestPasswordStore : public QObject
{
    Q_OBJECT

private slots:
    void transfer();
    void transferFails_data();
    void transferFails();
    void transferRefused();
    void transferLosesReader_data();
    void transferLosesReader();
    void transferTooMany();
    void initTestCase();
    void init();
    void generate();
    void addFetchRemove();
    void addRejects();
    void fromHex_data();
    void fromHex();
    void addKeepsUnknownEntry();
    void addNeedsReadableStore();
    void pendingPassword();
    void uidMapping();
    void sessionOnlyBackendKeepsNamesOutOfSettings();
    void persistentAsyncBackend();
    void failingBackend();
    void exportImportRoundTrip();
    void importKeepsExistingEntries();
    void newOnes();
    void importLostEntry();
    void importAvoidsReservedNames();
    void importNeedsReadableStore();
    void importRejects();
    void exportRejectsShortPassphrase();
    void exportKeepsFile();
    void exportWithoutCryptoFails();
    void importFirstFormat();
    void exportForDevice();
    void exportForDeviceRejects();

private:
    static NtagPassword pw(const char *name, const char *pwd, const char *pack);
    static Result add(PasswordStore &store, const NtagPassword &p);
    static Result fetch(PasswordStore &store, const QString &name);
    static Result exportTo(PasswordStore &store, const QString &path, const QString &pass, bool forDevice = false);
    static Result importFrom(PasswordStore &store, const QString &path, const QString &pass);

    QTemporaryDir m_dir;
};

NtagPassword TestPasswordStore::pw(const char *name, const char *pwd, const char *pack)
{
    return {QString::fromUtf8(name), QByteArray::fromHex(pwd), QByteArray::fromHex(pack)};
}

Result TestPasswordStore::add(PasswordStore &store, const NtagPassword &p)
{
    Result r;
    store.add(p, [&r](bool ok, const QString &error) {
        r.finished = true;
        r.ok = ok;
        r.error = error;
    });
    if (!QTest::qWaitFor([&r] { return r.finished; }, 2000))
        r.error = u"timeout"_s;
    return r;
}

Result TestPasswordStore::fetch(PasswordStore &store, const QString &name)
{
    Result r;
    store.fetch(name, [&r](bool ok, const NtagPassword &p, const QString &error) {
        r.finished = true;
        r.ok = ok;
        r.error = error;
        r.password = p;
    });
    if (!QTest::qWaitFor([&r] { return r.finished; }, 2000))
        r.error = u"timeout"_s;
    return r;
}

Result TestPasswordStore::exportTo(PasswordStore &store, const QString &path, const QString &pass, bool forDevice)
{
    Result r;
    store.exportTo(path, pass, [&r](bool ok, const QString &error) {
        r.finished = true;
        r.ok = ok;
        r.error = error;
    }, forDevice);
    if (!QTest::qWaitFor([&r] { return r.finished; }, 30000))
        r.error = u"timeout"_s;
    return r;
}

Result TestPasswordStore::importFrom(PasswordStore &store, const QString &path, const QString &pass)
{
    Result r;
    store.importFrom(path, pass, [&r](bool ok, int added, int renamed, const QString &error) {
        r.finished = true;
        r.ok = ok;
        r.added = added;
        r.renamed = renamed;
        r.error = error;
    });
    if (!QTest::qWaitFor([&r] { return r.finished; }, 30000))
        r.error = u"timeout"_s;
    return r;
}

void TestPasswordStore::initTestCase()
{
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"PasswordStoreTest"_s);
}

void TestPasswordStore::init()
{
    QSettings().clear();
}

void TestPasswordStore::generate()
{
    const NtagPassword a = NtagPassword::generate(u"a"_s);
    const NtagPassword b = NtagPassword::generate(u"b"_s);
    QVERIFY(a.isValid());
    QCOMPARE(a.pwd.size(), 4);
    QCOMPARE(a.pack.size(), 2);
    QVERIFY(a.pwd + a.pack != b.pwd + b.pack);
    QVERIFY(!NtagPassword::generate(u"  "_s).isValid());
}

void TestPasswordStore::addFetchRemove()
{
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    QVERIFY(add(store, pw("Regal", "11223344", "AABB")).ok);
    QVERIFY(add(store, pw("Werkstatt", "55667788", "CCDD")).ok);
    QCOMPARE(store.names(), (QStringList{u"Regal"_s, u"Werkstatt"_s}));

    Result r = fetch(store, u"Regal"_s);
    QVERIFY(r.ok);
    QCOMPARE(r.password.pwd, QByteArray::fromHex("11223344"));
    QCOMPARE(r.password.pack, QByteArray::fromHex("AABB"));
    r = fetch(store, u"Keller"_s);
    QVERIFY(!r.ok);
    QVERIFY(r.error.contains(u"Keller"_s));

    store.setPasswordForUid(u"04aa"_s, u"Regal"_s);
    bool removed = false;
    store.remove(u"Regal"_s, [&removed](bool ok, const QString &) { removed = ok; });
    QVERIFY(removed);
    QCOMPARE(store.names(), QStringList{u"Werkstatt"_s});
    QVERIFY(store.passwordForUid(u"04AA"_s).isEmpty());
    QVERIFY(!fetch(store, u"Regal"_s).ok);
}

void TestPasswordStore::addRejects()
{
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    QVERIFY(!add(store, pw("kurz", "112233", "AABB")).ok);
    QVERIFY(!add(store, pw("pack", "11223344", "AA")).ok);
    QVERIFY(!add(store, pw("", "11223344", "AABB")).ok);
    QVERIFY(add(store, pw("x", "11223344", "AABB")).ok);
    const Result dup = add(store, pw("x", "99999999", "0000"));
    QVERIFY(!dup.ok);
    QVERIFY(dup.error.contains(u"already exists"_s));
    QCOMPARE(fetch(store, u"x"_s).password.pwd, QByteArray::fromHex("11223344"));
}

void TestPasswordStore::fromHex_data()
{
    QTest::addColumn<QString>("digits");
    QTest::addColumn<QString>("secret"); // empty: invalid
    QTest::newRow("12 digits") << u"a1B2c3D4e5F6"_s << u"A1B2C3D4E5F6"_s;
    QTest::newRow("8 digits: fixed PACK") << u"A1B2C3D4"_s << u"A1B2C3D40000"_s;
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("7 digits") << u"A1B2C3D"_s << QString();
    QTest::newRow("10 digits") << u"A1B2C3D4E5"_s << QString();
    QTest::newRow("13 digits") << u"A1B2C3D4E5F60"_s << QString();
    QTest::newRow("no hex") << u"A1B2C3D4E5FG"_s << QString();
    QTest::newRow("line break") << u"A1B2C3D4\n"_s << QString();
}

// Written down digits give the same key
void TestPasswordStore::fromHex()
{
    QFETCH(QString, digits);
    QFETCH(QString, secret);
    const NtagPassword pw = NtagPassword::fromHex(u"x"_s, digits);
    QCOMPARE(pw.isValid(), !secret.isEmpty());
    if (secret.isEmpty())
        return;
    QCOMPARE(pw.digits(), secret);
    const NtagPassword again = NtagPassword::fromHex(u"y"_s, digits);
    QCOMPARE(again.pwd + again.pack, pw.pwd + pw.pack);
    const NtagPassword random = NtagPassword::generate(u"z"_s);
    QCOMPARE(NtagPassword::fromHex(u"z"_s, random.digits()).pack, random.pack);
}

// Settings lost, system store kept
void TestPasswordStore::addKeepsUnknownEntry()
{
    auto backend = std::make_unique<AsyncPersistentBackend>();
    AsyncPersistentBackend *raw = backend.get();
    const QByteArray old = QByteArray::fromHex("010203040506");
    raw->MemorySecretBackend::write(u"ntag-password/Shelf"_s, old, [](bool, const QByteArray &, const QString &) {});
    PasswordStore store(std::move(backend));
    QVERIFY(!store.contains(u"Shelf"_s));
    Result r;
    const auto done = [&r](bool ok, const QString &error) { r = {true, ok, error, {}, -1, -1}; };
    store.add(NtagPassword::fromHex(u"Shelf"_s, u"A1B2C3D4E5F6"_s), done);
    QTRY_VERIFY(r.finished);
    QVERIFY(!r.ok);
    QVERIFY2(r.error.contains(u"already holds another password named \"Shelf\""_s), qPrintable(r.error));
    QVERIFY(!store.contains(u"Shelf"_s));
    QByteArray kept;
    raw->MemorySecretBackend::read(u"ntag-password/Shelf"_s,
                                   [&kept](bool, const QByteArray &data, const QString &) { kept = data; });
    QCOMPARE(kept, old);
    // The same password again: known from now on
    r = {};
    store.add(NtagPassword::fromHex(u"Shelf"_s, u"010203040506"_s), done);
    QTRY_VERIFY(r.finished);
    QVERIFY2(r.ok, qPrintable(r.error));
    QVERIFY(store.contains(u"Shelf"_s));
}

class UnreadableBackend : public MemorySecretBackend
{
public:
    bool isPersistent() const override { return true; }
    void read(const QString &, Done done) override { done(false, {}, u"access denied"_s); }
    void write(const QString &, const QByteArray &, Done done) override
    {
        ++writes;
        done(true, {}, {});
    }
    int writes = 0;
};

void TestPasswordStore::addNeedsReadableStore()
{
    auto backend = std::make_unique<UnreadableBackend>();
    const UnreadableBackend *raw = backend.get();
    PasswordStore store(std::move(backend));
    Result r;
    store.add(NtagPassword::fromHex(u"Shelf"_s, u"A1B2C3D4E5F6"_s),
              [&r](bool ok, const QString &error) { r = {true, ok, error, {}, -1, -1}; });
    QVERIFY(r.finished);
    QVERIFY(!r.ok);
    QVERIFY(r.error.contains(u"access denied"_s));
    QCOMPARE(store.errorCode(), u"password"_s);
    QCOMPARE(raw->writes, 0); // might replace an entry
}

void TestPasswordStore::pendingPassword()
{
    PasswordStore store(std::make_unique<PersistentBackend>());
    for (const QString &name : {u"Old"_s, u"New"_s, u"Newer, 2"_s})
        store.add(NtagPassword::generate(name), [](bool ok, const QString &) { QVERIFY(ok); });
    const QString uid = u"3a1c6dae"_s;
    QVERIFY(store.pendingPasswordsForUid(uid).isEmpty());
    store.setPasswordForUid(uid, u"Old"_s);
    QVERIFY(store.addPendingPasswordForUid(uid, u"New"_s));
    QCOMPARE(store.passwordForUid(u"3A1C6DAE"_s), u"Old"_s); // both stay known
    QCOMPARE(store.pendingPasswordsForUid(u"3A1C6DAE"_s), QStringList{u"New"_s});
    // Stopped twice: every one stays known
    QVERIFY(store.addPendingPasswordForUid(uid, u"Newer, 2"_s));
    QVERIFY(store.addPendingPasswordForUid(uid, u"New"_s));
    QCOMPARE(store.pendingPasswordsForUid(uid), (QStringList{u"New"_s, u"Newer, 2"_s}));
    QVERIFY(store.addPendingPasswordForUid(uid, u"unknown"_s));
    QCOMPARE(store.pendingPasswordsForUid(uid).size(), 2);
    store.remove(u"New"_s, [](bool ok, const QString &) { QVERIFY(ok); });
    QCOMPARE(store.pendingPasswordsForUid(uid), QStringList{u"Newer, 2"_s});
    store.setPasswordForUid(uid, u"Newer, 2"_s); // the write succeeded
    QVERIFY(store.pendingPasswordsForUid(uid).isEmpty());
    store.addPendingPasswordForUid(uid, u"Old"_s);
    store.clearUid(uid);
    QVERIFY(store.pendingPasswordsForUid(uid).isEmpty());
    // Settings not writable
#ifdef Q_OS_UNIX
    if (::geteuid() != 0) {
        const QString readOnly = m_dir.filePath(u"readonly"_s);
        QVERIFY(QDir().mkpath(readOnly));
        QVERIFY(QFile::setPermissions(readOnly, QFile::ReadOwner | QFile::ExeOwner));
        const auto restore = qScopeGuard([&] {
            QFile::setPermissions(readOnly, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
            QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
        });
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, readOnly);
        QVERIFY(!store.addPendingPasswordForUid(uid, u"Old"_s));
    }
#endif
    // Single name, as saved before
    QSettings().setValue(u"ntag/uidPending/3A1C6DAE"_s, u"Old"_s);
    QCOMPARE(store.pendingPasswordsForUid(uid), QStringList{u"Old"_s});
    store.remove(u"Old"_s, [](bool ok, const QString &) { QVERIFY(ok); });
    QVERIFY(store.pendingPasswordsForUid(uid).isEmpty());
}

void TestPasswordStore::uidMapping()
{
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    QVERIFY(add(store, pw("Regal", "11223344", "AABB")).ok);
    store.setPasswordForUid(u"04a1b2"_s, u"Regal"_s);
    QCOMPARE(store.passwordForUid(u"04A1B2"_s), u"Regal"_s);
    store.setPasswordForUid(u"04FFFF"_s, u"gibtsnicht"_s);
    QVERIFY(store.passwordForUid(u"04FFFF"_s).isEmpty());
    store.clearUid(u"04A1B2"_s);
    QVERIFY(store.passwordForUid(u"04A1B2"_s).isEmpty());
}

void TestPasswordStore::sessionOnlyBackendKeepsNamesOutOfSettings()
{
    {
        PasswordStore store(std::make_unique<MemorySecretBackend>());
        QVERIFY(!store.isPersistent());
        QVERIFY(add(store, pw("a", "11223344", "AABB")).ok);
        QCOMPARE(store.names(), QStringList{u"a"_s});
        store.setPasswordForUid(u"04aa"_s, u"a"_s);
        QVERIFY(store.addPendingPasswordForUid(u"04bb"_s, u"a"_s));
        QCOMPARE(store.passwordForUid(u"04AA"_s), u"a"_s);
        QCOMPARE(store.pendingPasswordsForUid(u"04BB"_s), QStringList{u"a"_s});
    }
    QVERIFY(QSettings().allKeys().isEmpty());
    PasswordStore again(std::make_unique<MemorySecretBackend>());
    QVERIFY(again.names().isEmpty());
    // Another password of that name: not the tag's
    QVERIFY(add(again, pw("a", "55667788", "CCDD")).ok);
    QVERIFY(again.passwordForUid(u"04AA"_s).isEmpty());
    QVERIFY(again.pendingPasswordsForUid(u"04BB"_s).isEmpty());
}

void TestPasswordStore::persistentAsyncBackend()
{
    PasswordStore store(std::make_unique<AsyncPersistentBackend>());
    QVERIFY(store.isPersistent());
    bool called = false;
    store.add(pw("a", "11223344", "AABB"), [&called](bool, const QString &) { called = true; });
    QVERIFY(!called); // only in the event loop
    QTRY_VERIFY(called);
    QCOMPARE(QSettings().value(u"ntag/passwordNames"_s).toStringList(), QStringList{u"a"_s});
    QCOMPARE(fetch(store, u"a"_s).password.pack, QByteArray::fromHex("AABB"));
    // The tags are known after a restart, too
    store.setPasswordForUid(u"04aa"_s, u"a"_s);
    QVERIFY(store.addPendingPasswordForUid(u"04bb"_s, u"a"_s));
    const PasswordStore again(std::make_unique<AsyncPersistentBackend>());
    QCOMPARE(again.passwordForUid(u"04AA"_s), u"a"_s);
    QCOMPARE(again.pendingPasswordsForUid(u"04BB"_s), QStringList{u"a"_s});
}

void TestPasswordStore::failingBackend()
{
    PasswordStore store(std::make_unique<FailingBackend>());
    const Result r = add(store, pw("a", "11223344", "AABB"));
    QVERIFY(!r.ok);
    QVERIFY(r.error.contains(u"locked keyring"_s));
    QCOMPARE(store.errorCode(), u"password"_s);
    // Not the keychain's fault
    QVERIFY(!add(store, pw(" ", "11223344", "AABB")).ok);
    QCOMPARE(store.errorCode(), QString());
    QVERIFY(store.names().isEmpty());
}

void TestPasswordStore::exportImportRoundTrip()
{
    REQUIRE_CRYPTO();
    const QString file = m_dir.filePath(u"export.json"_s);
    {
        PasswordStore store(std::make_unique<AsyncPersistentBackend>());
        QVERIFY(add(store, pw("Regal", "11223344", "AABB")).ok);
        QVERIFY(add(store, pw("Werkstatt", "55667788", "CCDD")).ok);
        store.setPasswordForUid(u"04AA"_s, u"Regal"_s);
        const Result r = exportTo(store, file, u"geheim-123"_s);
        QVERIFY2(r.ok, qPrintable(r.error));
    }
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray content = f.readAll();
    QVERIFY(!content.contains("11223344"));
    QVERIFY(!content.contains("Regal"));
    QCOMPARE(QJsonDocument::fromJson(content).object().value(u"kdf").toString(), u"argon2id13"_s);

    QSettings().clear();
    PasswordStore fresh(std::make_unique<AsyncPersistentBackend>());
    const Result r = importFrom(fresh, file, u"geheim-123"_s);
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(r.added, 2);
    QCOMPARE(r.renamed, 0);
    QCOMPARE(fresh.names(), (QStringList{u"Regal"_s, u"Werkstatt"_s}));
    QCOMPARE(fetch(fresh, u"Werkstatt"_s).password.pwd, QByteArray::fromHex("55667788"));
    QCOMPARE(fresh.passwordForUid(u"04AA"_s), u"Regal"_s);

    // Second import: everything is there already
    const Result again = importFrom(fresh, file, u"geheim-123"_s);
    QVERIFY(again.ok);
    QCOMPARE(again.added, 0);
}

void TestPasswordStore::importKeepsExistingEntries()
{
    REQUIRE_CRYPTO();
    const QString file = m_dir.filePath(u"conflict.json"_s);
    {
        PasswordStore source(std::make_unique<MemorySecretBackend>());
        QVERIFY(add(source, pw("Regal", "11223344", "AABB")).ok);
        source.setPasswordForUid(u"04AA"_s, u"Regal"_s);
        source.setPasswordForUid(u"04BB"_s, u"Regal"_s);
        source.setPasswordForUid(u"04CC"_s, u"Regal"_s);
        QVERIFY(exportTo(source, file, u"geheim-123"_s).ok);
    }
    QSettings().clear();
    PasswordStore target(std::make_unique<MemorySecretBackend>());
    QVERIFY(add(target, pw("Regal", "99999999", "0000")).ok);
    target.setPasswordForUid(u"04AA"_s, u"Regal"_s);
    target.addPendingPasswordForUid(u"04CC"_s, u"Regal"_s);
    const Result r = importFrom(target, file, u"geheim-123"_s);
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(r.added, 1);
    QCOMPARE(r.renamed, 1);
    QCOMPARE(target.names(), (QStringList{u"Regal"_s, u"Regal (2)"_s}));
    QCOMPARE(fetch(target, u"Regal"_s).password.pwd, QByteArray::fromHex("99999999"));
    QCOMPARE(fetch(target, u"Regal (2)"_s).password.pwd, QByteArray::fromHex("11223344"));
    QCOMPARE(target.passwordForUid(u"04AA"_s), u"Regal"_s);     // not overwritten
    QCOMPARE(target.passwordForUid(u"04BB"_s), u"Regal (2)"_s); // new, renamed
    // Changed elsewhere: both are tried
    QCOMPARE(target.pendingPasswordsForUid(u"04AA"_s), QStringList{u"Regal (2)"_s});
    QVERIFY(target.pendingPasswordsForUid(u"04BB"_s).isEmpty());
    QCOMPARE(target.pendingPasswordsForUid(u"04CC"_s), (QStringList{u"Regal"_s, u"Regal (2)"_s}));
    QVERIFY(target.passwordForUid(u"04CC"_s).isEmpty());
    // Imported again: the renamed one is known
    target.clearUid(u"04BB"_s);
    const Result again = importFrom(target, file, u"geheim-123"_s);
    QVERIFY2(again.ok, qPrintable(again.error));
    QCOMPARE(again.added, 0);
    QCOMPARE(again.renamed, 0);
    QCOMPARE(target.names(), (QStringList{u"Regal"_s, u"Regal (2)"_s}));
    QCOMPARE(target.passwordForUid(u"04BB"_s), u"Regal (2)"_s);
    // The other "Regal" deleted: still known
    bool removed = false;
    target.remove(u"Regal"_s, [&removed](bool ok, const QString &) { removed = ok; });
    QVERIFY(removed);
    QCOMPARE(importFrom(target, file, u"geheim-123"_s).added, 0);
    QCOMPARE(target.names(), QStringList{u"Regal (2)"_s});
    QVERIFY(target.pendingPasswordsForUid(u"04BB"_s).isEmpty());
    // Same digits, unrelated names: added if free
    QSettings().clear();
    PasswordStore other(std::make_unique<MemorySecretBackend>());
    for (const char *name : {"Alt", "Regal x", "Regal (2) alt", "Regalbrett (2)"})
        QVERIFY(add(other, pw(name, "11223344", "AABB")).ok);
    const Result third = importFrom(other, file, u"geheim-123"_s);
    QCOMPARE(third.added, 1);
    QCOMPARE(third.renamed, 0);
    QCOMPARE(other.passwordForUid(u"04BB"_s), u"Regal"_s);
    // Name taken: no second copy, tags get it
    QSettings().clear();
    PasswordStore taken(std::make_unique<MemorySecretBackend>());
    QVERIFY(add(taken, pw("Alt", "11223344", "AABB")).ok);
    QVERIFY(add(taken, pw("Regal", "99999999", "0000")).ok);
    const Result fourth = importFrom(taken, file, u"geheim-123"_s);
    QVERIFY(fourth.ok);
    QCOMPARE(fourth.added, 0);
    QCOMPARE(fourth.renamed, 0);
    QCOMPARE(taken.names(), (QStringList{u"Alt"_s, u"Regal"_s}));
    QCOMPARE(taken.passwordForUid(u"04BB"_s), u"Alt"_s);
}

void TestPasswordStore::newOnes()
{
    const QStringList taken{u"Shelf"_s};
    QVERIFY(PasswordStore::nameProblem(u"Box"_s, taken).isEmpty());
    for (const QString &name : {u""_s, u"  "_s, u"Shelf"_s, u" Shelf "_s, PasswordStore::typedName()})
        QVERIFY2(!PasswordStore::nameProblem(name, taken).isEmpty(), qPrintable(name));
    for (const QString &digits : {u"11223344"_s, u"112233445566"_s, u"FFFFFFFE"_s, u"00000000FFFF"_s})
        QVERIFY2(PasswordStore::digitsProblem(digits).isEmpty(), qPrintable(digits));
    for (const QString &digits : {u""_s, u"1122334"_s, u"1122334455"_s, u"1122334455667"_s, u"GG223344"_s,
                                  u"FFFFFFFF"_s, u"ffffffff0000"_s, u"FFFFFFFF1234"_s})
        QVERIFY2(!PasswordStore::digitsProblem(digits).isEmpty(), qPrintable(digits));
    QCOMPARE(PasswordStore::removeQuestion(u"Shelf"_s).id, u"password-remove"_s);
    QVERIFY(PasswordStore::removeQuestion(u"Shelf"_s).text.contains(u"\"Shelf\""_s));
}

// The keychain lost the digits of a name
void TestPasswordStore::importLostEntry()
{
    REQUIRE_CRYPTO();
    const QString file = m_dir.filePath(u"lost.json"_s);
    {
        PasswordStore source(std::make_unique<MemorySecretBackend>());
        QVERIFY(add(source, pw("Regal", "11223344", "AABB")).ok);
        QVERIFY(exportTo(source, file, u"geheim-123"_s).ok);
    }
    auto backend = std::make_unique<MemorySecretBackend>();
    MemorySecretBackend *raw = backend.get();
    PasswordStore target(std::move(backend));
    QVERIFY(add(target, pw("Regal", "11223344", "AABB")).ok);
    raw->remove(u"ntag-password/Regal"_s, [](bool ok, const QByteArray &, const QString &) { QVERIFY(ok); });
    const Result r = importFrom(target, file, u"geheim-123"_s);
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(r.added, 1);
    QCOMPARE(r.renamed, 1);
    QCOMPARE(target.names(), (QStringList{u"Regal"_s, u"Regal (2)"_s}));
}

// A tab holds a password with that name
void TestPasswordStore::importAvoidsReservedNames()
{
    REQUIRE_CRYPTO();
    const QString file = m_dir.filePath(u"reserved.json"_s);
    {
        PasswordStore source{std::make_unique<MemorySecretBackend>()};
        for (const QString &name : {u"Shelf"_s, u"Box"_s})
            source.add({name, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")}, [](bool, const QString &) {});
        source.add({u"Other"_s, QByteArray::fromHex("55667788"), QByteArray::fromHex("CCDD")}, [](bool, const QString &) {});
        QVERIFY(exportTo(source, file, u"geheim-123"_s).ok);
    }
    PasswordStore target{std::make_unique<MemorySecretBackend>()};
    QVERIFY(!target.unsaved(u"Other"_s).isValid());
    QSignalSpy changed(&target, &PasswordStore::changed);
    const NtagPassword other = NtagPassword::fromHex(u"Other"_s, u"99887766EEFF"_s);
    target.addUnsaved(other);
    target.addUnsaved(other);
    QCOMPARE(changed.size(), 2);
    QCOMPARE(target.unsaved(u"Other"_s).digits(), other.digits());
    QCOMPARE(target.takenNames(), QStringList{u"Other"_s});
    QVERIFY(!target.contains(u"Other"_s));
    const Result r = importFrom(target, file, u"geheim-123"_s);
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(r.renamed, 1);
    QVERIFY(!target.contains(u"Other"_s));
    QVERIFY(target.contains(u"Other (2)"_s));
}

void TestPasswordStore::importNeedsReadableStore()
{
    REQUIRE_CRYPTO();
    const QString file = m_dir.filePath(u"unreadable.json"_s);
    {
        PasswordStore source(std::make_unique<MemorySecretBackend>());
        QVERIFY(add(source, pw("Regal", "11223344", "AABB")).ok);
        QVERIFY(exportTo(source, file, u"geheim-123"_s).ok);
    }
    QSettings().setValue(u"ntag/passwordNames"_s, QStringList{u"Shelf"_s});
    auto backend = std::make_unique<UnreadableBackend>();
    const UnreadableBackend *raw = backend.get();
    PasswordStore target(std::move(backend));
    const Result r = importFrom(target, file, u"geheim-123"_s);
    QVERIFY(!r.ok);
    QCOMPARE(r.added, 0);
    QVERIFY2(r.error.contains(u"access denied"_s), qPrintable(r.error));
    QCOMPARE(target.names(), QStringList{u"Shelf"_s});
    QCOMPARE(raw->writes, 0);
}

void TestPasswordStore::importRejects()
{
    REQUIRE_CRYPTO();
    const QString file = m_dir.filePath(u"reject.json"_s);
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    QVERIFY(add(store, pw("a", "11223344", "AABB")).ok);
    QVERIFY(exportTo(store, file, u"richtig-123"_s).ok);

    Result r = importFrom(store, file, u"falsch-1234"_s);
    QVERIFY(!r.ok);
    QVERIFY2(r.error.contains(u"Wrong export password"_s), qPrintable(r.error));

    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadOnly));
    QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    const auto writeVariant = [this](const QString &name, const QJsonObject &obj) {
        const QString path = m_dir.filePath(name);
        QFile out(path);
        if (out.open(QIODevice::WriteOnly))
            out.write(QJsonDocument(obj).toJson());
        return path;
    };
    QByteArray cipher = QByteArray::fromBase64(o.value(u"ciphertext").toString().toLatin1());
    cipher[0] = char(cipher.at(0) ^ 0x01);
    QJsonObject tampered = o;
    tampered.insert(u"ciphertext"_s, QString::fromLatin1(cipher.toBase64()));
    r = importFrom(store, writeVariant(u"tampered.json"_s, tampered), u"richtig-123"_s);
    QVERIFY(!r.ok);

    QJsonObject hugeMemory = o;
    hugeMemory.insert(u"memlimit"_s, 64.0 * 1024 * 1024 * 1024);
    r = importFrom(store, writeVariant(u"huge.json"_s, hugeMemory), u"richtig-123"_s);
    QVERIFY(!r.ok);
    QVERIFY2(r.error.contains(u"damaged"_s), qPrintable(r.error));

    r = importFrom(store, writeVariant(u"foreign.json"_s, QJsonObject{{u"x"_s, 1}}),
                   u"richtig-123"_s);
    QVERIFY(!r.ok);
    QVERIFY2(r.error.contains(u"not an OmniSpool"_s), qPrintable(r.error));

    r = importFrom(store, m_dir.filePath(u"gibtsnicht.json"_s), u"richtig-123"_s);
    QVERIFY(!r.ok);
    QCOMPARE(store.names(), QStringList{u"a"_s});
}

void TestPasswordStore::exportRejectsShortPassphrase()
{
    REQUIRE_CRYPTO();
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    const QString file = m_dir.filePath(u"short.json"_s);
    const Result r = exportTo(store, file, u"1234567"_s);
    QVERIFY(!r.ok);
    QVERIFY(r.error.contains(u"8"_s));
    QVERIFY(!QFile::exists(file));
}

void TestPasswordStore::exportKeepsFile()
{
    REQUIRE_CRYPTO();
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    QVERIFY(add(store, pw("a", "11223344", "AABB")).ok);
    const QString file = m_dir.filePath(u"kept.json"_s);
    const auto exported = [&](bool overwrite) {
        bool ok = false;
        store.exportTo(file, u"geheim-123"_s, [&ok](bool success, const QString &) { ok = success; }, false, overwrite);
        return ok;
    };
    QVERIFY(exported(false));
    QVERIFY(QFile::resize(file, 0));
    QVERIFY(!exported(false));
    QCOMPARE(QFileInfo(file).size(), qint64(0));
    QCOMPARE(store.errorCode(), QString());
    QVERIFY(exported(true));
    QVERIFY(QFileInfo(file).size() > 0);
}

void TestPasswordStore::exportWithoutCryptoFails()
{
    if (exportcrypto::available())
        QSKIP("Build with libsodium");
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    QVERIFY(add(store, pw("a", "11223344", "AABB")).ok);
    const QString file = m_dir.filePath(u"nocrypto.json"_s);
    const Result r = exportTo(store, file, u"geheim-123"_s);
    QVERIFY(!r.ok);
    QVERIFY2(r.error.contains(u"libsodium"_s), qPrintable(r.error));
    QVERIFY(!QFile::exists(file));
    QVERIFY(!importFrom(store, file, u"geheim-123"_s).ok);
}

// Made with PyNaCl, not with this code
void TestPasswordStore::importFirstFormat()
{
    REQUIRE_CRYPTO();
    const char *cipher =
        "tR+cFUpk8h2+kIALuWSxk6nH3F7c9g+H4q3NeR4BahvLqbTJB7CHvQpbAIY+fYwcXEZDDlWUV/8k"
        "K428q7c1f6BmuLgK6KlpCTe5laXMzbx/5f4DMzi5r78/77msOOt2OkFcytyTm7g1x8gJ4PirdRCY"
        "cVN+O/4JKUgfD8XOdLwR/KZx7dxkt91s6VytyhsuIEj0MBANMQ/j+dakyQ==";
    const QJsonObject o{{u"format"_s, u"omnispool-ntag-passwords-encrypted"_s}, {u"version"_s, 1},
                        {u"kdf"_s, u"argon2id13"_s}, {u"opslimit"_s, 3}, {u"memlimit"_s, 268435456},
                        {u"salt"_s, u"AAECAwQFBgcICQoLDA0ODw=="_s},
                        {u"nonce"_s, u"ZGVmZ2hpamtsbW5vcHFyc3R1dnd4eXp7"_s},
                        {u"ciphertext"_s, QLatin1StringView(cipher)}};
    const QString file = m_dir.filePath(u"first.json"_s);
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QJsonDocument(o).toJson());
    f.close();
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    const Result r = importFrom(store, file, u"correct horse"_s);
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(r.added, 1);
    QCOMPARE(fetch(store, u"Regal ü"_s).password.digits(), u"11223344AABB"_s);
    QCOMPARE(store.passwordForUid(u"04AA"_s), u"Regal ü"_s);
}

void TestPasswordStore::exportForDevice()
{
    REQUIRE_CRYPTO();
    const QString file = m_dir.filePath(u"device.json"_s);
    {
        PasswordStore store(std::make_unique<MemorySecretBackend>());
        QVERIFY(add(store, pw("Regal", "11223344", "AABB")).ok);
        QVERIFY(add(store, pw("Neu", "55667788", "CCDD")).ok);
        store.setPasswordForUid(u"04AA"_s, u"Regal"_s);
        store.addPendingPasswordForUid(u"04AA"_s, u"Neu"_s);
        store.addPendingPasswordForUid(u"04BB"_s, u"Neu"_s);
        store.addPendingPasswordForUid(u"04BB"_s, u"Regal"_s);
        QVERIFY(exportTo(store, file, u"twelve chars"_s, true).ok);
    }
    QFile f(file);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QByteArray text = f.readAll();
    const QJsonObject o = QJsonDocument::fromJson(text).object();
    QCOMPARE(o.value(u"opslimit").toInt(), 5);
    QCOMPARE(o.value(u"memlimit").toInt(), 7 * 1024 * 1024);
    // The device accepts it, a normal one not
    osc::JsonObject json;
    osc::pwexport::File parsed;
    QVERIFY(corebridge::parseJsonObject(corebridge::toBytes(text), &json));
    QVERIFY(osc::pwexport::readFile(json, osc::pwexport::Device.memory, &parsed) == osc::pwexport::State::Ok);
    osc::jsonInsert(&json, "memlimit", osc::jsonNumber(osc::pwexport::Computer.memory));
    QVERIFY(osc::pwexport::readFile(json, osc::pwexport::Device.memory, &parsed)
            == osc::pwexport::State::TooMuchMemory);
    QSettings().clear();
    PasswordStore fresh(std::make_unique<MemorySecretBackend>());
    const Result r = importFrom(fresh, file, u"twelve chars"_s);
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(r.added, 2);
    QCOMPARE(fresh.passwordForUid(u"04AA"_s), u"Regal"_s);
    QCOMPARE(fresh.pendingPasswordsForUid(u"04AA"_s), QStringList{u"Neu"_s});
    QCOMPARE(fresh.passwordForUid(u"04BB"_s), QString());
    QCOMPARE(fresh.pendingPasswordsForUid(u"04BB"_s), (QStringList{u"Neu"_s, u"Regal"_s}));
}

void TestPasswordStore::exportForDeviceRejects()
{
    REQUIRE_CRYPTO();
    PasswordStore store(std::make_unique<MemorySecretBackend>());
    const QString file = m_dir.filePath(u"rejected.json"_s);
    QVERIFY(add(store, pw("Regal", "11223344", "AABB")).ok);
    for (const QString &pass : {u"eleven char"_s, u"zwölf Zeichen"_s, u"twelve chars\t"_s, QString(129, u'x')}) {
        const Result r = exportTo(store, file, pass, true);
        QVERIFY(!r.ok);
        QVERIFY2(r.error.contains(u"12 to 128 characters"_s), qPrintable(r.error));
        QVERIFY(exportcrypto::passphraseProblem(pass, false).isEmpty());
    }
    // 64 bytes fit, 65 do not
    const QByteArray longest = QByteArray(62, 'x') + "ü";
    QVERIFY(add(store, pw(longest.constData(), "11223344", "AABB")).ok);
    QVERIFY(exportTo(store, file, u"twelve chars"_s, true).ok);
    QVERIFY(QFile::remove(file));
    QVERIFY(add(store, pw(("x" + longest).constData(), "11223344", "AABB")).ok);
    const Result r = exportTo(store, file, u"twelve chars"_s, true);
    QVERIFY(!r.ok);
    QVERIFY2(r.error.contains(u"cannot store the name \"xx"_s), qPrintable(r.error));
    QVERIFY(!QFile::exists(file));
    QVERIFY(exportTo(store, file, u"twelve chars"_s).ok);
}

// One line per tag; the last one asks
void TestPasswordStore::transfer()
{
    QSettings().clear();
    PasswordStore store(std::make_unique<AsyncPersistentBackend>());
    for (const auto &[name, digits] : {std::pair{u"Regal"_s, u"11223344AABB"_s}, {u"Kiste Ä"_s, u"55667788CCDD"_s},
                                       {u"Geheim"_s, u"99999999EEEE"_s}}) {
        store.add(NtagPassword::fromHex(name, digits), [](bool, const QString &) {});
        QTRY_VERIFY(store.contains(name));
    }
    store.setPasswordForUid(u"04A1B2C3D4E5F6"_s, u"Regal"_s);
    store.setPasswordForUid(u"1B4EF15D"_s, u"Geheim"_s);
    store.addPendingPasswordForUid(u"04A1B2C3D4E5F7"_s, u"Regal"_s);
    store.addPendingPasswordForUid(u"04A1B2C3D4E5F7"_s, u"Geheim"_s);
    FakeDisplay display;
    PasswordTransfer transfer(&display.connection, &store);
    int finished = 0;
    bool good = false;
    connect(&transfer, &PasswordTransfer::finished, this, [&](bool ok) { ++finished; good = ok; });
    QString error;
    QVERIFY2(transfer.start({u"Regal"_s, u"Kiste Ä"_s}, &error), qPrintable(error));
    QVERIFY(transfer.isRunning());
    QVERIFY(!transfer.start({u"Regal"_s}, &error)); // one at a time
    const auto expected = [](int index, const QString &name, const QString &pwd, const QString &pack,
                             const QString &uid, bool last) {
        QJsonObject o{{u"cmd"_s, u"pwdsave"_s}, {u"index"_s, index}, {u"count"_s, 3}, {u"name"_s, name},
                      {u"pwd"_s, pwd}, {u"pack"_s, pack}};
        if (!uid.isEmpty())
            o.insert(u"uid"_s, uid);
        if (last)
            o.insert(u"timeout"_s, 60000);
        return o;
    };
    const auto next = [&display] {
        QJsonObject o = display.line();
        o.remove(u"id"_s);
        return o;
    };
    QCOMPARE(next(), expected(0, u"Regal"_s, u"11223344"_s, u"AABB"_s, u"04A1B2C3D4E5F6"_s, false));
    display.answer({{u"status"_s, u"ok"_s}, {u"index"_s, 0}});
    QCOMPARE(next(), expected(1, u"Regal"_s, u"11223344"_s, u"AABB"_s, u"04A1B2C3D4E5F7"_s, false));
    display.answer({{u"status"_s, u"ok"_s}, {u"index"_s, 1}});
    QCOMPARE(next(), expected(2, u"Kiste Ä"_s, u"55667788"_s, u"CCDD"_s, {}, true));
    QCOMPARE(finished, 0);
    QVERIFY(display.connection.isTaskRunning());
    display.answer({{u"status"_s, u"ok"_s}, {u"added"_s, 2}, {u"renamed"_s, 1}});
    QCOMPARE(finished, 1);
    QVERIFY(good && !transfer.isRunning());
    QVERIFY(!display.connection.isTaskRunning());
    QCOMPARE(transfer.result().count, 2);
    QCOMPARE(transfer.result().added, 2);
    QCOMPARE(transfer.result().renamed, 1);
    QVERIFY(display.line().isEmpty());
}

void TestPasswordStore::transferFails_data()
{
    // Line with the error, or what happens instead
    // -1: closed, -2: no reply, -3: unplugged
    QTest::addColumn<int>("at");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("message");
    QTest::addColumn<QString>("logged"); // by the connection; empty: nothing
    QTest::newRow("in use") << 0 << u"busy"_s << u"on its own screen"_s << QString();
    QTest::newRow("no card") << 0 << u"no_storage"_s << u"could not save it: No card"_s << QString();
    QTest::newRow("declined") << 1 << u"not_accepted"_s << u"nothing was saved"_s << QString();
    QTest::newRow("withdrawn") << 1 << u"cancelled"_s << u"No card"_s << u"Reader error: No card"_s;
    QTest::newRow("without a code") << 0 << u"failed"_s << u"No card"_s << u"Reader error: No card"_s;
    QTest::newRow("no reply") << -2 << u"no_answer"_s << u"did not answer"_s << u"Timeout: Send passwords"_s;
    QTest::newRow("disconnected") << -1 << u"no_answer"_s << ReaderConnection::lostText() << QString();
#ifdef Q_OS_LINUX
    QTest::newRow("unplugged") << -3 << u"no_answer"_s << ReaderConnection::lostText() << u"Reader disconnected: "_s;
#endif
}

void TestPasswordStore::transferFails()
{
    QFETCH(int, at);
    QFETCH(QString, code);
    QFETCH(QString, message);
    QFETCH(QString, logged);
    QSettings().clear();
    PasswordStore store(std::make_unique<AsyncPersistentBackend>());
    for (const QString &name : {u"A"_s, u"B"_s}) {
        store.add(NtagPassword::generate(name), [](bool, const QString &) {});
        QTRY_VERIFY(store.contains(name));
    }
    FakeDisplay display(true, at == -3);
    PasswordTransfer transfer(&display.connection, &store);
    int finished = 0;
    connect(&transfer, &PasswordTransfer::finished, this, [&](bool ok) { finished += ok ? 100 : 1; });
    QSignalSpy log(&display.connection, &ReaderConnection::logMessage);
    if (at == -2)
        display.connection.setTimeout(20);
    QString error;
    QVERIFY(transfer.start({u"A"_s, u"B"_s}, &error));
    for (int i = 0; i < at; ++i) {
        QVERIFY(!display.line().isEmpty());
        display.answer({{u"status"_s, u"ok"_s}, {u"index"_s, i}});
    }
    QVERIFY(!display.line().isEmpty());
    if (at == -1)
        display.connection.close();
    else if (at == -3)
        display.unplug();
    else if (code == u"failed"_s)
        display.answer({{u"status"_s, u"error"_s}, {u"message"_s, u"No card"_s}});
    else if (at >= 0)
        display.answer({{u"status"_s, u"error"_s}, {u"code"_s, code}, {u"message"_s, u"No card"_s}});
    QTRY_COMPARE(finished, 1);
    QCOMPARE(transfer.result().code, code);
    QVERIFY2(transfer.result().message.contains(message), qPrintable(transfer.result().message));
    // One of the two tells it, never both
    QCOMPARE(transfer.result().logged, !logged.isEmpty() || at == -1); // closed: the main window
    QCOMPARE(log.size(), logged.isEmpty() ? 0 : 1);
    QVERIFY(logged.isEmpty() || log.first().first().toString().startsWith(logged));
    QVERIFY(!display.connection.isTaskRunning());
    QVERIFY(display.line().isEmpty());
}

// Before anything leaves the PC
void TestPasswordStore::transferRefused()
{
    QSettings().clear();
    PasswordStore store(std::make_unique<AsyncPersistentBackend>());
    const QString tooLong(65, u'x');
    for (const QString &name : {u"A"_s, tooLong}) {
        store.add(NtagPassword::generate(name), [](bool, const QString &) {});
        QTRY_VERIFY(store.contains(name));
    }
    QString error;
    {
        FakeDisplay other(false);
        QVERIFY(!PasswordTransfer::isSupported(other.connection.readerInfo()));
        PasswordTransfer transfer(&other.connection, &store);
        QVERIFY(!transfer.start({u"A"_s}, &error));
        QCOMPARE(error, PasswordTransfer::notSupportedMessage());
        QVERIFY(other.line().isEmpty());
    }
    FakeDisplay display;
    QVERIFY(PasswordTransfer::isSupported(display.connection.readerInfo()));
    PasswordTransfer transfer(&display.connection, &store);
    int finished = 0;
    connect(&transfer, &PasswordTransfer::finished, this, [&] { ++finished; });
    QVERIFY(!transfer.start({}, &error));
    QVERIFY(!transfer.start({u"A"_s, tooLong}, &error));
    QVERIFY(error.contains(tooLong));
    const int token = display.connection.processes()->begin(u"Other"_s);
    QVERIFY(!transfer.start({u"A"_s}, &error));
    QVERIFY(error.contains(u"Other"_s));
    display.connection.processes()->end(token);
    QVERIFY(display.line().isEmpty());
    QCOMPARE(finished, 0);
    // A lost entry of the keychain
    QVERIFY(transfer.start({u"A"_s, u"Gone"_s}, &error));
    QTRY_COMPARE(finished, 1);
    QCOMPARE(transfer.result().code, u"password"_s);
    QVERIFY(display.line().isEmpty());
    // Closed while the password store works
    QVERIFY(transfer.start({u"A"_s}, &error));
    display.connection.close();
    QCOMPARE(finished, 2);
    QCOMPARE(transfer.result().code, u"no_answer"_s);
    QVERIFY(!display.connection.isTaskRunning());
    QVERIFY(display.line().isEmpty());
    QCOMPARE(finished, 2);
    QVERIFY(!transfer.start({u"A"_s}, &error));
    QCOMPARE(error, u"Connect to the reader first."_s);
}

void TestPasswordStore::transferLosesReader_data()
{
    QTest::addColumn<bool>("unplugged"); // false: disconnected by the user
    QTest::newRow("disconnected") << false;
#ifdef Q_OS_LINUX
    QTest::newRow("unplugged") << true;
#endif
}

// While the keychain asks the user
void TestPasswordStore::transferLosesReader()
{
    QFETCH(bool, unplugged);
    QSettings().clear();
    auto backend = std::make_unique<HoldingBackend>();
    HoldingBackend *keychain = backend.get();
    PasswordStore store(std::move(backend));
    store.add(NtagPassword::generate(u"A"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store.contains(u"A"_s));
    FakeDisplay display(true, unplugged);
    PasswordTransfer transfer(&display.connection, &store);
    int finished = 0;
    connect(&transfer, &PasswordTransfer::finished, this, [&](bool ok) { finished += ok ? 100 : 1; });
    QSignalSpy log(&display.connection, &ReaderConnection::logMessage);
    keychain->hold = true;
    QString error;
    QVERIFY2(transfer.start({u"A"_s}, &error), qPrintable(error));
    QVERIFY(bool(keychain->waiting));
    if (unplugged)
        display.unplug();
    else
        display.connection.close();
    QTRY_COMPARE(finished, 1);
    QCOMPARE(transfer.result().code, u"no_answer"_s);
    QCOMPARE(transfer.result().message, ReaderConnection::lostText());
    // Told by the connection or the main window
    QVERIFY(transfer.result().logged);
    QCOMPARE(log.size(), unplugged ? 1 : 0);
    QVERIFY(!unplugged || log.first().first().toString().startsWith(u"Reader disconnected: "_s));
    // The late answer sends nothing
    keychain->waiting();
    QCOMPARE(finished, 1);
    QVERIFY(display.line().isEmpty());
}

void TestPasswordStore::transferTooMany()
{
    QSettings().clear();
    PasswordStore store(std::make_unique<AsyncPersistentBackend>());
    store.add(NtagPassword::generate(u"A"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store.contains(u"A"_s));
    for (int i = 0; i < 512; ++i)
        store.setPasswordForUid(u"04A1B2C3D4%1"_s.arg(i, 4, 16, QChar(u'0')), u"A"_s);
    FakeDisplay display;
    PasswordTransfer transfer(&display.connection, &store);
    int finished = 0;
    connect(&transfer, &PasswordTransfer::finished, this, [&] { ++finished; });
    QString error;
    QVERIFY(transfer.start({u"A"_s}, &error));
    QTRY_COMPARE(finished, 1);
    QVERIFY(transfer.result().message.contains(u"512 of 511"_s));
    QVERIFY(display.line().isEmpty());
    store.clearUid(u"04A1B2C3D40000"_s);
    QVERIFY(transfer.start({u"A"_s}, &error));
    QCOMPARE(display.line().value(u"count"_s).toInt(), 511);
}

QTEST_GUILESS_MAIN(TestPasswordStore)
#include "tst_passwordstore.moc"

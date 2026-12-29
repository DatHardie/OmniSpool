#include "fakedevice.h"
#include "fakewifi.h"

#include <OsdSecrets.h>
#include <OsdWifi.h>

#include <QTest>

#include <string>
#include <vector>

using namespace Qt::StringLiterals;
using fakedevice::FakeCard;
using fakewifi::FakeRadio;
using fakewifi::FakeVault;
using osd::Secrets;
using osd::Wifi;
using osd::WifiView;
using State = WifiView::State;
using Error = WifiView::Error;
using Secret = Secrets::State;

Q_DECLARE_METATYPE(Secrets::State)

namespace {

const std::string Key = Secrets::KeyPath;
const std::string Password = "correct horse"; // made up

Secrets::Fields fields(const std::string &ssid = "Heimnetz", const std::string &password = Password)
{
    return {{1, ssid}, {2, password}};
}

// Key file with its values
QByteArray keyFile(const QByteArray &key = QByteArray(64, 'A'), const QByteArray &version = "1")
{
    const osc::Bytes raw = corebridge::toBytes(QByteArray::fromHex(key));
    const osc::Bytes id = corebridge::hmacSha256(raw, "omnispool-device-key/1").substr(0, 8);
    return "OmniSpool device key " + version + "\nSecret.\nkey=" + key + "\nid="
        + QByteArray::fromStdString(osc::toHex(id)) + '\n';
}

// Device after its start
struct Setup
{
    FakeCard card;
    FakeVault vault;
    FakeRadio radio;
    Wifi wifi{radio.radio(), Secrets(card.storage(), vault.hooks())};
    long long now = 0;

    void tick(long long ms = 10)
    {
        now += ms;
        wifi.tick(now);
    }
    const WifiView &view() const { return wifi.view(); }
    // A network is stored, key on card
    void stored(const std::string &ssid = "Heimnetz")
    {
        card.files[Key] = corebridge::toBytes(keyFile());
        QCOMPARE(Secrets(card.storage(), vault.hooks()).write("wifi", fields(ssid), false), Secret::Ok);
        vault.loads = 0;
    }
    void connect()
    {
        radio.address();
        tick();
        QCOMPARE(view().state, State::Connected);
    }
};

} // namespace

class TestDeviceWifi : public QObject
{
    Q_OBJECT

private slots:
    void roundTrip_data();
    void roundTrip();
    void badFields();
    void realCipher();
    void keyFiles_data();
    void keyFiles();
    void keyMade();
    void keyNeverReplaced();
    void recordFaults();
    void formatKeepsKey();
    void otherKey();
    void notStored();
    void cardGoneWhileStoring();
    void newerKey();
    void secretTexts();
    void wiped();

    void nothingStored();
    void joinsStored();
    void storedNotReadable_data();
    void storedNotReadable();
    void joinNew();
    void joinOpen();
    void keyAsked();
    void savesLater();
    void joinFails_data();
    void joinFails();
    void quietSecondTry();
    void pauses();
    void lostAndBack();
    void noAddress();
    void addressLost();
    void noAnswer();
    void changesNetwork();
    void leaveWithoutAnswer();
    void cancelJoin();
    void cancelKeepsLost();
    void forget();
    void searches();
    void searchWaits();
    void searchFails();
    void radioFails();
    void joinFailsOnce();
    void bars();
    void names_data();
    void names();
};

// ---- Key and records

void TestDeviceWifi::roundTrip_data()
{
    QTest::addColumn<QByteArray>("ssid");
    QTest::addColumn<QByteArray>("password");
    QTest::newRow("usual") << QByteArray("Heimnetz") << QByteArray("12345678");
    QTest::newRow("shortest, open") << QByteArray("x") << QByteArray();
    QTest::newRow("longest") << QByteArray(32, 's') << QByteArray(63, 'p');
    QTest::newRow("any bytes") << QByteArray("\x00\xFF\n\x01", 4) << QByteArray("  \"\\  ~}");
}

void TestDeviceWifi::roundTrip()
{
    QFETCH(const QByteArray, ssid);
    QFETCH(const QByteArray, password);
    FakeCard card;
    card.files[Key] = corebridge::toBytes(keyFile());
    FakeVault vault;
    const Secrets secrets(card.storage(), vault.hooks());
    const Secrets::Fields in = fields(ssid.toStdString(), password.toStdString());
    QVERIFY(!secrets.has("wifi"));
    QCOMPARE(secrets.write("wifi", in, false), Secret::Ok);
    QVERIFY(secrets.has("wifi"));
    Secrets::Fields out;
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
    QVERIFY(out == in);
    // The length says nothing, no value is readable
    const osc::Bytes first = vault.records["wifi"];
    QCOMPARE((first.size() - 1 - 8 - 24 - 16) % 64, size_t(0));
    QVERIFY(ssid.size() < 4 || first.find(ssid.toStdString()) == std::string::npos);
    QVERIFY(password.isEmpty() || first.find(password.toStdString()) == std::string::npos);
    // Never the same nonce
    QCOMPARE(secrets.write("wifi", in, false), Secret::Ok);
    QVERIFY(vault.records["wifi"].substr(9, 24) != first.substr(9, 24));
    QCOMPARE(card.writes, 0);
}

void TestDeviceWifi::badFields()
{
    FakeCard card;
    card.files[Key] = corebridge::toBytes(keyFile());
    FakeVault vault;
    const Secrets secrets(card.storage(), vault.hooks());
    QCOMPARE(secrets.write("wifi", {{0, "x"}}, false), Secret::NotStored);
    QCOMPARE(secrets.write("wifi", {{1, std::string(4093, 'x')}}, false), Secret::Full);
    QCOMPARE(secrets.write("wifi", {{1, std::string(4000, 'x')}, {2, std::string(90, 'x')}}, false), Secret::Full);
    QCOMPARE(secrets.write("wifi", {{1, std::string(65536 + 5, 'x')}}, false), Secret::Full);
    QVERIFY(vault.records.empty());
    // Largest one, and none
    for (const Secrets::Fields &good : {Secrets::Fields{{1, std::string(4092, 'x')}}, Secrets::Fields{}}) {
        QCOMPARE(secrets.write("wifi", good, false), Secret::Ok);
        Secrets::Fields out;
        QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
        QVERIFY(out == good);
    }
    // Fields of a later firmware are kept
    const Secrets::Fields later{{1, "a"}, {200, "new"}, {2, "b"}};
    QCOMPARE(secrets.write("wifi", later, false), Secret::Ok);
    Secrets::Fields out;
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
    QVERIFY(out == later);
}

void TestDeviceWifi::realCipher()
{
#ifdef OMNISPOOL_HAVE_SODIUM
    FakeCard card;
    FakeVault vault;
    const Secrets secrets(card.storage(), vault.sodiumHooks());
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::Ok);
    Secrets::Fields out;
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
    QVERIFY(out == fields());
    vault.records["wifi"].back() ^= 1;
    QCOMPARE(secrets.read("wifi", &out), Secret::Damaged);
#else
    QSKIP("built without libsodium");
#endif
}

void TestDeviceWifi::keyFiles_data()
{
    QTest::addColumn<QByteArray>("file");
    QTest::addColumn<Secrets::State>("state");
    const QByteArray good = keyFile();
    const auto with = [&good](const char *from, const QByteArray &to) { return QByteArray(good).replace(from, to); };
    QTest::newRow("good") << good << Secret::Ok;
    QTest::newRow("CRLF") << with("\n", "\r\n") << Secret::Ok;
    QTest::newRow("BOM") << "\xEF\xBB\xBF" + good << Secret::Ok;
    QTest::newRow("no last line feed") << good.chopped(1) << Secret::Ok;
    QTest::newRow("small letters") << with("AAAA", "aaaa") << Secret::Ok;
    QTest::newRow("more lines") << good + "note=mine\n\n" << Secret::Ok;
    QTest::newRow("empty: left by a power cut") << QByteArray() << Secret::NoKey;
    QTest::newRow("63 digits") << with("key=A", "key=") << Secret::BadKey;
    QTest::newRow("66 digits") << with("key=", "key=AA") << Secret::BadKey;
    QTest::newRow("no hex") << with("key=A", "key=G") << Secret::BadKey;
    QTest::newRow("other key, same ID") << with("key=A", "key=B") << Secret::BadKey;
    QTest::newRow("key twice") << good + "key=" + QByteArray(64, 'A') + '\n' << Secret::BadKey;
    QTest::newRow("ID twice") << good + good.mid(good.indexOf("id=")) << Secret::BadKey;
    QTest::newRow("no key") << with("key=", "kex=") << Secret::BadKey;
    QTest::newRow("no ID") << with("id=", "ix=") << Secret::BadKey;
    QTest::newRow("cut off") << good.first(60) << Secret::BadKey;
    QTest::newRow("another file") << QByteArray("hello\n") + good << Secret::BadKey;
    QTest::newRow("version 0") << keyFile(QByteArray(64, 'A'), "0") << Secret::BadKey;
    QTest::newRow("version 1x") << keyFile(QByteArray(64, 'A'), "1x") << Secret::BadKey;
    QTest::newRow("version 2") << keyFile(QByteArray(64, 'A'), "2") << Secret::Newer;
    QTest::newRow("version 12") << keyFile(QByteArray(64, 'A'), "12") << Secret::Newer;
    QTest::newRow("too long") << good + QByteArray(1024, '\n') << Secret::BadKey;
}

void TestDeviceWifi::keyFiles()
{
    QFETCH(const QByteArray, file);
    QFETCH(const Secrets::State, state);
    FakeCard card;
    FakeVault vault;
    const Secrets secrets(card.storage(), vault.hooks());
    card.files[Key] = corebridge::toBytes(keyFile());
    QCOMPARE(secrets.write("wifi", fields(), false), Secret::Ok);
    card.files[Key] = corebridge::toBytes(file);
    Secrets::Fields out;
    QCOMPARE(secrets.read("wifi", &out), state);
    QCOMPARE(out.empty(), state != Secret::Ok);
    // Storing changes neither file nor record then
    const std::map<std::string, osc::Bytes> before = vault.records;
    QCOMPARE(secrets.write("wifi", fields("Other"), false), state);
    QCOMPARE(vault.records == before, state != Secret::Ok);
    QCOMPARE(corebridge::toQByteArray(card.files[Key]), file);
    QCOMPARE(card.writes, 0);
}

void TestDeviceWifi::keyMade()
{
    for (const bool rest : {false, true}) {
        FakeCard card;
        FakeVault vault;
        const Secrets secrets(card.storage(), vault.hooks());
        if (rest)
            card.files[Key] = {}; // power cut before
        QCOMPARE(secrets.write("wifi", fields(), false), Secret::NoKey);
        QCOMPARE(card.writes, 0);
        QCOMPARE(secrets.write("wifi", fields(), true), Secret::Ok);
        const QByteArray file = corebridge::toQByteArray(card.files[Key]);
        const QByteArray key = file.mid(file.indexOf("key=") + 4, 64);
        QCOMPARE(QByteArray(file).replace("Secret. With the device, this file opens its saved passwords. Keep a copy.",
                                          "Secret."), keyFile(key));
        // Used from now on
        QCOMPARE(secrets.write("tags0", fields(), true), Secret::Ok);
        QCOMPARE(corebridge::toQByteArray(card.files[Key]), file);
        QCOMPARE(card.writes, 1);
    }
}

void TestDeviceWifi::keyNeverReplaced()
{
    // Not readable now, or damaged
    for (const bool fault : {true, false}) {
        FakeCard card;
        FakeVault vault;
        const Secrets secrets(card.storage(), vault.hooks());
        card.files[Key] = fault ? corebridge::toBytes(keyFile()) : "x";
        const osc::Bytes before = card.files[Key];
        card.readFaults = fault ? 1 : 0;
        QCOMPARE(secrets.write("wifi", fields(), true), fault ? Secret::KeyNotRead : Secret::BadKey);
        QCOMPARE(card.files[Key], before);
        QCOMPARE(card.writes, 0);
        QVERIFY(vault.records.empty());
    }
    // Too large: trying again does not help
    for (const std::size_t size : {std::size_t(1025), std::size_t(8192), std::size_t(8193), std::size_t(20000)}) {
        FakeCard card;
        FakeVault vault;
        const Secrets secrets(card.storage(), vault.hooks());
        card.files[Key] = osc::Bytes(size, 'x');
        QCOMPARE(secrets.write("wifi", fields(), true), Secret::BadKey);
        card.readFaults = 2;
        QCOMPARE(secrets.write("wifi", fields(), true), Secret::KeyNotRead);
        QCOMPARE(card.files[Key], osc::Bytes(size, 'x'));
    }
    FakeCard card;
    FakeVault vault;
    const Secrets secrets(card.storage(), vault.hooks());
    // The card fails
    for (const osd::Storage::Written fault : {osd::Storage::Written::Full, osd::Storage::Written::Failed}) {
        card.fault = fault;
        QCOMPARE(secrets.write("wifi", fields(), true), Secret::KeyNotSaved);
    }
    card.fault = osd::Storage::Written::Ok;
    vault.radio = false; // no true random numbers
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::NoRandom);
    QVERIFY(card.files.empty() && vault.records.empty());
    card.state = osd::Storage::State::NoCard;
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::NoCard);
    card.state = osd::Storage::State::NoFileSystem;
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::NoFileSystem);
}

void TestDeviceWifi::recordFaults()
{
    FakeCard card;
    FakeVault vault;
    const Secrets secrets(card.storage(), vault.hooks());
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::Ok);
    const osc::Bytes good = vault.records["wifi"];
    Secrets::Fields out;
    // Every byte counts
    for (size_t i = 0; i < good.size(); ++i) {
        vault.records["wifi"] = good;
        vault.records["wifi"][i] ^= 1;
        const Secrets::State state = secrets.read("wifi", &out);
        QCOMPARE(state, i == 0 ? Secret::Damaged : i < 9 ? Secret::OtherKey : Secret::Damaged);
        vault.records["wifi"] = good.substr(0, i);
        QVERIFY(secrets.read("wifi", &out) != Secret::Ok);
    }
    vault.records["wifi"] = good + 'x';
    QCOMPARE(secrets.read("wifi", &out), Secret::Damaged);
    // Bound to its name
    vault.records["spoolman"] = good;
    QCOMPARE(secrets.read("spoolman", &out), Secret::Damaged);
    vault.records["wifi"] = good;
    vault.records["wifi"][0] = 2;
    QCOMPARE(secrets.read("wifi", &out), Secret::Newer);
    QVERIFY(out.empty());
    vault.records["wifi"] = good;
    vault.loadFails = true;
    QVERIFY(secrets.has("wifi"));
    QCOMPARE(secrets.read("wifi", &out), Secret::NotReadable);
    vault.loadFails = false;
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
}

void TestDeviceWifi::formatKeepsKey()
{
    FakeCard card;
    FakeVault vault;
    const osd::Storage storage = card.storage();
    const Secrets secrets(storage, vault.hooks());
    osd::Secret held;
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::Ok);
    card.files["/photo.jpg"] = "x";
    QVERIFY(osd::formatCard(storage, &held));
    QCOMPARE(card.files.size(), size_t(1));
    Secrets::Fields out;
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
    QVERIFY(out == fields());
    // A card without one
    card.files.clear();
    card.files["/photo.jpg"] = "x";
    QVERIFY(osd::formatCard(storage, &held));
    QVERIFY(card.files.empty());
    // Not readable: no key to keep
    card.state = osd::Storage::State::NoFileSystem;
    QVERIFY(osd::formatCard(storage, &held));
    QCOMPARE(card.state, osd::Storage::State::Ready);
    card.state = osd::Storage::State::NoCard;
    QVERIFY(!osd::formatCard(storage, &held));
    // Then the key cannot be saved
    card.state = osd::Storage::State::Ready;
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::Ok);
    card.fault = osd::Storage::Written::Full;
    QVERIFY(!osd::formatCard(storage, &held));
    QVERIFY(card.files.empty());
    card.fault = osd::Storage::Written::Ok; // the next try has it
    QVERIFY(osd::formatCard(storage, &held));
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
    QVERIFY(held.bytes.empty());
    // A key made meanwhile wins
    card.fault = osd::Storage::Written::Full;
    QVERIFY(!osd::formatCard(storage, &held));
    card.fault = osd::Storage::Written::Ok;
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::Ok);
    QVERIFY(osd::formatCard(storage, &held));
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
    // The card fails twice, then for good
    card.readFaults = 2;
    QVERIFY(osd::formatCard(storage, &held));
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
    const int before = card.formats;
    card.readFaults = 3;
    QVERIFY(!osd::formatCard(storage, &held));
    QCOMPARE(card.formats, before);
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
}

void TestDeviceWifi::otherKey()
{
    FakeCard card;
    FakeVault vault;
    const Secrets secrets(card.storage(), vault.hooks());
    card.files[Key] = corebridge::toBytes(keyFile());
    QCOMPARE(secrets.write("wifi", fields(), false), Secret::Ok);
    card.files[Key] = corebridge::toBytes(keyFile(QByteArray(64, 'B')));
    Secrets::Fields out;
    QCOMPARE(secrets.read("wifi", &out), Secret::OtherKey);
    // Entered again: now with this card
    QCOMPARE(secrets.write("wifi", fields("Neu"), false), Secret::Ok);
    QCOMPARE(secrets.read("wifi", &out), Secret::Ok);
    QVERIFY(out == fields("Neu"));
}

void TestDeviceWifi::notStored()
{
    FakeCard card;
    FakeVault vault;
    const Secrets secrets(card.storage(), vault.hooks());
    QCOMPARE(secrets.write("wifi", fields(), true), Secret::Ok);
    const osc::Bytes before = vault.records["wifi"];
    vault.full = true;
    QCOMPARE(secrets.write("wifi", fields("Neu"), true), Secret::NotStored);
    QCOMPARE(vault.records["wifi"], before);
    // Works without the card
    card.state = osd::Storage::State::NoCard;
    QVERIFY(secrets.has("wifi"));
    QVERIFY(secrets.erase("wifi"));
    QVERIFY(!secrets.has("wifi"));
    QVERIFY(!secrets.erase("wifi"));
}

void TestDeviceWifi::cardGoneWhileStoring()
{
    Setup s;
    s.wifi.join("Heimnetz", Password, 0);
    s.connect();
    s.vault.stored = [&s] { s.card.state = osd::Storage::State::NoCard; };
    s.wifi.answerKey(true);
    QVERIFY(s.view().stored);
    QCOMPARE(s.view().secret, Secret::Ok);
    s.wifi.forget(s.now);
    QVERIFY(s.vault.records.empty());
    // Stored, but not readable again
    Setup t;
    t.card.files[Key] = corebridge::toBytes(keyFile());
    t.vault.stored = [&t] { t.vault.loadFails = true; };
    t.wifi.join("Heimnetz", Password, 0);
    t.connect();
    QVERIFY(!t.view().stored);
    QCOMPARE(t.view().secret, Secret::NotStored);
    t.vault.loadFails = false;
    t.wifi.forget(t.now); // leads to the stored one
    t.tick();
    QVERIFY(t.view().stored);
    t.wifi.forget(t.now);
    QVERIFY(t.vault.records.empty());
}

void TestDeviceWifi::newerKey()
{
    Setup s;
    s.card.files[Key] = "OmniSpool device key 2\n";
    s.wifi.join("Heimnetz", Password, 0);
    s.connect();
    QCOMPARE(s.view().secret, Secret::Newer);
    QVERIFY(!s.view().stored && !s.view().askKey);
    const std::string text = osd::wifiMessage(s.view()).render();
    QVERIFY(text.find("Not saved") == 0 && text.find(Key) != std::string::npos);
    QVERIFY(s.vault.records.empty());
}

void TestDeviceWifi::secretTexts()
{
    QVERIFY(Secrets::text(Secret::Ok).isEmpty());
    for (int i = 1; i <= int(Secret::NoRandom); ++i)
        QVERIFY2(!Secrets::text(Secret(i)).isEmpty(), qPrintable(QString::number(i)));
    QVERIFY(Secrets::text(Secret::BadKey).render().find("/OmniSpool/device-key.txt") != std::string::npos);
}

void TestDeviceWifi::wiped()
{
    std::string secret = "a password that is no short string";
    secret.reserve(100);
    const char *bytes = secret.data();
    osc::wipe(&secret);
    QVERIFY(secret.empty());
    QCOMPARE(secret.data(), bytes); // still its memory
    for (size_t i = 0; i < 34; ++i)
        QCOMPARE(bytes[i], '\0');
    osc::wipe(&secret);
    QVERIFY(secret.empty());
}

// ---- Connection

void TestDeviceWifi::nothingStored()
{
    Setup s;
    int reads = 0;
    s.card.onRead = [&reads] { ++reads; };
    s.wifi.begin(0);
    for (int i = 0; i < 100; ++i)
        s.tick(1000);
    QCOMPARE(s.view().state, State::Off);
    QCOMPARE(s.radio.calls(), "");
    QCOMPARE(reads, 0);
    QCOMPARE(s.wifi.revision(), 0u);
}

void TestDeviceWifi::joinsStored()
{
    Setup s;
    s.stored();
    s.wifi.begin(0);
    QCOMPARE(s.view().state, State::Joining);
    QCOMPARE(s.view().ssid, "Heimnetz");
    QVERIFY(s.view().stored);
    QCOMPARE(s.radio.calls(), "start, join Heimnetz");
    QCOMPARE(s.radio.lastPassword, Password);
    const unsigned before = s.wifi.revision();
    s.connect();
    QCOMPARE(s.view().address, "192.0.2.7");
    QVERIFY(s.wifi.revision() != before);
    QVERIFY(osd::wifiMessage(s.view()).isEmpty());
    // Nothing is stored again
    QCOMPARE(s.card.writes, 0);
    QCOMPARE(s.vault.drawn, 24);
    for (int i = 0; i < 100; ++i)
        s.tick(10000);
    QCOMPARE(s.view().state, State::Connected);
    QCOMPARE(s.radio.calls(), "");
}

void TestDeviceWifi::storedNotReadable_data()
{
    QTest::addColumn<QByteArray>("file"); // "-": none
    QTest::addColumn<int>("card");
    QTest::addColumn<Secrets::State>("secret");
    using Card = osd::Storage::State;
    QTest::newRow("no card") << keyFile() << int(Card::NoCard) << Secret::NoCard;
    QTest::newRow("exFAT") << keyFile() << int(Card::NoFileSystem) << Secret::NoFileSystem;
    QTest::newRow("no key") << QByteArray("-") << int(Card::Ready) << Secret::NoKey;
    QTest::newRow("other key") << keyFile(QByteArray(64, 'B')) << int(Card::Ready) << Secret::OtherKey;
    QTest::newRow("damaged") << QByteArray("x") << int(Card::Ready) << Secret::BadKey;
}

void TestDeviceWifi::storedNotReadable()
{
    QFETCH(const QByteArray, file);
    QFETCH(const int, card);
    QFETCH(const Secrets::State, secret);
    Setup s;
    s.stored();
    const osc::Bytes record = s.vault.records["wifi"];
    s.card.state = osd::Storage::State(card);
    s.card.files.clear();
    if (file != "-")
        s.card.files[Key] = corebridge::toBytes(file);
    s.wifi.begin(0);
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().error, Error::Secret);
    QCOMPARE(s.view().secret, secret);
    QVERIFY(s.view().ssid.empty() && s.view().stored);
    QVERIFY(!osd::wifiMessage(s.view()).isEmpty());
    const int loads = s.vault.loads;
    for (int i = 0; i < 100; ++i)
        s.tick(10000);
    QCOMPARE(s.vault.loads, loads); // asks again only when wanted
    QCOMPARE(s.radio.calls(), "");
    QCOMPARE(s.vault.records["wifi"], record);
    // The right card, then again
    s.card.state = osd::Storage::State::Ready;
    s.card.files[Key] = corebridge::toBytes(keyFile());
    if (secret == Secret::NoCard)
        s.wifi.search(s.now);
    else
        s.wifi.retry(s.now);
    QCOMPARE(s.view().state, State::Joining);
    s.connect();
    QCOMPARE(s.view().ssid, "Heimnetz");
}

void TestDeviceWifi::joinNew()
{
    Setup s;
    s.card.files[Key] = corebridge::toBytes(keyFile());
    s.wifi.begin(0);
    s.wifi.join("Heimnetz", Password, 0);
    QCOMPARE(s.view().state, State::Joining);
    QVERIFY(!s.view().stored);
    QVERIFY(s.vault.records.empty()); // only once it is right
    s.connect();
    QVERIFY(s.view().stored);
    QVERIFY(!s.view().askKey);
    Secrets::Fields out;
    QCOMPARE(Secrets(s.card.storage(), s.vault.hooks()).read("wifi", &out), Secret::Ok);
    QVERIFY(out == fields());
    // A new address stores nothing
    const osc::Bytes record = s.vault.records["wifi"];
    s.radio.address("192.0.2.8");
    s.tick();
    QCOMPARE(s.view().address, "192.0.2.8");
    QCOMPARE(s.vault.records["wifi"], record);
}

void TestDeviceWifi::joinOpen()
{
    Setup s;
    s.card.files[Key] = corebridge::toBytes(keyFile());
    s.wifi.join("Cafe", {}, 0);
    QCOMPARE(s.radio.lastPassword, "");
    s.connect();
    QVERIFY(s.view().stored);
    // After a restart
    Wifi next(s.radio.radio(), Secrets(s.card.storage(), s.vault.hooks()));
    s.radio.calls();
    next.begin(0);
    QCOMPARE(s.radio.calls(), "start, join Cafe");
    QCOMPARE(s.radio.lastPassword, "");
}

void TestDeviceWifi::keyAsked()
{
    for (const bool create : {true, false}) {
        Setup s;
        s.wifi.join("Heimnetz", Password, 0);
        QVERIFY(!s.view().askKey);
        s.connect();
        QVERIFY(s.view().askKey);
        QVERIFY(!s.view().stored);
        QVERIFY(s.card.files.empty());
        s.wifi.answerKey(create);
        QVERIFY(!s.view().askKey);
        QCOMPARE(s.view().stored, create);
        QCOMPARE(s.card.files.count(Key), size_t(create));
        QCOMPARE(s.vault.records.size(), size_t(create));
        QCOMPARE(osd::wifiMessage(s.view()).isEmpty(), create);
        QCOMPARE(s.view().state, State::Connected);
        const unsigned revision = s.wifi.revision();
        s.wifi.answerKey(true); // not asked any more
        QCOMPARE(s.wifi.revision(), revision);
        QCOMPARE(s.vault.records.size(), size_t(create));
        if (create)
            continue;
        s.wifi.retry(s.now); // changed my mind
        QVERIFY(s.view().askKey);
        s.wifi.answerKey(true);
        QVERIFY(s.view().stored);
    }
}

void TestDeviceWifi::savesLater()
{
    Setup s;
    s.card.files[Key] = corebridge::toBytes(keyFile());
    s.card.state = osd::Storage::State::NoCard;
    s.wifi.join("Heimnetz", Password, 0);
    s.connect();
    QVERIFY(!s.view().askKey && !s.view().stored);
    QCOMPARE(s.view().secret, Secret::NoCard);
    QVERIFY(!osd::wifiMessage(s.view()).isEmpty());
    // Lost and back: still not stored
    s.radio.lost(200);
    s.tick();
    s.tick(5000);
    s.connect();
    QVERIFY(!s.view().stored);
    s.card.state = osd::Storage::State::Ready;
    s.wifi.retry(s.now);
    QVERIFY(s.view().stored);
    Secrets::Fields out;
    QCOMPARE(Secrets(s.card.storage(), s.vault.hooks()).read("wifi", &out), Secret::Ok);
    QVERIFY(out == fields());
}

void TestDeviceWifi::joinFails_data()
{
    QTest::addColumn<int>("reason");
    QTest::addColumn<int>("error");
    for (const int reason : {15, 202, 204})
        QTest::newRow(qPrintable(u"password %1"_s.arg(reason))) << reason << int(Error::Password);
    for (const int reason : {18, 19, 20, 23, 24, 29, 210, 211})
        QTest::newRow(qPrintable(u"protection %1"_s.arg(reason))) << reason << int(Error::Protection);
    for (const int reason : {200, 201, 212})
        QTest::newRow(qPrintable(u"not found %1"_s.arg(reason))) << reason << int(Error::NotFound);
    QTest::newRow("too many devices") << 5 << int(Error::Full);
    for (const int reason : {0, 1, 2, 4, 6, 203, 205, 255})
        QTest::newRow(qPrintable(u"refused %1"_s.arg(reason))) << reason << int(Error::Refused);
}

void TestDeviceWifi::joinFails()
{
    QFETCH(const int, reason);
    QFETCH(const int, error);
    Setup s;
    s.wifi.join("Heimnetz", Password, 0);
    for (int i = 0; i < 2; ++i) {
        s.radio.lost(reason);
        s.tick();
    }
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(int(s.view().error), error);
    const QString text = QString::fromStdString(osd::wifiMessage(s.view()).render());
    QVERIFY(!text.isEmpty() && !text.contains(u"code"_s)); // a number helps nobody
    QVERIFY(!text.contains(QString::fromStdString(Password)));
    // A wrong password is not tried for ever
    s.radio.calls();
    for (int i = 0; i < 100; ++i)
        s.tick(10000);
    QCOMPARE(s.radio.calls(), "");
    QVERIFY(s.vault.records.empty());
    s.wifi.retry(s.now);
    QCOMPARE(s.view().state, State::Joining);
    QCOMPARE(s.radio.calls(), "rejoin");
    s.connect();
}

void TestDeviceWifi::quietSecondTry()
{
    Setup s;
    s.wifi.join("Heimnetz", Password, 0);
    const unsigned before = s.wifi.revision();
    s.radio.calls();
    s.radio.lost(2);
    s.tick();
    QCOMPARE(s.radio.calls(), "rejoin");
    QCOMPARE(s.wifi.revision(), before);
    s.connect();
}

void TestDeviceWifi::pauses()
{
    Setup s;
    s.stored();
    s.wifi.begin(0);
    s.radio.calls();
    // The first one again at once, quietly
    unsigned before = s.wifi.revision();
    s.radio.lost(2);
    s.tick();
    QCOMPARE(s.radio.calls(), "rejoin");
    QCOMPARE(s.view().state, State::Joining);
    QCOMPARE(s.wifi.revision(), before);
    s.radio.lost(201);
    s.tick();
    QCOMPARE(s.radio.calls(), "");
    QCOMPARE(s.view().error, Error::NotFound);
    before = s.wifi.revision();
    for (const int seconds : {5, 10, 30, 60, 60}) {
        s.tick(seconds * 1000 - 10);
        QCOMPARE(s.radio.calls(), "");
        s.tick(10);
        QCOMPARE(s.radio.calls(), "rejoin");
        s.radio.lost(201);
        s.tick(0);
    }
    QCOMPARE(s.wifi.revision(), before); // the screen does not flicker
    s.tick(60000);
    s.connect();
    // Short pauses again
    s.radio.lost(200);
    s.tick();
    s.radio.calls();
    s.tick(5000);
    QCOMPARE(s.radio.calls(), "rejoin");
}

void TestDeviceWifi::lostAndBack()
{
    Setup s;
    s.stored();
    s.wifi.begin(0);
    s.connect();
    s.radio.lost(200);
    s.tick();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().error, Error::NotFound);
    QVERIFY(s.view().address.empty());
    // At once on request
    s.radio.calls();
    s.wifi.retry(s.now);
    QCOMPARE(s.radio.calls(), "rejoin");
    QCOMPARE(s.view().state, State::Joining);
    s.wifi.retry(s.now); // no second one
    QCOMPARE(s.radio.calls(), "");
    s.connect();
}

void TestDeviceWifi::noAddress()
{
    Setup s;
    s.stored();
    s.wifi.begin(0);
    s.tick(29000);
    s.radio.events.push_back({FakeRadio::Kind::Joined, 0, {}});
    s.tick();
    s.radio.calls();
    s.tick(19980);
    QCOMPARE(s.view().state, State::Joining);
    s.tick(20);
    QCOMPARE(s.view().error, Error::NoAddress);
    QCOMPARE(s.radio.calls(), "leave");
    s.tick();
    QCOMPARE(s.view().error, Error::NoAddress);
    s.tick(5000);
    QCOMPARE(s.radio.calls(), "rejoin");
}

void TestDeviceWifi::addressLost()
{
    Setup s;
    s.stored();
    s.wifi.begin(0);
    s.radio.calls();
    const FakeRadio::Event lost{FakeRadio::Kind::AddressLost, 0, {}};
    // Only a connection can lose it
    s.radio.events.push_back(lost);
    s.tick();
    QCOMPARE(s.view().state, State::Joining);
    s.connect();
    s.radio.events.push_back(lost);
    s.tick();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().error, Error::NoAddress);
    QVERIFY(s.view().address.empty());
    QCOMPARE(s.radio.calls(), "leave");
    s.radio.events.push_back(lost);
    s.tick(5000);
    QCOMPARE(s.radio.calls(), "rejoin");
    s.connect();
}

void TestDeviceWifi::noAnswer()
{
    Setup s;
    s.wifi.join("Heimnetz", Password, 0);
    s.tick(29990);
    QCOMPARE(s.view().state, State::Joining);
    s.tick(10);
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().error, Error::Refused);
}

void TestDeviceWifi::changesNetwork()
{
    Setup s;
    s.stored();
    s.wifi.begin(0);
    s.connect();
    s.radio.calls();
    s.wifi.join("Neu", "87654321", s.now);
    QCOMPARE(s.radio.calls(), "leave"); // first the old one
    QCOMPARE(s.view().state, State::Joining);
    QCOMPARE(s.view().ssid, "Neu");
    // A late old address means nothing
    s.radio.events.push_front({FakeRadio::Kind::Address, 0, "192.0.2.99"});
    s.tick();
    QCOMPARE(s.view().state, State::Joining);
    QCOMPARE(s.radio.calls(), "start, join Neu");
    QCOMPARE(s.radio.lastPassword, "87654321");
    s.connect();
    Secrets::Fields out;
    QCOMPARE(Secrets(s.card.storage(), s.vault.hooks()).read("wifi", &out), Secret::Ok);
    QVERIFY(out == fields("Neu", "87654321"));
}

void TestDeviceWifi::leaveWithoutAnswer()
{
    Setup s;
    s.stored();
    s.radio.answersLeave = false;
    s.wifi.begin(0);
    s.connect();
    s.wifi.join("Neu", "87654321", s.now);
    s.radio.calls();
    s.tick(1990);
    QCOMPARE(s.radio.calls(), "");
    s.tick(10);
    QCOMPARE(s.radio.calls(), "start, join Neu");
}

void TestDeviceWifi::cancelJoin()
{
    // Back to the stored network, or off
    for (const bool stored : {true, false}) {
        Setup s;
        if (stored)
            s.stored();
        s.wifi.begin(0);
        s.wifi.join("Neu", "87654321", s.now);
        s.tick();
        s.radio.calls();
        s.wifi.cancel(s.now);
        s.tick();
        QCOMPARE(s.radio.calls(), stored ? "leave, start, join Heimnetz" : "leave");
        QCOMPARE(s.view().state, stored ? State::Joining : State::Off);
        QCOMPARE(s.view().stored, stored);
        // Changes nothing else
        const unsigned before = s.wifi.revision();
        s.wifi.cancel(s.now);
        QCOMPARE(s.view().state, stored ? State::Joining : State::Off);
        QCOMPARE(s.radio.calls(), "");
        QVERIFY(!stored || s.wifi.revision() == before);
    }
    // A failed one, too
    Setup s;
    s.stored();
    s.wifi.begin(0);
    s.wifi.join("Neu", "87654321", s.now);
    s.tick();
    for (int i = 0; i < 2; ++i) {
        s.radio.lost(15);
        s.tick();
    }
    QCOMPARE(s.view().state, State::Failed);
    s.wifi.cancel(s.now);
    QCOMPARE(s.view().ssid, "Heimnetz");
    s.connect();
    s.wifi.cancel(s.now); // connected: stays
    QCOMPARE(s.view().state, State::Connected);
}

void TestDeviceWifi::cancelKeepsLost()
{
    // Connected once, not stored: comes back by itself
    Setup s;
    s.card.state = osd::Storage::State::NoCard;
    s.wifi.join("Heimnetz", Password, 0);
    QVERIFY(s.wifi.entered());
    s.connect();
    QVERIFY(!s.wifi.entered());
    s.radio.lost(200);
    s.tick();
    s.radio.calls();
    s.wifi.cancel(s.now);
    QCOMPARE(s.view().ssid, "Heimnetz");
    QCOMPARE(s.view().error, Error::NotFound);
    s.tick(5000);
    QCOMPARE(s.radio.calls(), "rejoin");
    s.connect();
    // The password is still known
    s.card.state = osd::Storage::State::Ready;
    s.wifi.retry(s.now);
    s.wifi.answerKey(true);
    QVERIFY(s.view().stored);
    Secrets::Fields out;
    QCOMPARE(Secrets(s.card.storage(), s.vault.hooks()).read("wifi", &out), Secret::Ok);
    QVERIFY(out == fields());
}

void TestDeviceWifi::forget()
{
    Setup s;
    s.stored();
    s.wifi.begin(0);
    s.connect();
    s.card.state = osd::Storage::State::NoCard; // not needed
    s.wifi.forget(s.now);
    s.tick();
    QCOMPARE(s.view().state, State::Off);
    QVERIFY(s.vault.records.empty());
    s.radio.calls();
    for (int i = 0; i < 50; ++i)
        s.tick(10000);
    QCOMPARE(s.radio.calls(), "");
    // Unknown name, no card
    Setup t;
    t.stored();
    t.card.state = osd::Storage::State::NoCard;
    t.wifi.begin(0);
    t.wifi.forget(t.now);
    QCOMPARE(t.view().state, State::Off);
    QVERIFY(t.vault.records.empty());
    // Not stored: the stored one stays
    Setup u;
    u.stored();
    u.card.state = osd::Storage::State::NoCard;
    u.wifi.join("Neu", "87654321", 0);
    u.connect();
    QVERIFY(!u.view().stored);
    u.card.state = osd::Storage::State::Ready;
    u.wifi.forget(u.now);
    u.tick();
    QVERIFY(u.view().state == State::Off || u.view().ssid != "Neu");
    QCOMPARE(u.vault.records.size(), size_t(1));
}

void TestDeviceWifi::searches()
{
    Setup s;
    s.wifi.search(0);
    QCOMPARE(s.radio.calls(), "start, search");
    QVERIFY(s.view().searching);
    s.wifi.search(0); // runs already
    QCOMPARE(s.radio.calls(), "");
    s.radio.networks = {{"Weit", "WPA2", -88}, {"", "WPA2", -40},     {"Heimnetz", "WPA2", -70},
                        {"Cafe", "", -60},     {"Heimnetz", "WPA2", -50}, {"Cafe", "WPA3", -61}};
    s.radio.done();
    s.tick();
    QVERIFY(!s.view().searching && !s.view().searchFailed);
    QStringList names;
    for (const osd::Network &n : s.view().found)
        names += QString::fromStdString(n.ssid + '/' + n.protection) + QString::number(n.rssi);
    QCOMPARE(names, QStringList({u"Heimnetz/WPA2-50"_s, u"Cafe/-60"_s, u"Cafe/WPA3-61"_s, u"Weit/WPA2-88"_s}));
    // While connected, too
    s.wifi.join("Cafe", {}, s.now);
    s.connect();
    s.radio.calls();
    s.wifi.search(s.now);
    QCOMPARE(s.radio.calls(), "start, search");
    QVERIFY(s.view().found.empty());
    s.radio.done();
    s.tick();
    QCOMPARE(s.view().found.size(), size_t(4));
    QCOMPARE(s.view().state, State::Connected);
}

void TestDeviceWifi::searchWaits()
{
    // The driver cannot search while it joins
    Setup s;
    s.stored();
    s.wifi.begin(0);
    s.radio.calls();
    s.wifi.search(s.now);
    QCOMPARE(s.radio.calls(), "");
    QVERIFY(s.view().searchWaits && !s.view().searching);
    s.wifi.search(s.now);
    s.radio.lost(201);
    s.tick();
    QCOMPARE(s.radio.calls(), "rejoin");
    QVERIFY(s.view().searchWaits);
    s.radio.lost(201);
    s.tick();
    QCOMPARE(s.radio.calls(), "start, search");
    QVERIFY(!s.view().searchWaits && s.view().searching);
    // And joins again only after the search
    s.tick(10000);
    QCOMPARE(s.radio.calls(), "");
    s.radio.done();
    s.tick();
    QCOMPARE(s.radio.calls(), "rejoin");
    // Joining ends a search; it runs afterwards
    s.connect();
    s.wifi.search(s.now);
    s.radio.calls();
    s.wifi.join("Neu", "87654321", s.now);
    s.tick();
    QCOMPARE(s.radio.calls(), "leave, start, join Neu");
    s.radio.done(false); // of the ended search
    s.connect();
    QCOMPARE(s.radio.calls(), "start, search");
    QVERIFY(s.view().searching && !s.view().searchFailed);
}

void TestDeviceWifi::searchFails()
{
    Setup s;
    s.wifi.search(0);
    s.radio.done(false);
    s.tick();
    QVERIFY(s.view().searchFailed && !s.view().searching);
    s.wifi.search(s.now);
    QVERIFY(!s.view().searchFailed);
    s.tick(20000); // no answer
    QVERIFY(s.view().searchFailed && !s.view().searching);
    s.radio.searches = false;
    s.wifi.search(s.now);
    QVERIFY(s.view().searchFailed && !s.view().searching);
}

void TestDeviceWifi::radioFails()
{
    Setup s;
    s.radio.starts = false;
    s.wifi.join("Heimnetz", Password, 0);
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().error, Error::NoRadio);
    QCOMPARE(s.radio.calls(), "start");
    s.wifi.search(s.now);
    QVERIFY(s.view().searchFailed);
    // Later it does; the password is still known
    s.radio.starts = true;
    s.wifi.retry(s.now);
    QCOMPARE(s.radio.lastPassword, Password);
    s.connect();
    // join() itself fails
    Setup t;
    t.radio.joins = false;
    t.wifi.join("Heimnetz", Password, 0);
    QCOMPARE(t.view().state, State::Failed);
    QCOMPARE(t.view().error, Error::Refused);
    t.radio.joins = true;
    t.wifi.retry(t.now);
    t.connect();
}

void TestDeviceWifi::joinFailsOnce()
{
    // New network: never the old radio settings
    Setup s;
    s.stored("Alt");
    s.wifi.begin(0);
    s.connect();
    s.radio.calls();
    s.radio.badJoins = 1;
    s.wifi.join("Heimnetz", Password, s.now);
    s.tick();
    QCOMPARE(s.radio.calls(), "leave, start, join Heimnetz, start, join Heimnetz");
    QCOMPARE(s.radio.lastPassword, Password);
    s.connect();
    QVERIFY(s.view().stored);
    s.radio.lost(200);
    s.tick();
    s.radio.calls();
    s.tick(5000);
    QCOMPARE(s.radio.calls(), "rejoin");
    // The stored one: again after the pauses
    Setup t;
    t.stored();
    t.radio.badJoins = 3;
    t.wifi.begin(0);
    QCOMPARE(t.view().error, Error::Refused);
    QCOMPARE(t.radio.calls(), "start, join Heimnetz, start, join Heimnetz");
    for (const int seconds : {5, 10}) {
        t.tick(seconds * 1000 - 10);
        QCOMPARE(t.radio.calls(), "");
        t.tick(10);
        QCOMPARE(t.radio.calls(), "start, join Heimnetz");
        QCOMPARE(t.radio.lastPassword, Password);
    }
    t.connect();
    QVERIFY(t.view().stored);
    // Not without the key
    Setup u;
    u.stored();
    u.card.state = osd::Storage::State::NoCard;
    u.wifi.begin(0);
    for (int i = 0; i < 50; ++i)
        u.tick(10000);
    QCOMPARE(u.radio.calls(), "");
}

void TestDeviceWifi::bars()
{
    const std::pair<int, int> steps[] = {{5, 4},   {0, 4},   {-55, 4}, {-56, 3}, {-65, 3},  {-66, 2},
                                         {-75, 2}, {-76, 1}, {-85, 1}, {-86, 0}, {-128, 0}};
    for (const auto &[rssi, count] : steps)
        QCOMPARE(osd::signalBars(rssi), count);
}

void TestDeviceWifi::names_data()
{
    QTest::addColumn<QByteArray>("ssid");
    QTest::addColumn<QByteArray>("shown");
    const auto same = [](const char *name) { QTest::newRow(name) << QByteArray(name) << QByteArray(name); };
    same("Heimnetz 5");
    same("Müller & Söhne");
    same("日本");
    same("🏠");
    same("\xF4\x8F\xBF\xBF");
    QTest::newRow("empty") << QByteArray() << QByteArray();
    QTest::newRow("controls") << QByteArray("a\nb\x7F\x00z", 6) << QByteArray("a?b??z");
    QTest::newRow("Latin-1") << QByteArray("M\xFCller") << QByteArray("M?ller");
    QTest::newRow("cut off") << QByteArray("a\xF0\x9F\x8F") << QByteArray("a???");
    QTest::newRow("overlong") << QByteArray("\xC0\xAF\xE0\x80\xAF") << QByteArray("?????");
    QTest::newRow("surrogate") << QByteArray("\xED\xA0\x80") << QByteArray("???");
    QTest::newRow("beyond Unicode") << QByteArray("\xF4\x90\x80\x80\xF5") << QByteArray("?????");
    QTest::newRow("C1 control") << QByteArray("\xC2\x85") << QByteArray("??");
}

void TestDeviceWifi::names()
{
    QFETCH(const QByteArray, ssid);
    QFETCH(const QByteArray, shown);
    QCOMPARE(QByteArray::fromStdString(osd::shownName(ssid.toStdString())), shown);
}

QTEST_GUILESS_MAIN(TestDeviceWifi)
#include "tst_devicewifi.moc"

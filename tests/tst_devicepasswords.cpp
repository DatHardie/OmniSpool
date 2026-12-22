#include "fakedevice.h"
#include "fakepasswords.h"
#include "fakewifi.h"

#include "core/exportcrypto.h"

#include <OsdPasswordFiles.h>
#include <OsdPasswords.h>

#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include <string>
#include <vector>

using namespace Qt::StringLiterals;
using fakedevice::FakeCard;
using fakepasswords::FakeKdf;
using fakepasswords::readContent;
using fakewifi::FakeVault;
using osc::pwexport::Content;
using osc::pwexport::Links;
using osd::PasswordFiles;
using osd::Passwords;
using osd::Secrets;
using State = Secrets::State;
using Files = osd::PasswordFilesView::State;

Q_DECLARE_METATYPE(Secrets::State)
Q_DECLARE_METATYPE(osd::PasswordFilesView::State)

namespace {

const std::string Key = Secrets::KeyPath;
const std::string UidA = "04A1B2C3D4E5F6", UidB = "04112233445566", UidC = "1B4EF15D";

osc::Bytes hex(const std::string &digits)
{
    osc::Bytes bytes;
    osc::fromHex(digits, &bytes);
    return bytes;
}

// Made up
Content twoPasswords()
{
    return {{{"Shelf", hex("11223344"), hex("AABB")}, {"Box", hex("55667788"), hex("CCDD")}},
            {{UidA, "Shelf"}},
            {{UidB, "Shelf"}, {UidB, "Box"}}};
}

std::string names(const Passwords &passwords)
{
    std::string text;
    for (const Passwords::Entry &entry : passwords.entries())
        text += (text.empty() ? "" : ", ") + entry.password.name + (entry.backedUp ? "+" : "");
    return text;
}

struct Setup
{
    FakeCard card;
    FakeVault vault;
    Passwords passwords{secrets()};
    Passwords::Merged merged;

    Secrets secrets() { return Secrets(card.storage(), vault.hooks()); }
    void filled()
    {
        QCOMPARE(passwords.open(), State::Ok);
        QCOMPARE(passwords.merge(twoPasswords(), true, &merged), State::Ok);
    }
    // As after a restart
    State again() { return passwords.open(); }
};

const std::string Pass = "twelve chars", Dir = std::string(PasswordFiles::Dir) + '/';

struct FileSetup : Setup
{
    explicit FileSetup(bool real = false)
    {
        kdf.real = real;
#ifdef OMNISPOOL_HAVE_SODIUM
        hooks = real ? vault.sodiumHooks() : vault.hooks();
#endif
    }
    FakeKdf kdf;
    Secrets::Hooks hooks = vault.hooks();
    const Content *contentRead = nullptr; // instead of that of the file
    PasswordFiles &files()
    {
        if (!m_files)
            m_files = std::make_unique<PasswordFiles>(
                card.storage(),
                PasswordFiles::Hooks{kdf.hooks(), hooks, corebridge::parseJsonObject,
                                     [this](const osc::Bytes &text, Content *content) {
                                         const auto state = readContent(text, content);
                                         if (contentRead)
                                             *content = *contentRead;
                                         return state;
                                     }},
                &passwords);
        return *m_files;
    }
    const osd::PasswordFilesView &view() { return files().view(); }
    std::string message() { return view().message.source(); }
    void exported()
    {
        files().exportAll(Pass);
        files().tick();
        QCOMPARE(view().state, Files::Done);
    }
    void import(const std::string &name, const std::string &pass = Pass)
    {
        files().importFile(name, pass);
        files().tick();
    }
    // File of another device
    void given(const Content &content = twoPasswords(), const std::string &name = "a.json")
    {
        FileSetup other;
        other.vault.drawn = 500;
        QCOMPARE(other.passwords.open(), State::Ok);
        QCOMPARE(other.passwords.merge(content, true, &other.merged), State::Ok);
        other.exported();
        card.files[Dir + name] = other.card.files[Dir + "omnispool-passwords-001.json"];
    }

private:
    std::unique_ptr<PasswordFiles> m_files;
};

} // namespace

class TestDevicePasswords : public QObject
{
    Q_OBJECT

private slots:
    void nothingStored();
    void merges();
    void mergesAgain();
    void mergeRenames();
    void mergeLongNames();
    void mergeLinks();
    void mergeBadLinks();
    void asksForKey();
    void keepsOtherKey();
    void notReadable_data();
    void notReadable();
    void failsUnchanged_data();
    void failsUnchanged();
    void full();
    void links();
    void linksRefused();
    void removes();
    void creates();
    void createRefused();
    void createAsksForKey();
    void createNeverFactory();
    void createFull();
    void forTags();
    void refused();
    void backedUp();
    void newerFields();
    void damaged_data();
    void damaged();
    void erases();
    void closed();
    void texts();

    void exportsAndImports();
    void exportNumbers();
    void exportFails_data();
    void exportFails();
    void exportKeepsWarning();
    void importAsksForKey();
    void importTooMany();
    void importRefused_data();
    void importRefused();
    void importTooLarge();
    void importWrongPassphrase();
    void importNoMemory();
    void importWithoutCard();
    void importOtherKey();
    void importTexts();
    void busy();
    void listsFiles();
    void removesFile();
    void withApp();
    void suggestions();
};

void TestDevicePasswords::nothingStored()
{
    Setup s;
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(!s.passwords.stored());
    QVERIFY(!s.passwords.isOpen());
    QCOMPARE(s.passwords.open(), State::Ok);
    QVERIFY(s.passwords.isOpen());
    QVERIFY(s.passwords.entries().empty());
    QCOMPARE(s.passwords.merge(twoPasswords(), true, &s.merged), State::NoCard);
    QVERIFY(s.passwords.entries().empty());
    QVERIFY(s.vault.records.empty());
}

void TestDevicePasswords::merges()
{
    Setup s;
    s.filled();
    QCOMPARE(s.merged.added, 2);
    QCOMPARE(s.merged.renamed, 0);
    for (int i = 0; i < 2; ++i) {
        QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
        QCOMPARE(s.passwords.entries()[1].password.pwd, hex("55667788"));
        QCOMPARE(s.passwords.entries()[1].password.pack, hex("CCDD"));
        QCOMPARE(s.passwords.forUid(UidA), std::string("Shelf"));
        QCOMPARE(s.passwords.forUid("04a1b2c3d4e5f6"), std::string("Shelf"));
        QCOMPARE(s.passwords.forUid(UidB), std::string());
        QVERIFY(s.passwords.pendingForUid(UidB) == (std::vector<std::string>{"Shelf", "Box"}));
        QCOMPARE(s.passwords.tags("Shelf"), 2);
        QCOMPARE(s.passwords.tags("Box"), 1);
        QCOMPARE(s.passwords.tags("x"), 0);
        const Content content = s.passwords.content();
        QVERIFY(content.linked == twoPasswords().linked);
        QVERIFY(content.pending == twoPasswords().pending);
        QCOMPARE(content.passwords.size(), size_t(2));
        QCOMPARE(s.again(), State::Ok);
    }
    const osc::Bytes &record = s.vault.records["tags"];
    QVERIFY(record.find("Shelf") == std::string::npos);
    QVERIFY(record.find(hex("11223344")) == std::string::npos);
}

void TestDevicePasswords::mergesAgain()
{
    Setup s;
    s.filled();
    const osc::Bytes before = s.vault.records["tags"];
    QCOMPARE(s.passwords.merge(twoPasswords(), false, &s.merged), State::Ok);
    QCOMPARE(s.merged.added, 0);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
    QCOMPARE(s.vault.records["tags"], before); // nothing to store
}

void TestDevicePasswords::mergeRenames()
{
    Setup s;
    s.filled();
    Content other;
    other.passwords = {{"Shelf", hex("00000001"), hex("AABB")}, {"Box", hex("55667788"), hex("0001")}};
    other.linked = {{UidA, "Shelf"}, {UidC, "Box"}};
    QCOMPARE(s.passwords.merge(other, false, &s.merged), State::Ok);
    QCOMPARE(s.merged.added, 2);
    QCOMPARE(s.merged.renamed, 2);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+, Shelf (2)+, Box (2)+"));
    // Not known which one the tag has
    QCOMPARE(s.passwords.forUid(UidA), std::string("Shelf"));
    QVERIFY(s.passwords.pendingForUid(UidA) == std::vector<std::string>{"Shelf (2)"});
    QCOMPARE(s.passwords.forUid(UidC), std::string("Box (2)"));
    // The same file again: known by now
    other.linked.push_back({UidB, "Shelf"});
    QCOMPARE(s.passwords.merge(other, false, &s.merged), State::Ok);
    QCOMPARE(s.merged.added, 0);
    QCOMPARE(s.passwords.entries().size(), size_t(4));
    const std::vector<std::string> pending = s.passwords.pendingForUid(UidB);
    QCOMPARE(pending.back(), std::string("Shelf (2)"));
    // Another name of its own is kept
    other.passwords = {{"Own", hex("55667788"), hex("0001")}};
    QCOMPARE(s.passwords.merge(other, false, &s.merged), State::Ok);
    QCOMPARE(s.merged.added, 1);
}

void TestDevicePasswords::mergeLongNames()
{
    Setup s;
    s.filled();
    const std::string name = std::string(62, 'x') + "ü";
    Content content;
    for (const char *pwd : {"00000001", "00000002", "00000003"})
        content.passwords.push_back({name, hex(pwd), hex("AABB")});
    content.passwords.push_back({std::string(65, 'y'), hex("00000004"), hex("AABB")});
    content.passwords.push_back({"a\tb", hex("00000005"), hex("AABB")});
    content.linked = {{UidC, "a\tb"}};
    QCOMPARE(s.passwords.merge(content, false, &s.merged), State::Ok);
    QCOMPARE(s.merged.added, 5);
    QCOMPARE(s.merged.renamed, 4);
    QCOMPARE(names(s.passwords), "Shelf+, Box+, " + name + "+, " + std::string(60, 'x') + " (2)+, "
                                     + std::string(60, 'x') + " (3)+, ?+, ? (2)+");
    QCOMPARE(s.passwords.forUid(UidC), std::string("? (2)"));
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(s.passwords.entries().size(), size_t(7));
}

void TestDevicePasswords::mergeLinks()
{
    Setup s;
    s.filled();
    Content content = twoPasswords();
    content.linked = {{UidA, "Box"}, {UidB, "Box"}, {UidC, "Box"}};
    content.pending = {{UidA, "Box"}, {UidA, "Shelf"}, {UidC, "Shelf"}};
    QCOMPARE(s.passwords.merge(content, false, &s.merged), State::Ok);
    QCOMPARE(s.passwords.forUid(UidA), std::string("Shelf"));
    QVERIFY(s.passwords.pendingForUid(UidA) == std::vector<std::string>{"Box"});
    QCOMPARE(s.passwords.forUid(UidB), std::string());
    QVERIFY(s.passwords.pendingForUid(UidB) == (std::vector<std::string>{"Shelf", "Box"}));
    QCOMPARE(s.passwords.forUid(UidC), std::string("Box"));
    QVERIFY(s.passwords.pendingForUid(UidC) == std::vector<std::string>{"Shelf"});
}

void TestDevicePasswords::mergeBadLinks()
{
    Setup s;
    Content content = twoPasswords();
    content.linked = {{"", "Box"}, {"04A1", "Box"}, {"04A1B2C3D4E5FX", "Box"}, {UidA + "00", "Box"},
                      {UidA, "Other"}, {"04a1b2c3d4e5f6", "Box"}};
    content.pending = {{"x", "Box"}, {UidB, "Other"}};
    QCOMPARE(s.passwords.open(), State::Ok);
    QCOMPARE(s.passwords.merge(content, true, &s.merged), State::Ok);
    QVERIFY(s.passwords.content().linked == (Links{{UidA + "00", "Box"}, {UidA, "Box"}}));
    QVERIFY(s.passwords.content().pending.empty());
    QCOMPARE(s.again(), State::Ok);
}

void TestDevicePasswords::asksForKey()
{
    Setup s;
    QCOMPARE(s.passwords.open(), State::Ok);
    QCOMPARE(s.passwords.merge(twoPasswords(), false, &s.merged), State::NoKey);
    QCOMPARE(s.passwords.last(), State::NoKey);
    QVERIFY(s.passwords.entries().empty());
    QVERIFY(!s.card.files.count(Key));
    QCOMPARE(s.passwords.merge(twoPasswords(), true, &s.merged), State::Ok);
    QVERIFY(s.card.files.count(Key));
}

// A card with another key, or without one
void TestDevicePasswords::keepsOtherKey()
{
    Setup s;
    s.filled();
    const osc::Bytes record = s.vault.records["tags"];
    FakeCard other;
    FakeVault otherVault;
    otherVault.drawn = 1000;
    QCOMPARE(Secrets(other.storage(), otherVault.hooks()).write("x", {}, true), State::Ok);
    for (const bool withKey : {true, false}) {
        if (withKey)
            s.card.files[Key] = other.files[Key];
        else
            s.card.files.erase(Key);
        const State wanted = withKey ? State::OtherKey : State::NoKey;
        Content content;
        content.passwords = {{"New", hex("00000001"), hex("AABB")}};
        QCOMPARE(s.passwords.merge(content, true, &s.merged), wanted);
        QVERIFY(!s.passwords.addPendingForUid(UidC, "Box"));
        QCOMPARE(s.passwords.last(), wanted);
        QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
        QCOMPARE(s.vault.records["tags"], record);
        QCOMPARE(s.card.files.count(Key), size_t(withKey)); // no second key
    }
    QCOMPARE(s.again(), State::NoKey);
    QVERIFY(!s.passwords.isOpen());
    QVERIFY(s.passwords.entries().empty());
}

void TestDevicePasswords::notReadable_data()
{
    QTest::addColumn<int>("fault");
    QTest::addColumn<State>("state");
    QTest::newRow("no card") << 0 << State::NoCard;
    QTest::newRow("no key file") << 1 << State::NoKey;
    QTest::newRow("flash") << 2 << State::NotReadable;
    QTest::newRow("changed record") << 3 << State::Damaged;
    QTest::newRow("empty record") << 4 << State::Damaged;
    QTest::newRow("newer record") << 5 << State::Newer;
}

void TestDevicePasswords::notReadable()
{
    QFETCH(const int, fault);
    QFETCH(const State, state);
    Setup s;
    s.filled();
    switch (fault) {
    case 0: s.card.state = osd::Storage::State::NoCard; break;
    case 1: s.card.files.erase(Key); break;
    case 2: s.vault.loadFails = true; break;
    case 3: s.vault.records["tags"].back() ^= 1; break;
    case 4: s.vault.records["tags"].clear(); break;
    case 5: s.vault.records["tags"][0] = 2; break;
    }
    const auto record = s.vault.records;
    // Also while it is open
    QCOMPARE(s.passwords.remove("Box"), state);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
    QCOMPARE(s.again(), state);
    QVERIFY(s.passwords.stored());
    QVERIFY(!s.passwords.isOpen());
    QVERIFY(s.passwords.entries().empty());
    QCOMPARE(s.passwords.merge(twoPasswords(), true, &s.merged), State::NotStored);
    QVERIFY(s.vault.records == record);
}

void TestDevicePasswords::failsUnchanged_data()
{
    QTest::addColumn<bool>("random");
    QTest::newRow("flash full") << false;
    QTest::newRow("no random numbers") << true;
}

void TestDevicePasswords::failsUnchanged()
{
    QFETCH(const bool, random);
    Setup s;
    s.filled();
    const Content before = s.passwords.content();
    (random ? s.vault.radio : s.vault.full) = !random;
    const State why = random ? State::NoRandom : State::NotStored;
    QVERIFY(!s.passwords.addPendingForUid(UidC, "Box"));
    QCOMPARE(s.passwords.last(), why);
    s.passwords.setForUid(UidC, "Box");
    QCOMPARE(s.passwords.last(), why);
    s.passwords.clearUid(UidA);
    QCOMPARE(s.passwords.last(), why);
    QCOMPARE(s.passwords.remove("Box"), why);
    QCOMPARE(s.passwords.create("New", false), why);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
    QVERIFY(s.passwords.content().linked == before.linked);
    QVERIFY(s.passwords.content().pending == before.pending);
}

void TestDevicePasswords::full()
{
    Setup s;
    s.filled();
    Content many;
    for (int i = 0; i < 300; ++i)
        many.passwords.push_back({"n" + std::to_string(i), hex("00000001"), hex("AABB")});
    QCOMPARE(s.passwords.merge(many, false, &s.merged), State::Full);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
    // Too long for the record
    many.passwords.clear();
    for (int i = 0; i < 60; ++i)
        many.passwords.push_back({std::string(60, 'n') + std::to_string(i), hex("00000001"), hex("AABB")});
    QCOMPARE(s.passwords.merge(many, false, &s.merged), State::Full);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
    many.passwords.resize(50);
    QCOMPARE(s.passwords.merge(many, false, &s.merged), State::Ok);
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(s.passwords.entries().size(), size_t(52));
}

void TestDevicePasswords::links()
{
    Setup s;
    s.filled();
    QVERIFY(s.passwords.contains("Box"));
    QVERIFY(!s.passwords.contains("box"));
    QVERIFY(s.passwords.addPendingForUid("1b4ef15d", "Box"));
    QVERIFY(s.passwords.addPendingForUid(UidC, "Shelf"));
    QVERIFY(s.passwords.addPendingForUid(UidC, "Box")); // twice
    QCOMPARE(s.again(), State::Ok);
    QVERIFY(s.passwords.pendingForUid(UidC) == (std::vector<std::string>{"Box", "Shelf"}));
    s.passwords.setForUid("1b4ef15d", "Shelf");
    QCOMPARE(s.passwords.last(), State::Ok);
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(s.passwords.forUid(UidC), std::string("Shelf"));
    QVERIFY(s.passwords.pendingForUid(UidC).empty());
    s.passwords.setForUid(UidC, "Box");
    QCOMPARE(s.passwords.forUid(UidC), std::string("Box"));
    s.passwords.clearUid("1b4ef15d");
    s.passwords.clearUid(UidB);
    QCOMPARE(s.again(), State::Ok);
    QVERIFY(s.passwords.content().linked == (Links{{UidA, "Shelf"}}));
    QVERIFY(s.passwords.content().pending.empty());
}

void TestDevicePasswords::linksRefused()
{
    Setup s;
    s.filled();
    const osc::Bytes record = s.vault.records["tags"];
    QVERIFY(!s.passwords.addPendingForUid(UidC, "Other"));
    QVERIFY(!s.passwords.addPendingForUid("", "Box"));
    QVERIFY(!s.passwords.addPendingForUid("04A1B2", "Box"));
    s.passwords.setForUid(UidA, "Other");
    s.passwords.setForUid("zz", "Box");
    s.passwords.clearUid(UidC);
    QCOMPARE(s.passwords.remove("Other"), State::Ok);
    QCOMPARE(s.passwords.forUid(UidA), std::string("Shelf"));
    QCOMPARE(s.vault.records["tags"], record);
}

void TestDevicePasswords::removes()
{
    Setup s;
    s.filled();
    QCOMPARE(s.passwords.remove("Shelf"), State::Ok);
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(names(s.passwords), std::string("Box+"));
    QVERIFY(s.passwords.content().linked.empty());
    QVERIFY(s.passwords.content().pending == (Links{{UidB, "Box"}}));
    // Slots stay as they were
    QCOMPARE(int(s.passwords.entries()[0].slot), 1);
    Content content;
    content.passwords = {{"New", hex("00000001"), hex("AABB")}};
    QCOMPARE(s.passwords.merge(content, false, &s.merged), State::Ok);
    QCOMPARE(int(s.passwords.entries()[1].slot), 0);
    QCOMPARE(s.passwords.tags("New"), 0);
    // The last one takes the record along
    QCOMPARE(s.passwords.remove("Box"), State::Ok);
    QVERIFY(s.passwords.stored());
    s.vault.eraseFails = true;
    QCOMPARE(s.passwords.remove("New"), State::NotStored);
    QCOMPARE(names(s.passwords), std::string("New+"));
    s.vault.eraseFails = false;
    QCOMPARE(s.passwords.remove("New"), State::Ok);
    QVERIFY(!s.passwords.stored());
    s.card.state = osd::Storage::State::NoCard;
    QCOMPARE(s.again(), State::Ok);
}

void TestDevicePasswords::backedUp()
{
    Setup s;
    // One of a device without export
    QCOMPARE(s.secrets().write("tags", {{1, std::string("\x05\0", 2) + hex("11223344AABB") + "Shelf"},
                                        {1, std::string("\x06\x81", 2) + hex("55667788CCDD") + "Box"}},
                               true),
             State::Ok);
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(names(s.passwords), std::string("Shelf, Box+"));
    // In a file the user has
    Content content;
    content.passwords = {twoPasswords().passwords[0]};
    QCOMPARE(s.passwords.merge(content, false, &s.merged), State::Ok);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
    QCOMPARE(s.passwords.setBackedUp(), State::Ok);
    Secrets::Fields fields;
    QCOMPARE(s.secrets().read("tags", &fields), State::Ok);
    QCOMPARE(fields[0].second.substr(0, 2), std::string("\x05\x01"));
    QCOMPARE(fields[1].second.substr(0, 2), std::string("\x06\x81")); // unknown flag kept
}

void TestDevicePasswords::newerFields()
{
    Setup s;
    const std::string one = std::string("\x01\0", 2) + hex("11223344AABB") + "Shelf",
                      two = std::string("\x02\0", 2) + hex("55667788CCDD") + "Box";
    QCOMPARE(s.secrets().write("tags", {{1, one}, {1, two}, {9, "\x01new"}, {9, "\x02old"}}, true), State::Ok);
    QCOMPARE(s.again(), State::Ok);
    s.passwords.setForUid(UidC, "Shelf");
    QCOMPARE(s.passwords.remove("Box"), State::Ok);
    Secrets::Fields fields;
    QCOMPARE(s.secrets().read("tags", &fields), State::Ok);
    QVERIFY(fields == (Secrets::Fields{{1, one}, {2, "\x01" + hex(UidC)}, {9, "\x01new"}}));
}

void TestDevicePasswords::damaged_data()
{
    QTest::addColumn<Secrets::Fields>("fields");
    const std::string good = std::string("\x01\0", 2) + hex("11223344AABB") + "Shelf";
    QTest::newRow("no name") << Secrets::Fields{{1, good.substr(0, 8)}};
    QTest::newRow("short") << Secrets::Fields{{1, good.substr(0, 5)}};
    QTest::newRow("empty field") << Secrets::Fields{{1, good}, {2, ""}};
    QTest::newRow("name with a tab") << Secrets::Fields{{1, good + "\t"}};
    QTest::newRow("slot twice") << Secrets::Fields{{1, good}, {1, good + "x"}};
    QTest::newRow("name twice") << Secrets::Fields{{1, good}, {1, "\x02" + good.substr(1)}};
    QTest::newRow("link without password") << Secrets::Fields{{1, good}, {2, "\x02" + hex(UidA)}};
    QTest::newRow("link before password") << Secrets::Fields{{2, "\x01" + hex(UidA)}, {1, good}};
    QTest::newRow("short UID") << Secrets::Fields{{1, good}, {3, "\x01" + hex("0411")}};
}

void TestDevicePasswords::damaged()
{
    QFETCH(const Secrets::Fields, fields);
    Setup s;
    QCOMPARE(s.secrets().write("tags", fields, true), State::Ok);
    QCOMPARE(s.again(), State::Damaged);
    QVERIFY(s.passwords.entries().empty());
}

void TestDevicePasswords::erases()
{
    Setup s;
    s.filled();
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(s.passwords.eraseAll());
    QVERIFY(!s.passwords.stored());
    QVERIFY(!s.passwords.isOpen());
    QCOMPARE(s.passwords.open(), State::Ok);
    QVERIFY(s.passwords.entries().empty());
}

void TestDevicePasswords::closed()
{
    Setup s;
    s.filled();
    s.passwords.close();
    QVERIFY(!s.passwords.isOpen());
    QVERIFY(s.passwords.stored());
    QVERIFY(!s.passwords.contains("Box"));
    QCOMPARE(s.passwords.forUid(UidA), std::string());
    QVERIFY(!s.passwords.addPendingForUid(UidA, "Box"));
    QCOMPARE(s.passwords.merge(twoPasswords(), true, &s.merged), State::NotStored);
    QCOMPARE(s.passwords.setBackedUp(), State::NotStored);
}

void TestDevicePasswords::texts()
{
    QVERIFY(Passwords::text(State::Ok).isEmpty());
    std::vector<std::string> seen;
    for (const State state : {State::NoCard, State::NoFileSystem, State::NoKey, State::OtherKey, State::BadKey,
                              State::Newer, State::Damaged, State::KeyNotSaved, State::NotStored, State::NotReadable, State::Full,
                              State::NoRandom}) {
        const std::string text = Passwords::text(state).source();
        QVERIFY2(std::find(seen.begin(), seen.end(), text) == seen.end(), text.c_str());
        seen.push_back(text);
    }
}

// ---- Export files

void TestDevicePasswords::exportsAndImports()
{
    FileSetup s;
    s.filled();
    s.passwords.close();
    unsigned revision = s.files().revision();
    s.kdf.slow = true;
    s.files().exportAll(Pass);
    QCOMPARE(s.view().state, Files::Working);
    QVERIFY(s.view().exporting);
    QVERIFY(s.files().revision() != revision);
    revision = s.files().revision();
    s.files().tick();
    QCOMPARE(s.view().state, Files::Working);
    QCOMPARE(s.files().revision(), revision);
    s.files().finish(); // not now
    QCOMPARE(s.view().state, Files::Working);
    s.kdf.slow = false;
    s.files().tick();
    QCOMPARE(s.view().state, Files::Done);
    QCOMPARE(s.view().file, std::string("omnispool-passwords-001.json"));
    QVERIFY(!s.passwords.isOpen());
    const osc::Bytes file = s.card.files[Dir + s.view().file];
    osc::JsonObject json;
    osc::pwexport::File parsed;
    QVERIFY(corebridge::parseJsonObject(file, &json));
    QVERIFY(osc::pwexport::readFile(json, osc::pwexport::Device.memory, &parsed) == osc::pwexport::State::Ok);
    QCOMPARE(parsed.cost.passes, osc::pwexport::Device.passes);
    QCOMPARE(parsed.cost.memory, osc::pwexport::Device.memory);
    QVERIFY(file.find("Shelf") == std::string::npos);

    FileSetup other;
    other.vault.drawn = 700;
    QCOMPARE(other.secrets().write("wifi", {}, true), State::Ok); // has a key
    other.card.files[Dir + "x.JSON"] = file;
    other.import("x.JSON");
    QCOMPARE(other.view().state, Files::Done);
    QVERIFY(!other.view().exporting);
    QCOMPARE(other.view().file, std::string("x.JSON"));
    QVERIFY(!other.passwords.isOpen());
    QCOMPARE(other.again(), State::Ok);
    QCOMPARE(names(other.passwords), std::string("Shelf+, Box+"));
    QVERIFY(other.passwords.content().linked == twoPasswords().linked);
    QVERIFY(other.passwords.content().pending == twoPasswords().pending);
    other.files().finish();
    QCOMPARE(other.view().state, Files::Idle);
    QVERIFY(other.view().file.empty());
}

void TestDevicePasswords::exportNumbers()
{
    FileSetup s;
    s.filled();
    s.card.files[Dir + "omnispool-passwords-abc.json"] = s.card.files[Dir + "omnispool-passwords-.json"] =
        s.card.files[Dir + "omnispool-passwords-0999999.json"] = s.card.files[Dir + "x-9.json"] = "kept";
    for (const char *name : {"001", "002", "003"}) {
        s.exported();
        QCOMPARE(s.view().file, std::string("omnispool-passwords-") + name + ".json");
    }
    s.card.files[Dir + "OMNISPOOL-PASSWORDS-0041.JSON"] = "kept";
    s.exported();
    QCOMPARE(s.view().file, std::string("omnispool-passwords-042.json"));
    s.card.files[Dir + "omnispool-passwords-999.json"] = "kept";
    s.exported();
    QCOMPARE(s.view().file, std::string("omnispool-passwords-1000.json"));
    int kept = 0;
    for (const auto &[path, content] : s.card.files)
        kept += content == "kept";
    QCOMPARE(kept, 6);
}

void TestDevicePasswords::exportFails_data()
{
    QTest::addColumn<int>("fault");
    QTest::newRow("no card") << 0;
    QTest::newRow("card gone meanwhile") << 1;
    QTest::newRow("card full") << 2;
    QTest::newRow("write error") << 3;
    QTest::newRow("no memory") << 4;
    QTest::newRow("short export password") << 5;
    QTest::newRow("no random numbers") << 6;
    QTest::newRow("folder not readable") << 7;
    QTest::newRow("record damaged") << 8;
}

void TestDevicePasswords::exportFails()
{
    QFETCH(const int, fault);
    FileSetup s;
    s.filled();
    s.passwords.close();
    using Written = osd::Storage::Written;
    switch (fault) {
    case 0: s.card.state = osd::Storage::State::NoCard; break;
    case 2: s.card.fault = Written::Full; break;
    case 3: s.card.fault = Written::Failed; break;
    case 4: s.kdf.noMemory = true; break;
    case 6: s.vault.radio = false; break;
    case 8: s.vault.records["tags"].back() ^= 1; break;
    }
    s.files().exportAll(fault == 5 ? "eleven char" : Pass);
    if (fault == 1)
        s.card.state = osd::Storage::State::NoCard;
    if (fault == 7)
        s.card.onRead = [&s] { s.card.readFaults = 1; }; // after the key file
    s.files().tick();
    QCOMPARE(s.view().state, Files::Failed);
    QVERIFY(s.view().exporting);
    QVERIFY(!s.message().empty());
    QVERIFY(s.message() != Passwords::text(State::NotStored).source());
    QVERIFY(!s.passwords.isOpen());
    QCOMPARE(s.card.files.size(), size_t(1)); // only the key file
}

// Exported, but the mark could not be stored
void TestDevicePasswords::exportKeepsWarning()
{
    FileSetup s;
    QCOMPARE(s.secrets().write("tags", {{1, std::string("\x05\0", 2) + hex("11223344AABB") + "Shelf"}}, true), State::Ok);
    s.vault.full = true;
    s.exported();
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(names(s.passwords), std::string("Shelf"));
    s.vault.full = false;
    s.exported();
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(names(s.passwords), std::string("Shelf+"));
}

void TestDevicePasswords::importAsksForKey()
{
    FileSetup s;
    s.given();
    s.import("a.json");
    QCOMPARE(s.view().state, Files::AskKey);
    QVERIFY(!s.card.files.count(Key));
    s.files().answerKey(false);
    QCOMPARE(s.view().state, Files::Idle);
    QVERIFY(s.vault.records.empty());
    s.files().answerKey(true); // too late
    QCOMPARE(s.view().state, Files::Idle);
    s.import("a.json");
    s.files().answerKey(true);
    QCOMPARE(s.view().state, Files::Done);
    QVERIFY(s.card.files.count(Key));
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+"));
}

// Too much: neither a question nor a key file
void TestDevicePasswords::importTooMany()
{
    FileSetup s;
    s.given();
    Content many;
    for (int i = 0; i < 60; ++i)
        many.passwords.push_back({std::string(60, 'n') + std::to_string(i), hex("00000001"), hex("AABB")});
    s.contentRead = &many;
    s.import("a.json");
    QCOMPARE(s.view().state, Files::Failed);
    QVERIFY(s.message().find("do not fit") != std::string::npos);
    QVERIFY(!s.card.files.count(Key));
    many.passwords.resize(40);
    s.import("a.json");
    QCOMPARE(s.view().state, Files::AskKey);
}

void TestDevicePasswords::importRefused_data()
{
    QTest::addColumn<QByteArray>("from");
    QTest::addColumn<QByteArray>("to");
    QTest::addColumn<QByteArray>("message");
    const QByteArray foreign = "The file is not an OmniSpool password export.",
                     damaged = "The password export is damaged.", wrong = "Wrong export password or damaged file.";
    QTest::newRow("no JSON") << QByteArray("{") << QByteArray() << foreign;
    QTest::newRow("another file") << QByteArray("\"format\"") << QByteArray("\"kind\"") << foreign;
    QTest::newRow("newer version") << QByteArray("\"version\":1") << QByteArray("\"version\":2") << foreign;
    QTest::newRow("no salt") << QByteArray("\"salt\"") << QByteArray("\"xalt\"") << damaged;
    QTest::newRow("passes") << QByteArray("\"opslimit\":5") << QByteArray("\"opslimit\":11") << damaged;
    QTest::newRow("other passes") << QByteArray("\"opslimit\":5") << QByteArray("\"opslimit\":4") << wrong;
    QTest::newRow("for a computer") << QByteArray("7340032") << QByteArray("268435456")
                                    << QByteArray("This file is for a computer; the device has too little memory for it. "
                                                  "Export the passwords in OmniSpool again, for the display device.");
}

void TestDevicePasswords::importRefused()
{
    QFETCH(const QByteArray, from);
    QFETCH(const QByteArray, to);
    QFETCH(const QByteArray, message);
    FileSetup s;
    s.given();
    osc::Bytes &file = s.card.files[Dir + "a.json"];
    const QByteArray text = corebridge::toQByteArray(file);
    QVERIFY(text.contains(from));
    file = corebridge::toBytes(QByteArray(text).replace(from, to));
    s.import("a.json");
    QCOMPARE(s.view().state, Files::Failed);
    QCOMPARE(QByteArray::fromStdString(s.message()), message);
    QVERIFY(s.vault.records.empty());
    QVERIFY(!s.files().removeFile());
}

void TestDevicePasswords::importTooLarge()
{
    FileSetup s;
    s.given();
    osc::Bytes &file = s.card.files[Dir + "a.json"];
    file.append(PasswordFiles::MaxFile - file.size(), ' ');
    s.import("a.json");
    QCOMPARE(s.view().state, Files::AskKey);
    file += ' ';
    s.import("a.json");
    QCOMPARE(s.view().state, Files::Failed);
    QCOMPARE(s.message(), std::string("The file is not an OmniSpool password export."));
}

void TestDevicePasswords::importWrongPassphrase()
{
    FileSetup s;
    s.given();
    s.import("a.json", "twelve charz");
    QCOMPARE(s.view().state, Files::Failed);
    QVERIFY(s.view().wrongPassphrase);
    s.import("a.json");
    QCOMPARE(s.view().state, Files::AskKey);
    QVERIFY(!s.view().wrongPassphrase);
}

void TestDevicePasswords::importNoMemory()
{
    FileSetup s;
    s.given();
    s.kdf.noMemory = true;
    s.import("a.json");
    QCOMPARE(s.view().state, Files::Failed);
    QVERIFY(!s.view().wrongPassphrase);
    QVERIFY(QByteArray::fromStdString(s.message()).startsWith("Not enough free memory"));
}

void TestDevicePasswords::importWithoutCard()
{
    FileSetup s;
    s.given();
    s.import("b.json");
    QCOMPARE(s.message(), std::string("The file %1 cannot be read."));
    s.card.state = osd::Storage::State::NoFileSystem;
    s.import("a.json");
    QCOMPARE(s.view().state, Files::Failed);
    QCOMPARE(s.message(), std::string(osd::cardError(osd::Storage::State::NoFileSystem).source()));
    // Gone while the key is derived
    s.card.state = osd::Storage::State::Ready;
    s.files().importFile("a.json", Pass);
    s.card.state = osd::Storage::State::NoCard;
    s.files().tick();
    QCOMPARE(s.view().state, Files::Failed);
    QVERIFY(s.vault.records.empty());
}

void TestDevicePasswords::importOtherKey()
{
    FileSetup s;
    s.given();
    s.filled();
    const auto records = s.vault.records;
    s.card.files.erase(Key);
    s.import("a.json");
    QCOMPARE(s.view().state, Files::Failed); // no new key
    QCOMPARE(s.message(), std::string(Passwords::text(State::NoKey).source()));
    QVERIFY(!s.card.files.count(Key));
    QVERIFY(s.vault.records == records);
}

void TestDevicePasswords::importTexts()
{
    FileSetup s;
    s.filled();
    Content other = twoPasswords();
    s.given(other);
    s.import("a.json");
    QCOMPARE(s.view().message.args(), (std::vector<std::string>{"0"}));
    other.passwords[0].pwd = hex("00000001");
    other.passwords[1].name = "Third";
    other.pending.clear();
    s.given(other);
    s.import("a.json");
    QCOMPARE(s.message(), std::string("New passwords: %1, %2 of them renamed"));
    QCOMPARE(s.view().message.args(), (std::vector<std::string>{"2", "1"}));
}

void TestDevicePasswords::busy()
{
    FileSetup s;
    s.given();
    s.kdf.slow = true;
    s.files().importFile("a.json", Pass);
    s.files().exportAll(Pass); // ignored
    s.files().importFile("b.json", Pass);
    QVERIFY(!s.view().exporting);
    QCOMPARE(s.view().file, std::string("a.json"));
    s.kdf.slow = false;
    s.files().tick();
    QCOMPARE(s.view().state, Files::AskKey);
    s.kdf.busy = true; // of someone else
    s.import("a.json");
    QCOMPARE(s.view().state, Files::Failed);
}

void TestDevicePasswords::listsFiles()
{
    FileSetup s;
    std::vector<std::string> found{"x"};
    QVERIFY(s.files().list(&found).isEmpty()); // no folder yet
    QVERIFY(found.empty());
    for (const char *name : {"._b.json", "a.json", "b.JSON", "c.txt", ".json", "json", "d.json.bak"})
        s.card.files[Dir + name] = "{}";
    QVERIFY(s.files().list(&found).isEmpty());
    QVERIFY(found == (std::vector<std::string>{"b.JSON", "a.json"}));
    s.card.readFaults = 1;
    QVERIFY(!s.files().list(&found).isEmpty());
    QVERIFY(found.empty());
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(!s.files().list(&found).isEmpty());
}

void TestDevicePasswords::removesFile()
{
    FileSetup s;
    s.filled();
    s.exported();
    QVERIFY(!s.files().removeFile()); // the export stays
    s.import("omnispool-passwords-001.json");
    QCOMPARE(s.view().state, Files::Done);
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(!s.files().removeFile());
    s.card.state = osd::Storage::State::Ready;
    // Another card with a file of this name
    const std::string name = Dir + "omnispool-passwords-001.json";
    const osc::Bytes file = s.card.files[name];
    FileSetup other;
    other.vault.drawn = 500;
    other.filled();
    other.exported();
    s.card.files[name] = other.card.files[name];
    QVERIFY(!s.files().removeFile());
    QVERIFY(s.card.files.count(name));
    s.card.files[name] = file;
    QVERIFY(s.files().removeFile());
    QCOMPARE(s.card.files.size(), size_t(1));
    QVERIFY(!s.files().removeFile());
}

// Real cipher and key derivation, both ways
void TestDevicePasswords::withApp()
{
#ifdef OMNISPOOL_HAVE_SODIUM
    FileSetup s(true);
    s.filled();
    s.exported();
    QString error;
    const QByteArray plain = exportcrypto::decrypt(corebridge::toQByteArray(s.card.files[Dir + s.view().file]),
                                                   QString::fromStdString(Pass), &error);
    QVERIFY2(!plain.isEmpty(), qPrintable(error));
    Content content;
    QVERIFY(readContent(corebridge::toBytes(plain), &content) == osc::pwexport::State::Ok);
    QCOMPARE(content.passwords[1].name, std::string("Box"));
    QVERIFY(content.pending == twoPasswords().pending);

    FileSetup other(true);
    other.vault.drawn = 900;
    const QByteArray file = exportcrypto::encrypt(plain, QString::fromStdString(Pass), &error, true);
    other.card.files[Dir + "app.json"] = corebridge::toBytes(file);
    other.import("app.json", Pass + " ");
    QVERIFY(other.view().wrongPassphrase);
    other.import("app.json");
    other.files().answerKey(true);
    QCOMPARE(other.view().state, Files::Done);
    QCOMPARE(other.again(), State::Ok);
    QCOMPARE(names(other.passwords), std::string("Shelf+, Box+"));
#else
    QSKIP("built without libsodium");
#endif
}

void TestDevicePasswords::creates()
{
    Setup s;
    s.filled();
    QCOMPARE(s.passwords.create("Regal ü", false), State::Ok);
    const Passwords::Entry *entry = s.passwords.entry("Regal ü");
    QVERIFY(entry && !entry->backedUp);
    QCOMPARE(entry->password.pwd.size(), std::size_t(4));
    QCOMPARE(entry->password.pack.size(), std::size_t(2));
    const osc::Bytes digits = entry->password.pwd + entry->password.pack;
    QCOMPARE(s.passwords.create("Other", false), State::Ok);
    entry = s.passwords.entry("Other");
    QVERIFY(entry->password.pwd + entry->password.pack != digits);
    // As after a restart
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(names(s.passwords), std::string("Shelf+, Box+, Regal ü, Other"));
    entry = s.passwords.entry("Regal ü");
    QVERIFY(entry->password.pwd + entry->password.pack == digits);
    QVERIFY(!s.passwords.entry("regal ü"));
}

void TestDevicePasswords::createRefused()
{
    Setup s;
    QCOMPARE(s.passwords.create("New", true), State::NotStored); // not open
    s.filled();
    const auto records = s.vault.records;
    for (const std::string &name : {std::string(), std::string("Box"), std::string(" x"), std::string("x "),
                                    std::string("a\nb"), std::string(65, 'x'), std::string("\xC3")})
        QCOMPARE(s.passwords.create(name, true), State::NotStored);
    QVERIFY(s.vault.records == records);
    QCOMPARE(s.passwords.create(std::string(64, 'x'), false), State::Ok);
    s.card.state = osd::Storage::State::NoCard;
    QCOMPARE(s.passwords.create("New", true), State::NoCard);
    QVERIFY(!s.passwords.contains("New"));
}

void TestDevicePasswords::createAsksForKey()
{
    Setup s;
    QCOMPARE(s.passwords.open(), State::Ok);
    QCOMPARE(s.passwords.create("New", false), State::NoKey);
    QVERIFY(!s.passwords.stored());
    QVERIFY(s.card.files.empty());
    QCOMPARE(s.passwords.create("New", true), State::Ok);
    QVERIFY(s.card.files.count(Key));
    // The key is gone: never a second one
    s.card.files.clear();
    QCOMPARE(s.passwords.create("More", true), State::NoKey);
    QVERIFY(s.card.files.empty());
    QCOMPARE(names(s.passwords), std::string("New"));
}

void TestDevicePasswords::createNeverFactory()
{
    FakeCard card;
    FakeVault vault;
    Secrets::Hooks hooks = vault.hooks();
    int calls = 0;
    hooks.random = [&, random = hooks.random](std::size_t count) {
        return count == 6 && ++calls == 1 ? hex("FFFFFFFF1234") : random(count);
    };
    Passwords passwords{Secrets(card.storage(), hooks)};
    QCOMPARE(passwords.open(), State::Ok);
    QCOMPARE(passwords.create("New", true), State::Ok);
    QCOMPARE(calls, 2);
    QVERIFY(passwords.entry("New")->password.pwd != hex("FFFFFFFF"));
}

void TestDevicePasswords::createFull()
{
    Setup s;
    QCOMPARE(s.passwords.open(), State::Ok);
    State state = State::Ok;
    int count = 0;
    for (; state == State::Ok && count < 300; ++count)
        state = s.passwords.create(std::to_string(count) + std::string(60, 'x'), true);
    QCOMPARE(state, State::Full);
    QCOMPARE(s.passwords.entries().size(), std::size_t(count - 1));
    QVERIFY(count > 47);
    QCOMPARE(s.again(), State::Ok);
    QCOMPARE(s.passwords.entries().size(), std::size_t(count - 1));
}

void TestDevicePasswords::forTags()
{
    Setup s;
    osc::Text problem;
    QVERIFY(s.passwords.lookUp(UidA, &problem).empty()); // nothing stored
    QVERIFY(problem.isEmpty());
    s.filled();
    const osc::Bytes shelf = hex("11223344AABB"), box = hex("55667788CCDD");
    using All = std::vector<osc::Bytes>;
    QVERIFY(s.passwords.forTag(UidA) == All({shelf}));
    QVERIFY(s.passwords.forTag("04a1b2c3d4e5f6") == All({shelf}));
    QVERIFY(s.passwords.forTag(UidA, "Box") == All({shelf, box}));
    QVERIFY(s.passwords.forTag(UidA, "Shelf") == All({shelf}));
    QVERIFY(s.passwords.forTag(UidB) == All({shelf, box}));
    QVERIFY(s.passwords.forTag(UidC).empty());
    QVERIFY(s.passwords.forTag(UidC, "Box") == All({box}));
    QVERIFY(s.passwords.forTag(UidC, "Nobody").empty());
    QCOMPARE(s.passwords.nameFor(UidB, box), std::string("Box"));
    QCOMPARE(s.passwords.nameFor(UidA, box), std::string());
    // Left as it was
    QVERIFY(s.passwords.lookUp(UidA, &problem) == All({shelf}));
    QVERIFY(s.passwords.isOpen());
    s.passwords.close();
    QVERIFY(s.passwords.lookUp(UidB, &problem) == All({shelf, box}));
    QVERIFY(!s.passwords.isOpen());
    QVERIFY(problem.isEmpty());
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(s.passwords.lookUp(UidA, &problem).empty());
    QCOMPARE(problem.render(), Passwords::text(State::NoCard).render());
    QVERIFY(!s.passwords.isOpen());
}

// By a tag that counts them
void TestDevicePasswords::refused()
{
    Setup s;
    s.filled();
    const osc::Bytes shelf = hex("11223344AABB"), box = hex("55667788CCDD");
    using All = std::vector<osc::Bytes>;
    std::string next = "x";
    QCOMPARE(s.passwords.refusedFirst(UidC, {}, &next), std::string());
    QCOMPARE(next, std::string());
    QCOMPARE(s.passwords.refusedFirst(UidB, {}, &next), std::string("Shelf"));
    QCOMPARE(next, std::string("Box"));
    QVERIFY(s.passwords.forTag(UidB) == All({box, shelf}));
    QVERIFY(s.passwords.forTag(UidA, "Box") == All({shelf, box})); // another tag
    // Also after the next opening
    s.passwords.close();
    s.passwords.open();
    QVERIFY(s.passwords.forTag(UidB) == All({box, shelf}));
    QCOMPARE(s.passwords.refusedFirst(UidB, {}, &next), std::string("Box"));
    QCOMPARE(next, std::string());
    QVERIFY(s.passwords.forTag(UidB) == All({shelf, box}));
    // Until something changes
    s.passwords.refusedFirst(UidB, {}, &next);
    QVERIFY(s.passwords.forTag(UidB) == All({box, shelf}));
    QCOMPARE(s.passwords.create("New", false), State::Ok);
    QVERIFY(s.passwords.forTag(UidB) == All({shelf, box}));
    // A single one
    QCOMPARE(s.passwords.refusedFirst(UidA, {}, &next), std::string("Shelf"));
    QCOMPARE(next, std::string());
}

void TestDevicePasswords::suggestions()
{
    int calls = 0;
    const auto random = [&calls](std::size_t count) {
        osc::Bytes bytes;
        for (std::size_t i = 0; i < count; ++i)
            bytes += static_cast<char>(calls == 0 ? 253 + i % 3 : i); // first: only unfair ones
        ++calls;
        return bytes;
    };
    const std::string text = PasswordFiles::suggestion(random);
    QCOMPARE(text, std::string("abcd efgh jkmn pqrs"));
    QCOMPARE(calls, 2);
    QVERIFY(osc::pwexport::isDevicePassphrase(text));
    QVERIFY(PasswordFiles::suggestion([](std::size_t) { return osc::Bytes(); }).empty());
}

QTEST_GUILESS_MAIN(TestDevicePasswords)
#include "tst_devicepasswords.moc"

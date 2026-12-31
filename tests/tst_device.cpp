#include "fakedevice.h"
#include "fakeoriginals.h"
#include "fakewifi.h"
#include "realoriginals.h"

#include <OsdArbiter.h>
#include <OsdFilament.h>
#include <OsdMode.h>
#include <OsdSounds.h>
#include "../data/OsdOpenPrintTag.h"
#include "../data/OsdTigerTag.h"

#include <QTemporaryDir>

#include <memory>

using namespace Qt::StringLiterals;
using namespace fakedevice;

namespace {

using Tag = osd::View::Tag;
using State = osd::View::State;
using Content = osc::taganalysis::Content;
constexpr osc::database::Kind Bambu = osc::database::Kind::Bambu;

bool ended(const Device &d)
{
    const State s = d.session.view().state;
    return s == State::Done || s == State::Refused || s == State::Failed || s == State::Ask || s == State::None;
}

// Two passwords of the device, both not exported
struct Saved
{
    fakedevice::FakeCard card;
    fakewifi::FakeVault vault;
    osd::Passwords passwords{osd::Secrets(card.storage(), vault.hooks())};

    explicit Saved(Device *d)
    {
        d->passwords = &passwords;
        if (passwords.open() != osd::Secrets::State::Ok || passwords.create("Shelf", true) != osd::Secrets::State::Ok
            || passwords.create("Box", false) != osd::Secrets::State::Ok)
            qFatal("no passwords");
        passwords.close();
    }
    osc::Bytes digits(const std::string &name)
    {
        passwords.open();
        const osd::Passwords::Entry *entry = passwords.entry(name);
        const osc::Bytes found = entry ? entry->password.pwd + entry->password.pack : osc::Bytes();
        passwords.close();
        return found;
    }
    // "linked/pending, pending"
    std::string links(const std::string &uid)
    {
        passwords.open();
        std::string text = passwords.forUid(uid);
        for (const std::string &name : passwords.pendingForUid(uid))
            text += "/" + name;
        passwords.close();
        return text;
    }
};

} // namespace

class TestDevice : public QObject
{
    Q_OBJECT

private slots:
    void startsWithPing();
    void readerPluggedInLater();
    void readerUnplugged();
    void openSpoolCards();
    void otherCards_data();
    void otherCards();
    void nfcVCard();
    void tagLiftedAndSwapped();
    void lastTagStays();
    void lastTagAfterWriting();
    void lastTagNeverOld();
    void lastTagChangedElsewhere();
    void lyingTagOnlyRead();
    void failedAnalysisRepeated();
    void repeatedWithoutPassword();
    void movingTag();
    void severalTags();
    void shortWaitForReads();
    void oneFailure();
    void pcUsesReader();
    void busyReply();
    void silentReader();
    void resetNtag();
    void resetClassic();
    void resetBambuClone();
    void resetCloneSwapped();
    void resetDeclined();
    void resetRefused();
    void resetOtherTag();
    void refusedTagAgain();
    void nextTagAfterResult();
    void readerChangedAtResult();
    void resetWaitsForTag();
    void resetTagLost();
    void resetSilentReader();
    void resetWhilePcWorks();
    void progressEvents();
    void lateReplies();
    void misuse();
    void tooLongCommand();
    void unansweredQuestion();
    void writeTags_data();
    void writeBar_data();
    void writeBar();
    void writeTags();
    void writeRefused_data();
    void writeRefused();
    void writeLock_data();
    void writeLock();
    void writeNewCc();
    void writeTagChanged();
    void writeSilentReader();
    void writeNextTag();
    void writeSameTagOnce();
    void writeInvalid();
    void openSpoolTile();
    void passwordWrites_data();
    void passwordWrites();
    void passwordReset_data();
    void passwordReset();
    void passwordInDirectory();
    void openSpoolTooLarge();
    void passwordWrongType_data();
    void passwordWrongType();
    void passwordUnknown_data();
    void passwordUnknown();
    void passwordNotStarted();
    void passwordNotNoted_data();
    void passwordNotNoted();
    void passwordCardPulled();
    void passwordRemovedWithCc();
    void passwordFactory();
    void passwordOnlyForPassword();
    void passwordReadProtected();
    void passwordLimitedTries();
    void passwordLimitedPending_data();
    void passwordLimitedPending();
    void passwordHalfReset_data();
    void passwordHalfReset();
    void passwordOtherFamily();
    void resetWithoutCard();
    void passwordReadAgain();
    void passwordBreaks_data();
    void passwordBreaks();
    void passwordsClosed();
    void pickColor();
    void pickOwn();
    void pickSpool_data();
    void pickSpool();
    void pickUsedSpool();
    void pickTag_data();
    void pickTag();
    void pickTagOwnValues();
    void cardTellsRest();
    void tigerTagAgain();
    void bambuCard();
    void sizeAndHint();
    void bambuRead();
    void bambuReadStored_data();
    void bambuReadStored();
    void bambuReadReplacesInvalid_data();
    void bambuReadReplacesInvalid();
    void bambuReadKeepsFiles_data();
    void bambuReadKeepsFiles();
    void dumpNeverReplacesUnseen();
    void bambuReadCardFaults();
    void bambuReadOtherTags();
    void bambuReadErrors();
    void dumpOpensClone();
    void cloneMagic_data();
    void cloneMagic();
    void cloneQuestions_data();
    void cloneQuestions();
    void cloneOverwrites();
    void cloneInUse();
    void cloneInvalid();
    void cloneRefused_data();
    void cloneRefused();
    void cloneSwapped();
    void cloneBreaks_data();
    void cloneBreaks();
    void cloneAgain_data();
    void cloneAgain();
    void cloneFuidOwnDump();
    void cloneSealUnconfirmed();
    void cloneAfterRead();
    void dumpFileNames();
    void collectionShipped();
    void collectionCard();
    void dumpScans();
    void tigerTagData();
    void tigerTagWrite();
    void tigerTagRefused();
    void tigerTagPassword();
    void openPrintTagData();
    void openPrintTagWrite();
    void openPrintTagRefused_data();
    void openPrintTagRefused();
    void openPrintTagLock();
    void openPrintTagLockResumed();
    void openPrintTagOtherRecords();
    void openPrintTagAuxDamaged();
    void openPrintTagUnusual();
    void openPrintTagNextTag();
    void sparedTag_data();
    void sparedTag();
    void sparedTagAgain();
    void sparedTagPassword();
    void openPrintTagPassword();
    void openPrintTagPasswordRefused();
    void resetNfcV();
    void openPrintTagPasswordStopped();
    void nfcVReader();
    void tones();
    void placedOnce();
    void returnsAfterQuestion();
    void slipsWhileWriting_data();
    void slipsWhileWriting();
    void contactLost();
    void waitsInParts();
    void arbiter();

private:
    static int writes(const Device &d);
};

// Commands that change a tag
int TestDevice::writes(const Device &d)
{
    int n = 0;
    for (const QString &c : d.commands)
        n += c == "mfcwrite"_L1 || c == "ntagwrite"_L1 || c == "ntaglock"_L1 || c == "ntagprotect"_L1
             || c == "ntagunprotect"_L1;
    return n;
}

void TestDevice::startsWithPing()
{
    Device d;
    QCOMPARE(d.session.view().tag, Tag::Starting);
    QVERIFY(d.until(Tag::None));
    QCOMPARE(d.commands, QStringList{u"ping"_s});
    QCOMPARE(d.session.readerInfo().readers.front().chip, "MFRC522");
    // Nothing changes without a tag
    d.run(1000);
    const unsigned revision = d.session.revision();
    d.run(5000);
    QCOMPARE(d.session.revision(), revision);
    QCOMPARE(d.claims, 0);
}

void TestDevice::readerPluggedInLater()
{
    Device d("{}");
    QVERIFY(d.until(Tag::NoReader));
    d.run(10000);
    QCOMPARE(d.session.view().tag, Tag::NoReader);
    // Not faster than every three seconds
    QVERIFY2(d.commands.size() <= 6, qPrintable(d.commands.join(u' ')));
    d.chip = Pn532;
    QVERIFY(d.until(Tag::None));
    QCOMPARE(d.session.readerInfo().readers.front().chip, "PN532");
}

void TestDevice::readerUnplugged()
{
    Device d;
    FakeNtag tag(u"NTAG215"_s);
    d.place(&tag);
    QVERIFY(d.until(Tag::Present));
    d.chip = "{}";
    QVERIFY(d.until(Tag::NoReader));
    QVERIFY(d.session.view().card.uid.empty());
}

void TestDevice::openSpoolCards()
{
    const auto check = [](const osd::Card &card) {
        QCOMPARE(card.content, Content::OpenSpool);
        QCOMPARE(card.brand, "Acme");
        QCOMPARE(card.material, "PLA Silk");
        QCOMPARE(card.colorName, "Pink");
        QCOMPARE(card.colorHex, "FF00AA");
        QCOMPARE(card.minTemp, 190);
        QCOMPARE(card.maxTemp, 230);
        QCOMPARE(card.weight, "1000");
        QCOMPARE(card.diameter, "1.75");
        QVERIFY(card.canReset);
    };
    for (const char *reader : {Rc522, Pn532, St25r3916}) {
        Device d(reader);
        FakeNtag ntag(u"NTAG215"_s);
        writeOpenSpool(&ntag);
        d.place(&ntag);
        QVERIFY(d.until(Tag::Present));
        check(d.session.view().card);
        QCOMPARE(d.session.view().card.chip.render(), "NTAG215");
        QCOMPARE(d.session.view().card.uid, ntag.uid.toStdString());

        FakeClassic classic(64);
        writeOpenSpool(&classic);
        d.place(&classic);
        QVERIFY(d.until([&] { return d.session.view().card.uid == "3A1C6DAE"; }));
        check(d.session.view().card);
    }
}

void TestDevice::otherCards_data()
{
    QTest::addColumn<QString>("kind");
    QTest::addColumn<int>("content");
    QTest::addColumn<QString>("brand");
    QTest::addColumn<QString>("material");
    QTest::addColumn<QString>("color");
    QTest::newRow("empty NTAG") << u"ntag"_s << int(Content::Empty) << QString() << QString() << QString();
    QTest::newRow("new Classic") << u"classic"_s << int(Content::Empty) << QString() << QString() << QString();
    QTest::newRow("Bambu Lab") << u"bambu"_s << int(Content::Bambu) << u"Bambu Lab"_s << u"PLA Basic"_s
                               << u"112233FF"_s;
    QTest::newRow("other NDEF") << u"ndef"_s << int(Content::Ndef) << QString() << QString() << QString();
}

void TestDevice::otherCards()
{
    QFETCH(const QString, kind);
    QFETCH(const int, content);
    QFETCH(const QString, brand);
    QFETCH(const QString, material);
    QFETCH(const QString, color);
    Device d;
    FakeNtag ntag(u"NTAG216"_s);
    FakeClassic classic = kind == "bambu"_L1 ? bambuTag() : FakeClassic(64);
    if (kind == "ndef"_L1)
        ntag.data.replace(0, 12, QByteArray::fromHex("0308D1010455016162FE0000").leftJustified(12, '\0'));
    if (kind == "ntag"_L1 || kind == "ndef"_L1)
        d.place(&ntag);
    else
        d.place(&classic);
    QVERIFY(d.until(Tag::Present));
    const osd::Card &card = d.session.view().card;
    QCOMPARE(int(card.content), content);
    QCOMPARE(card.brand, brand.toStdString());
    QCOMPARE(card.material, material.toStdString());
    QCOMPARE(card.colorHex, color.toStdString());
    QCOMPARE(card.minTemp, 0);
}

void TestDevice::nfcVCard()
{
    Device d(Pn5180);
    const std::shared_ptr<fake::TagV> tag = fake::slix2();
    FakeReaderV reader({tag});
    d.place(&reader);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.uid.size(), size_t(16));
    QCOMPARE(d.session.view().card.content, Content::Empty);
    // The most blocks read
    FakeReaderV large({fake::st25dv(2048)});
    d.place(&large);
    QVERIFY(d.until(Tag::Checking));
    QVERIFY(d.until(Tag::Present));
}

void TestDevice::tagLiftedAndSwapped()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    d.run(3000);
    const unsigned revision = d.session.revision();
    d.run(5000);
    QCOMPARE(d.session.revision(), revision); // read once

    // One missed answer is no removal
    int misses = 1;
    d.tag = [&](const QJsonObject &o) { return misses-- > 0 ? error("no_tag") : a.handle(o); };
    d.run(5000);
    QCOMPARE(d.session.view().tag, Tag::Present);
    QCOMPARE(d.session.revision(), revision);

    // Another tag at once
    FakeClassic b(64);
    d.place(&b);
    QVERIFY(d.until(Tag::Checking));
    QVERIFY(d.session.view().card.uid.empty());
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.uid, "3A1C6DAE");

    d.noTag();
    QVERIFY(d.until(Tag::None));
    QVERIFY(d.session.view().card.uid.empty());
}

void TestDevice::lyingTagOnlyRead()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    const QJsonObject read{{u"status"_s, u"ok"_s}, {u"uid"_s, a.uid}, {u"data"_s, u"00"_s}, {u"bits"_s, 0}};
    d.tag = [&](const QJsonObject &o) { return o.value(u"cmd"_s) == "raw"_L1 ? read : a.handle(o); };
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().placed, 1u);
    d.commands.clear();
    d.lines.clear();
    d.run(10000);
    QVERIFY(d.commands.size() > 5);
    QCOMPARE(d.commands.count(u"raw"_s), d.commands.size());
    QVERIFY(d.lines.first().value(u"wupa"_s).toBool() && d.lines.first().value(u"crc"_s).toBool());
    QCOMPARE(d.lines.first().value(u"data"_s).toString(), u"3000"_s);
    // No answer to it: "select"
    d.tag = [&](const QJsonObject &o) { return o.value(u"cmd"_s) == "raw"_L1 ? error("read_failed") : a.handle(o); };
    d.run(5000);
    QCOMPARE(d.session.view().tag, Tag::Present);
    d.commands.clear();
    d.run(5000);
    QCOMPARE(d.commands.count(u"select"_s), d.commands.size());
    QCOMPARE(d.session.view().placed, 1u);
    // Another tag
    FakeNtag b(u"NTAG213"_s);
    b.uid = u"04AABBCCDDEE80"_s;
    d.place(&b);
    QVERIFY(d.until(Tag::Checking));
    QCOMPARE(d.session.view().placed, 2u);
    QCOMPARE(d.session.view().uid, "04AABBCCDDEE80");
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.uid, "04AABBCCDDEE80");
    QCOMPARE(d.session.view().uid, "04AABBCCDDEE80");
}

// Unseen while it lies there: nothing blinks
void TestDevice::failedAnalysisRepeated()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    int reads = 0;
    const char *code = "internal";
    d.tag = [&](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == "select"_L1 || o.value(u"cmd"_s) == "raw"_L1 || !code)
            return a.handle(o);
        ++reads;
        return error(code);
    };
    const auto &view = d.session.view();
    QVERIFY(d.until([&] { return view.tag == Tag::Failed || view.tag == Tag::Present; }));
    const unsigned laid = view.laid;
    // Same picture throughout; returns the reads
    const auto still = [&](int ms) {
        const unsigned revision = d.session.revision();
        const int before = reads;
        for (const long long end = d.now + ms; d.now < end;) {
            d.turn();
            if (view.tag != Tag::Failed || d.session.revision() != revision)
                return -1;
        }
        return reads - before;
    };
    const int often = still(30000);
    QVERIFY2(often >= 10 && often <= 15, qPrintable(QString::number(often)));
    QCOMPARE(QString::fromStdString(view.uid), a.uid);
    // Moved meanwhile: the error stays
    const std::string text = view.error.render();
    code = "tag_lost";
    QVERIFY(still(10000) > 0);
    QCOMPARE(view.error.render(), text);
    // Another error: drawn once
    const unsigned revision = d.session.revision();
    code = "timeout";
    QVERIFY(d.until([&] { return d.session.revision() != revision; }));
    QCOMPARE(d.session.revision(), revision + 1);
    QVERIFY(view.error.render() != text);
    QVERIFY(still(10000) > 0);
    // It reads now
    code = nullptr;
    for (int i = 0; i < 5000 && view.tag != Tag::Present; ++i) {
        QCOMPARE(view.tag, Tag::Failed);
        d.turn();
    }
    QCOMPARE(view.tag, Tag::Present);
    QCOMPARE(QString::fromStdString(view.card.uid), a.uid);
    QCOMPARE(view.laid, laid);
    d.run(5000);
    d.commands.clear();
    d.run(5000);
    QVERIFY(!d.commands.contains(u"ntagread"_s));
    // Another tag instead of the unreadable one
    code = "internal";
    d.noTag();
    QVERIFY(d.until(Tag::None));
    d.tag = [&](const QJsonObject &o) { return o.value(u"cmd"_s) == "ntagread"_L1 ? error("internal") : a.handle(o); };
    QVERIFY(d.until(Tag::Failed));
    FakeClassic b(64);
    d.place(&b);
    QVERIFY(d.until(Tag::Checking));
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(view.card.uid, "3A1C6DAE");
    // Lifted
    d.tag = [&](const QJsonObject &o) { return o.value(u"cmd"_s) == "ntagread"_L1 ? error("internal") : a.handle(o); };
    QVERIFY(d.until(Tag::Failed));
    d.noTag();
    QVERIFY(d.until(Tag::None));
    QVERIFY(view.uid.empty());
}

// No guess at tags that count wrong passwords
void TestDevice::repeatedWithoutPassword()
{
    for (const int access : {0x03, 0x82, 0x00}) {
        int tries = 0;
        for (int failAt = 1; failAt < 8; ++failAt) {
            Device d;
            Saved saved(&d);
            FakeNtag a(u"NTAG215"_s);
            d.place(&a);
            d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
            QVERIFY(d.until(State::Done));
            d.session.leave(d.now);
            d.noTag();
            QVERIFY(d.until(Tag::None));
            a.access = access;
            a.pwd = QByteArray(4, '\x77'); // set by somebody else
            int n = 0, selects = 0, wrong = 0;
            d.tag = [&](const QJsonObject &o) {
                if (o.value(u"cmd"_s) == "raw"_L1)
                    return a.handle(o);
                wrong += o.contains(u"pwd"_s);
                selects += o.value(u"cmd"_s) == "select"_L1;
                n = o.value(u"cmd"_s) == "select"_L1 ? 0 : n + 1;
                return n == failAt ? error("internal") : a.handle(o);
            };
            d.run(30000);
            if (d.session.view().tag == Tag::Failed)
                QVERIFY2(selects >= 10, qPrintable(QString::number(selects)));
            if (access)
                QCOMPARE(wrong, 0);
            tries += wrong;
        }
        QCOMPARE(tries > 0, access == 0);
    }
}

// Several tags: a clear message, none is used
// What was read stays without the tag
void TestDevice::lastTagStays()
{
    Device d;
    const osd::View &view = d.session.view();
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(!view.lifted);
    d.noTag();
    QVERIFY(d.until([&] { return view.lifted; }));
    QCOMPARE(view.tag, Tag::None);
    QVERIFY(view.card.uid.empty() && view.uid.empty()); // no action takes it for present
    QCOMPARE(QString::fromStdString(view.last.uid), a.uid);
    QCOMPARE(view.last.brand, "Acme");
    unsigned revision = d.session.revision();
    d.run(60000);
    QCOMPARE(d.session.revision(), revision);
    // The same tag again
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(!view.lifted);
    // Several, then none
    d.tag = [](const QJsonObject &) { return error("several_tags"); };
    QVERIFY(d.until(Tag::Failed));
    QVERIFY(!view.lifted);
    d.noTag();
    QVERIFY(d.until([&] { return view.lifted; }));
    QCOMPARE(view.last.brand, "Acme");
    // Cleared by hand: only the display
    const int commands = int(d.commands.size());
    d.session.forgetLast();
    QVERIFY(view.last.uid.empty());
    QCOMPARE(int(d.commands.size()), commands);
    revision = d.session.revision();
    d.run(5000);
    QCOMPARE(d.session.revision(), revision);

    // Another one replaces it, readable or not
    for (const bool readable : {true, false}) {
        d.place(&a);
        QVERIFY(d.until(Tag::Present));
        d.noTag();
        QVERIFY(d.until([&] { return view.lifted; }));
        FakeNtag b(u"NTAG213"_s);
        b.uid = u"04AABBCCDDEE80"_s;
        d.tag = [&](const QJsonObject &o) {
            return !readable && o.value(u"cmd"_s) == "ntagread"_L1 ? error("internal") : b.handle(o);
        };
        QVERIFY(d.until(Tag::Checking));
        QVERIFY(view.last.uid.empty());
        QVERIFY(d.until(readable ? Tag::Present : Tag::Failed));
        d.noTag();
        QVERIFY(d.until(Tag::None));
        d.run(1000);
        QCOMPARE(view.lifted, readable);
        QCOMPARE(view.last.uid, readable ? "04AABBCCDDEE80" : "");
    }
    // The PC may have written it
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    d.noTag();
    QVERIFY(d.until([&] { return view.lifted; }));
    d.pc = true;
    QVERIFY(d.until(Tag::PcBusy));
    d.pc = false;
    QVERIFY(d.until(Tag::None));
    d.run(1000);
    QVERIFY(view.last.uid.empty());
}

// Read again behind the result
void TestDevice::lastTagAfterWriting()
{
    for (const bool lies : {true, false}) {
        Device d;
        const osd::View &view = d.session.view();
        FakeNtag a(u"NTAG215"_s);
        osc::openspool::Data old = openSpoolData();
        old.brand = "Old";
        writeOpenSpool(&a, old);
        d.place(&a);
        QVERIFY(d.until(Tag::Present));
        QCOMPARE(view.last.brand, "Old");
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
        QVERIFY(d.until(State::Write));
        QVERIFY(view.last.uid.empty());
        QVERIFY(d.until(State::Done));
        const unsigned shown = view.shown, laid = view.laid;
        const std::string message = view.message.render();
        d.run(3000);
        QCOMPARE(view.state, State::Done);
        QCOMPARE(view.shown, shown);
        QCOMPARE(view.laid, laid);
        QCOMPARE(view.message.render(), message);
        QCOMPARE(view.last.brand, "Acme");
        QCOMPARE(d.commands.count(u"ntagwrite"_s) > 0, true);
        QCOMPARE(d.claims, d.releases);
        if (!lies) {
            d.noTag();
            d.run(1000);
        }
        d.commands.clear();
        d.session.leave(d.now);
        // At once, without reading a third time
        QCOMPARE(view.tag, lies ? Tag::Present : Tag::None);
        QCOMPARE(view.lifted, !lies);
        QCOMPARE(view.card.brand, lies ? "Acme" : "");
        QCOMPARE(view.uid.empty(), !lies);
        d.run(5000);
        QVERIFY(!d.commands.contains(u"ntagread"_s));
        QCOMPARE(view.last.brand, "Acme");
        // The analysis fits it, too
        bool present = false;
        QVERIFY(d.session.openSpoolReasons(openSpoolMessage(), osc::TagProtection::None, &present).empty());
        QCOMPARE(present, lies);
    }
    // Reset: empty instead of the old data
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    QCOMPARE(d.session.view().last.brand, "Acme"); // nothing written yet
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    d.run(3000);
    d.noTag();
    d.run(1000);
    d.session.leave(d.now);
    QVERIFY(d.session.view().lifted);
    QCOMPARE(d.session.view().last.content, osc::taganalysis::Content::Empty);
    QVERIFY(d.session.view().last.brand.empty());
}

// Without a new reading nothing is shown
// Taken away, written by a phone, put back
void TestDevice::lastTagChangedElsewhere()
{
    osc::openspool::Data other = openSpoolData();
    other.brand = "Phone";
    // While the result is still shown
    Device d;
    const osd::View &view = d.session.view();
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    d.run(3000);
    QCOMPARE(view.last.brand, "Acme");
    d.noTag();
    d.run(1000);
    writeOpenSpool(&a, other);
    d.place(&a);
    QVERIFY(d.until(State::None));
    QVERIFY(view.last.uid.empty());
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(view.card.brand, "Phone");
    // Unreadable now
    d.noTag();
    QVERIFY(d.until([&] { return view.lifted; }));
    d.tag = [&](const QJsonObject &o) {
        return o.value(u"cmd"_s) == "ntagread"_L1 ? error("internal") : a.handle(o);
    };
    QVERIFY(d.until(Tag::Failed));
    d.noTag();
    QVERIFY(d.until(Tag::None));
    d.run(1000);
    QVERIFY(!view.lifted && view.last.uid.empty());

    // Read by a mode that then refuses it
    for (const bool readable : {true, false}) {
        writeOpenSpool(&a);
        d.place(&a);
        QVERIFY(d.until(Tag::Present));
        d.noTag();
        QVERIFY(d.until([&] { return view.lifted; }));
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
        writeOpenSpool(&a, other);
        a.lock = QByteArray(5, char(0xFF));
        d.tag = [&](const QJsonObject &o) {
            return !readable && o.value(u"cmd"_s) == "ntagread"_L1 ? error("internal") : a.handle(o);
        };
        QVERIFY(d.until(readable ? State::Refused : State::Failed));
        d.noTag(); // lifted before "Back"
        d.run(1000);
        d.session.leave(d.now);
        QCOMPARE(view.lifted, readable);
        QCOMPARE(view.last.brand, readable ? "Phone" : "");
        // Still there: read anew, with all it needs
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
        d.tag = [&](const QJsonObject &o) {
            return !readable && o.value(u"cmd"_s) == "ntagread"_L1 ? error("internal") : a.handle(o);
        };
        QVERIFY(d.until(readable ? State::Refused : State::Failed));
        d.session.leave(d.now);
        QCOMPARE(view.tag, Tag::None);
        QVERIFY(d.until(readable ? Tag::Present : Tag::Failed));
        d.noTag();
        QVERIFY(d.until(Tag::None));
        d.run(1000);
        a.lock = QByteArray(5, 0);
    }
}

void TestDevice::lastTagNeverOld()
{
    enum { AtOnce, WhileReading, Unreadable, Stopped, Next, Refused, Declined, Count };
    for (int how = 0; how < Count; ++how) {
        Device d;
        const osd::View &view = d.session.view();
        FakeNtag a(u"NTAG215"_s), b(u"NTAG215"_s);
        b.uid = u"04AABBCCDDEE80"_s;
        writeOpenSpool(&a);
        d.place(&a);
        QVERIFY(d.until(Tag::Present));
        d.session.begin(how == Declined ? osd::resetMode({}, d.passwords)
                                        : osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
        bool stays = false;
        if (how == Stopped) {
            QVERIFY(d.until(State::Write));
            d.tag = [&](const QJsonObject &o) {
                return o.value(u"cmd"_s) == "ntagwrite"_L1 ? error("tag_lost") : a.handle(o);
            };
            QVERIFY(d.until(State::Failed));
            d.noTag();
        } else if (how == Refused) { // another one, nothing written
            FakeClassic bambu = bambuTag();
            d.place(&bambu);
            QVERIFY(d.until(State::Refused));
            d.noTag();
            QCOMPARE(QString::fromStdString(view.last.uid), bambu.uid); // the last one read
            stays = true;
        } else if (how == Declined) {
            QVERIFY(d.until(State::Ask));
            d.noTag();
            d.session.answer(false, d.now);
            QCOMPARE(view.state, State::None);
            stays = true; // still true
        } else {
            QVERIFY(d.until(State::Done));
            d.commands.clear();
            if (how == WhileReading) {
                QVERIFY(d.until([&] { return d.commands.contains(u"ntagread"_s); }));
                d.noTag();
            } else if (how == Unreadable) {
                d.tag = [&](const QJsonObject &o) {
                    return o.value(u"cmd"_s) == "ntagread"_L1 ? error("internal") : a.handle(o);
                };
                d.run(5000);
                QVERIFY2(d.commands.count(u"ntagread"_s) < 4, qPrintable(d.commands.join(u' ')));
                d.noTag();
            } else if (how == Next) {
                d.run(2000);
                d.session.retry(d.now);
                QVERIFY(view.otherTag);
                d.place(&b);
                QVERIFY(d.until(State::Write));
                QVERIFY(view.last.uid.empty());
                QVERIFY(d.until(State::Done));
                d.run(2000);
                QCOMPARE(view.last.uid, "04AABBCCDDEE80");
                stays = true;
                d.noTag();
            } else {
                d.noTag();
            }
        }
        d.run(5000);
        if (view.state != State::None) {
            const State ended = how == Stopped ? State::Failed : how == Refused ? State::Refused : State::Done;
            QCOMPARE(view.state, ended);
            d.session.leave(d.now);
        }
        QVERIFY2(!view.last.uid.empty() == stays, qPrintable(QString::number(how)));
        d.run(3000);
        QCOMPARE(view.tag, Tag::None);
        QCOMPARE(view.lifted, stays);
        QCOMPARE(d.claims, d.releases);
    }
}

void TestDevice::severalTags()
{
    const std::string text = "Several tags on the reader. Leave only one.";
    Device d;
    FakeNtag a(u"NTAG215"_s);
    const auto several = [](const QJsonObject &) { return error("several_tags"); };
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    // A second one beside the first
    d.tag = several;
    QVERIFY(d.until(Tag::Failed));
    QCOMPARE(d.session.view().error.render(), text);
    QVERIFY(d.session.view().uid.empty() && d.session.view().card.uid.empty());
    const unsigned revision = d.session.revision();
    d.run(5000);
    QCOMPARE(d.session.view().tag, Tag::Failed);
    QCOMPARE(d.session.revision(), revision);
    // The first one alone is read anew
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(QString::fromStdString(d.session.view().card.uid), a.uid);
    // Found only by the analysis
    d.noTag();
    QVERIFY(d.until(Tag::None));
    d.tag = [&](const QJsonObject &o) { return o.value(u"cmd"_s) == "ntagread"_L1 ? error("several_tags") : a.handle(o); };
    QVERIFY(d.until(Tag::Failed));
    QCOMPARE(d.session.view().error.render(), text);
    const unsigned placed = d.session.view().placed, laid = d.session.view().laid;
    d.run(5000);
    QCOMPARE(d.session.view().placed, placed);
    QCOMPARE(d.session.view().laid, laid);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    // A process ends, nothing is written
    for (const bool first : {true, false}) {
        d.commands.clear();
        if (first)
            d.tag = several;
        d.session.begin(osd::resetMode({}, d.passwords), d.now);
        if (!first) {
            QVERIFY(d.until([&] { return d.commands.contains(u"ntagread"_s); }));
            d.tag = several;
        }
        QVERIFY(d.until([&] { return d.session.view().state >= State::Ask; }));
        QVERIFY(d.session.view().state >= State::Refused);
        QCOMPARE(d.session.view().code, std::string("several_tags"));
        QVERIFY2(d.session.view().message.render().find(text) != std::string::npos,
                 d.session.view().message.render().c_str());
        QCOMPARE(writes(d), 0);
        d.session.leave(d.now);
        d.place(&a);
        QVERIFY(d.until(Tag::Present));
    }
}

void TestDevice::movingTag()
{
    for (const char *code : {"tag_lost", "no_tag", "tag_mismatch"}) {
        Device d;
        FakeNtag a(u"NTAG215"_s);
        int losses = 2;
        QSet<int> reads; // the same one while it waits
        const auto moving = [&](const QJsonObject &o) {
            const bool search = o.value(u"cmd"_s) == "select"_L1 || o.value(u"cmd"_s) == "raw"_L1;
            if (!search)
                reads << o.value(u"id"_s).toInt();
            return search || losses-- <= 0 ? a.handle(o) : error(code);
        };
        d.tag = moving;
        QVERIFY(d.until([&] { return d.session.view().tag == Tag::Present || d.session.view().tag == Tag::Failed; }));
        QCOMPARE(d.session.view().tag, Tag::Present);
        QCOMPARE(d.session.view().placed, 1u);
        // Not for ever
        d.noTag();
        QVERIFY(d.until(Tag::None));
        losses = 1000000;
        reads.clear();
        d.tag = moving;
        QVERIFY(d.until(Tag::Failed));
        // Three analyses; a lost read is repeated
        QCOMPARE(reads.size(), code == QByteArray("tag_mismatch") ? 3 : 6);
        const unsigned revision = d.session.revision();
        d.run(20000);
        QCOMPARE(d.session.view().tag, Tag::Failed);
        QCOMPARE(d.session.revision(), revision);
        // In a process: wait for it
        losses = 2;
        d.session.begin(osd::resetMode({}, d.passwords), d.now);
        QVERIFY(d.until([&] { return losses == 1; }));
        QVERIFY(d.session.view().state != State::Failed);
        QVERIFY(d.until([&] { return d.session.view().state >= State::Ask; }));
        QCOMPARE(d.session.view().state, State::Ask);
    }
}

// Any one failed command changes no result
void TestDevice::oneFailure()
{
    const auto reset = [](int failAt, const QByteArray &code, QString *failed) {
        Device d;
        FakeClassic a(64);
        writeOpenSpool(&a);
        int n = 0;
        d.tag = [&](const QJsonObject &o) {
            const QString cmd = o.value(u"cmd"_s).toString();
            // "select" and the write know fewer codes
            const bool known = cmd != "select"_L1 || code == "no_tag";
            const bool fails = cmd == "mfcwrite"_L1 ? code != "read_failed" : code != "write_failed";
            if (n++ != failAt || !known || !fails)
                return a.handle(o);
            *failed = cmd;
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, QString::fromLatin1(code)}, {u"block"_s, o.value(u"block"_s)}};
        };
        d.session.begin(osd::resetMode({}, d.passwords), d.now);
        if (d.until(State::Ask))
            d.session.answer(true, d.now);
        d.until([&] { return ended(d); });
        return std::tuple(d.session.view().state, a.memory, n);
    };
    QString failed;
    const auto [state, memory, commands] = reset(-1, "", &failed);
    QCOMPARE(state, State::Done);
    QVERIFY(commands > 30);
    QSet<QString> all;
    for (int k = 0; k < commands; ++k) {
        for (const char *code : {"no_tag", "tag_lost", "auth_failed", "read_failed", "write_failed"}) {
            failed.clear();
            const auto [end, content, sent] = reset(k, code, &failed);
            const QByteArray where = QByteArray::number(k) + ' ' + failed.toLatin1() + ' ' + code;
            QVERIFY2(end == State::Done && content == memory, where.constData());
            QVERIFY2(sent <= commands + 10, where.constData());
            all << failed;
        }
    }
    QVERIFY(all.contains(u"select"_s) && all.contains(u"mfcread"_s) && all.contains(u"mfcwrite"_s));
}

void TestDevice::shortWaitForReads()
{
    Device d;
    FakeClassic a(64);
    writeOpenSpool(&a);
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    int reads = 0;
    for (const QJsonObject &o : std::as_const(d.lines)) {
        const QString name = o.value(u"cmd"_s).toString();
        if (name == "ping"_L1)
            continue;
        reads += name != "select"_L1;
        const int wait = o.value(u"timeout"_s).toInt(-1);
        QVERIFY2(wait >= 100 && wait <= 5000, qPrintable(name + u' ' + QString::number(wait)));
    }
    QVERIFY(reads > 0);
    // Writing waits as the app does
    d.lines.clear();
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    for (const QJsonObject &o : std::as_const(d.lines)) {
        if (o.value(u"cmd"_s) == "mfcwrite"_L1)
            QVERIFY(!o.contains(u"timeout"_s));
    }
}

void TestDevice::pcUsesReader()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    d.pc = true;
    d.run(1000);
    QCOMPARE(d.session.view().tag, Tag::PcBusy);
    d.commands.clear();
    d.run(5000);
    QVERIFY(d.commands.isEmpty());
    // The PC may have changed tag and reader
    writeOpenSpool(&a);
    d.chip = Pn532;
    d.pc = false;
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.readerInfo().readers.front().chip, "PN532");
    QCOMPARE(d.session.view().card.content, Content::OpenSpool);
}

void TestDevice::busyReply()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    int left = 1;
    d.tag = [&](const QJsonObject &o) {
        return o.value(u"cmd"_s) != "select"_L1 && left-- > 0 ? error("busy") : a.handle(o);
    };
    QVERIFY(d.until(Tag::PcBusy)); // in the middle of the analysis
    QVERIFY(d.until(Tag::Present));
}

void TestDevice::silentReader()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    d.silent = true;
    d.run(60000);
    QCOMPARE(d.session.view().tag, Tag::Present);
    QVERIFY(d.until(Tag::Starting));
    d.silent = false;
    QVERIFY(d.until(Tag::Present));
}

void TestDevice::resetNtag()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    const QByteArray delivered = a.data;
    writeOpenSpool(&a);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    d.session.begin(osd::resetMode(d.session.view().card.uid, d.passwords), d.now);
    QCOMPARE(d.session.view().state, State::Wait);
    QCOMPARE(d.session.view().title.render(), "Reset tag");
    QCOMPARE(d.claims, 1);
    QVERIFY(d.until(State::Ask));
    QCOMPARE(d.session.view().question.id, "reset");
    QVERIFY(a.data != delivered); // nothing before the answer
    d.session.answer(true, d.now);
    QCOMPARE(d.session.view().state, State::Write);
    d.session.leave(d.now); // not while writing
    QCOMPARE(d.session.view().state, State::Write);
    QVERIFY(d.until(State::Done));
    QCOMPARE(d.session.view().message.render(), ""); // "Done" says it
    QCOMPARE(a.data, delivered);
    QCOMPARE(d.releases, 1);
    d.session.leave(d.now);
    QCOMPARE(d.session.view().state, State::None);
    QCOMPARE(d.releases, 1);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.content, Content::Empty);
}

void TestDevice::resetClassic()
{
    Device d;
    FakeClassic a(64);
    a.block0Writable = true;
    const QByteArray delivered = a.memory;
    writeOpenSpool(&a);
    QVERIFY(a.memory != delivered);
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now); // before the first answer
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    const unsigned revision = d.session.revision();
    const unsigned step = d.session.stepRevision();
    QVERIFY(d.until([&] { return d.session.view().total > 0 && d.session.view().done > 0; }));
    QCOMPARE(d.session.revision(), revision);
    QVERIFY(d.session.stepRevision() > step);
    QVERIFY(d.until(State::Done));
    QCOMPARE(a.memory, delivered);
}

// Keys from the UID, no dump on card
void TestDevice::resetBambuClone()
{
    Device d;
    FakeClassic a = bambuTag(), b = bambuTag("5A2B3C4D");
    const std::vector<osc::Bytes> keysB =
        osc::bambu::Dump::deriveKeysB(corebridge::toBytes(QByteArray::fromHex("3A1C6DAE")), corebridge::hmacSha256);
    for (int s = 0; s < 16; ++s)
        a.setTrailer(s, a.block(s * 4 + 3).left(6), QByteArray::fromHex("878787"), 0x69,
                     corebridge::toQByteArray(keysB[size_t(s)]));
    a.block0Writable = true;
    const QByteArray block0 = a.block(0);
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    QCOMPARE(d.session.view().question.id, "reset");
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(a.block(0), block0);
    QCOMPARE(a.block(4), QByteArray(16, '\0'));
    // Other keys B stay unknown
    d.session.leave(d.now);
    d.place(&b);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(b.writes, 0);
}

// The original lies there at the user's yes
void TestDevice::resetCloneSwapped()
{
    Device d;
    FakeClassic clone = bambuTag();
    const std::vector<osc::Bytes> keysB =
        osc::bambu::Dump::deriveKeysB(corebridge::toBytes(QByteArray::fromHex("3A1C6DAE")), corebridge::hmacSha256);
    for (int s = 0; s < 16; ++s)
        clone.setTrailer(s, clone.keyA(s), QByteArray::fromHex("878787"), 0x69,
                         corebridge::toQByteArray(keysB[size_t(s)]));
    FakeClassic real = clone;
    clone.block0Writable = true;
    const QByteArray before = real.memory;
    d.place(&clone);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    QCOMPARE(d.session.view().question.id, "reset");
    d.place(&real);
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(d.session.view().code, SP_ERR_TAG_MISMATCH);
    QCOMPARE(real.memory, before);
    QCOMPARE(clone.writes + real.writes, 0);
    QCOMPARE(d.claims, d.releases);
}

void TestDevice::resetDeclined()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    const QByteArray before = a.data;
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(false, d.now);
    QCOMPARE(d.session.view().state, State::None);
    QVERIFY(d.session.view().question.id.empty());
    QCOMPARE(d.releases, 1);
    QCOMPARE(a.data, before);
    // Leaving the question is a no as well
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.leave(d.now);
    QCOMPARE(d.session.view().state, State::None);
    d.session.answer(true, d.now); // too late
    d.run(3000);
    QCOMPARE(d.session.view().state, State::None);
    QCOMPARE(a.data, before);
    QCOMPARE(d.releases, 2);
}

void TestDevice::resetRefused()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    a.lock = QByteArray::fromHex("FFFFFF0FBD");
    const QByteArray before = a.data;
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    QCOMPARE(d.session.view().code, "not_possible");
    QCOMPARE(d.session.view().reasons.size(), size_t(1));
    QVERIFY(d.session.view().reasons.front().render().find("lock") != std::string::npos);
    QVERIFY(d.session.view().resetUid.empty());
    QCOMPARE(a.data, before);
    QCOMPARE(d.releases, 1);
    // Another tag, same mode
    FakeNtag b(u"NTAG215"_s);
    b.uid = u"04AABBCCDDEE80"_s;
    writeOpenSpool(&b);
    d.place(&b);
    d.session.retry(d.now);
    QVERIFY(d.until(State::Ask));
    QVERIFY(d.session.view().reasons.empty());
    QVERIFY(d.session.view().code.empty());
    QCOMPARE(d.claims, 2);
}

void TestDevice::resetOtherTag()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    const QByteArray before = a.data;
    d.place(&a);
    d.session.begin(osd::resetMode("3A1C6DAE", d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    QCOMPARE(d.session.view().code, "tag_mismatch");
    QCOMPARE(d.session.view().resetUid, a.uid.toStdString()); // offer for this tag
    QCOMPARE(a.data, before);
    d.session.retry(d.now); // now any tag
    QVERIFY(d.until(State::Ask));
}

// The one that lies there, at once
void TestDevice::refusedTagAgain()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    a.lock = QByteArray::fromHex("FFFFFF0FBD");
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    d.session.retry(d.now);
    QVERIFY(!d.session.view().otherTag);
    long long start = d.now;
    QVERIFY(d.until(State::Check));
    QVERIFY(d.until(State::Refused));
    QVERIFY(d.now - start < 1000);
    // Helped meanwhile
    a.lock = QByteArray(5, '\0');
    writeOpenSpool(&a);
    d.session.retry(d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(false, d.now);
    a.lock = QByteArray::fromHex("FFFFFF0FBD");
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    // Lifted before the tap: waits for any
    d.noTag();
    d.run(3000);
    QCOMPARE(d.session.view().state, State::Refused);
    d.session.retry(d.now);
    d.run(2000);
    QCOMPARE(d.session.view().state, State::Wait);
    QVERIFY(!d.session.view().otherTag);
    d.place(&a);
    QVERIFY(d.until(State::Refused));
    QCOMPARE(d.claims, d.releases);
    // Not after success: the finished one stays out
    a.lock = QByteArray(5, '\0');
    d.session.leave(d.now);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    d.session.retry(d.now);
    d.run(5000);
    QCOMPARE(d.session.view().state, State::Wait);
    QVERIFY(d.session.view().otherTag);
    // Another one refused, tried again
    FakeNtag b(u"NTAG215"_s);
    b.uid = u"04AABBCCDDEE80"_s;
    b.lock = QByteArray::fromHex("FFFFFF0FBD");
    d.place(&b);
    QVERIFY(d.until(State::Refused));
    d.session.retry(d.now);
    start = d.now;
    QVERIFY(d.until(State::Refused));
    QVERIFY(d.now - start < 1000);
    // Cancelled while the finished one lies there
    d.place(&a);
    d.session.retry(d.now);
    d.run(1000);
    d.session.leave(d.now);
    QVERIFY(!d.session.view().otherTag);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.claims, d.releases);
    // Silent reader meanwhile
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    d.session.retry(d.now);
    d.run(1000);
    d.silent = true;
    QVERIFY(d.until([&] { return d.session.view().state == State::Failed; }, 50000));
    QCOMPARE(d.claims, d.releases);
}

void TestDevice::nextTagAfterResult()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    const unsigned placed = d.session.view().placed;
    const unsigned revision = d.session.revision();
    d.run(10000);
    QCOMPARE(d.session.view().state, State::Done); // same tag
    d.noTag();
    d.run(5000);
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(d.session.revision(), revision); // nothing drawn anew
    QCOMPARE(d.session.view().placed, placed);
    FakeNtag b(u"NTAG215"_s);
    b.uid = u"04AABBCCDDEE80"_s;
    b.lock = QByteArray::fromHex("FFFFFF0FBD");
    d.place(&b);
    QVERIFY(d.until(State::None));
    QCOMPARE(d.session.view().placed, placed + 1);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.uid, "04AABBCCDDEE80");
    // Reasons stay, but the tag counts
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    d.run(2000);
    d.place(&a);
    d.run(5000);
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(d.session.view().placed, placed + 2);
    QCOMPARE(d.claims, d.releases);
}

void TestDevice::readerChangedAtResult()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    a.lock = QByteArray::fromHex("FFFFFF0FBD");
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    d.pc = true;
    d.run(1000);
    QCOMPARE(d.session.view().tag, Tag::PcBusy);
    QCOMPARE(d.session.view().state, State::Refused);
    d.commands.clear();
    d.run(3000);
    QVERIFY(d.commands.isEmpty());
    d.chip = Pn532;
    d.pc = false;
    // At once: first asks for the reader
    d.session.retry(d.now);
    QVERIFY(d.until([&] { return !d.commands.isEmpty(); }));
    QCOMPARE(d.commands.first(), u"ping"_s);
    d.run(1000);
    QCOMPARE(d.session.readerInfo().readers.front().chip, "PN532");
    d.session.leave(d.now);
    // Later: the result screen asked
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    d.pc = true;
    d.run(1000);
    d.chip = Rc522;
    d.pc = false;
    d.run(1000);
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(d.session.readerInfo().readers.front().chip, "MFRC522");
    // No answer to "ping" in a process
    d.pc = true;
    d.run(1000);
    d.pc = false;
    d.silent = true;
    d.session.retry(d.now);
    QVERIFY(d.until([&] { return d.session.view().state == State::Failed; }, 50000));
    QCOMPARE(d.claims, d.releases);
}

void TestDevice::resetWaitsForTag()
{
    Device d;
    QVERIFY(d.until(Tag::None));
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    d.run(20000);
    QCOMPARE(d.session.view().state, State::Wait);
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    d.place(&a);
    QVERIFY(d.until(State::Check));
    QVERIFY(d.until(State::Ask));
    d.session.leave(d.now);
    // Nobody places one
    d.noTag();
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    const long long start = d.now;
    QVERIFY(d.until(State::Failed));
    QCOMPARE(d.session.view().code, "no_tag");
    QVERIFY(d.now - start >= 60000 && d.now - start < 62000);
    // Cancelled while waiting
    d.session.retry(d.now);
    d.run(1000);
    QCOMPARE(d.session.view().state, State::Wait);
    d.session.leave(d.now);
    QCOMPARE(d.session.view().state, State::None);
    QCOMPARE(d.claims, d.releases);
}

void TestDevice::resetTagLost()
{
    Device d;
    FakeClassic a(64);
    writeOpenSpool(&a);
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    int writes = 2;
    d.tag = [&](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == "mfcwrite"_L1 && writes-- <= 0)
            return error("tag_lost");
        return a.handle(o);
    };
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Failed));
    QCOMPARE(d.session.view().code, "reset_failed");
    QCOMPARE(d.releases, 1);
    // Again, to the end
    d.place(&a);
    d.session.retry(d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
}

void TestDevice::resetSilentReader()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.silent = true;
    d.session.answer(true, d.now);
    d.run(60000);
    QCOMPARE(d.session.view().state, State::Write);
    QVERIFY(d.until(State::Failed));
    QCOMPARE(d.releases, 1);
}

void TestDevice::resetWhilePcWorks()
{
    Device d;
    d.pc = true;
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(d.session.view().code, "busy");
    QVERIFY(!d.session.view().message.isEmpty());
    d.run(1000);
    QVERIFY(d.commands.isEmpty());
    QCOMPARE(d.releases, 0);
    d.pc = false;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    d.place(&a);
    d.session.retry(d.now);
    QVERIFY(d.until(State::Ask));
}

void TestDevice::progressEvents()
{
    Device d;
    d.events = true;
    QVERIFY(d.until(Tag::None));
    d.run(1000);
    QCOMPARE(d.session.view().total, 0); // watching shows none
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    QVERIFY(d.until([&] { return d.session.view().tag == Tag::Checking && d.session.view().total > 0; }));
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().total, 0);
    // Counted by sector: never back or away
    FakeClassic c(64);
    d.noTag();
    QVERIFY(d.until(Tag::None));
    d.place(&c);
    QVERIFY(d.until([&] { return d.session.view().total == 16; }));
    for (int done = 0; d.session.view().tag == Tag::Checking; d.turn()) {
        QCOMPARE(d.session.view().total, 16);
        QVERIFY(d.session.view().done >= done);
        done = d.session.view().done;
    }
    QCOMPARE(d.session.view().tag, Tag::Present);
    QCOMPARE(d.session.view().total, 0);
    // Of another request
    d.session.received(incoming({{u"status"_s, u"event"_s}, {u"id"_s, 99999}, {u"done"_s, 1}, {u"total"_s, 2}}),
                       d.now);
    QCOMPARE(d.session.view().total, 0);
}

void TestDevice::lateReplies()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    // A command under way when the process starts
    d.silent = true;
    QVERIFY(d.until([&] { return d.turn(); }));
    d.silent = false;
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    for (int id = 1; id < 60; ++id) {
        if (id != d.commands.size() + 1)
            d.session.received(incoming({{u"status"_s, u"error"_s}, {u"code"_s, u"internal"_s}, {u"id"_s, id}}),
                               d.now);
    }
    QCOMPARE(d.session.view().state, State::Wait);
    QVERIFY(d.until(State::Ask));
    d.session.received({}, d.now);
    d.session.received(incoming({{u"status"_s, u"ok"_s}}), d.now);
    QCOMPARE(d.session.view().state, State::Ask);
}

void TestDevice::misuse()
{
    Device d;
    d.session.answer(true, d.now);
    d.session.retry(d.now);
    d.session.leave(d.now);
    d.session.begin(nullptr, d.now);
    QCOMPARE(d.session.view().state, State::None);
    QCOMPARE(d.claims, 0);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    d.session.begin(osd::resetMode({}, d.passwords), d.now); // the first one goes on
    QCOMPARE(d.claims, 1);
    d.session.retry(d.now);
    QCOMPARE(d.claims, 1);
}

void TestDevice::tooLongCommand()
{
    // Not even one block fits
    Device d(Rc522, 122);
    FakeClassic a(64);
    writeOpenSpool(&a);
    const QByteArray before = a.memory;
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(d.session.view().code, "busy");
    QCOMPARE(d.session.view().message.render(), std::string("The reader did not accept the command."));
    QCOMPARE(a.memory, before);
    QCOMPARE(d.releases, 1);
}

void TestDevice::unansweredQuestion()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    const QByteArray before = a.data;
    d.place(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.run(115000);
    QCOMPARE(d.session.view().state, State::Ask);
    d.run(6000);
    QCOMPARE(d.session.view().state, State::None);
    QCOMPARE(d.releases, 1);
    QCOMPARE(a.data, before);
}

void TestDevice::writeTags_data()
{
    QTest::addColumn<QString>("type");
    QTest::addColumn<bool>("used");
    for (const char *type : {"NTAG213", "NTAG215", "NTAG216", "1K", "4K"}) {
        QTest::addRow("%s new", type) << QString::fromLatin1(type) << false;
        QTest::addRow("%s used", type) << QString::fromLatin1(type) << true;
    }
}

void TestDevice::writeTags()
{
    QFETCH(QString, type);
    QFETCH(bool, used);
    Device d;
    FakeNtag ntag(type.startsWith("NTAG"_L1) ? type : u"NTAG215"_s);
    FakeClassic classic(type == "4K"_L1 ? 256 : 64);
    const bool isNtag = type.startsWith("NTAG"_L1);
    if (isNtag) {
        if (used)
            writeOpenSpool(&ntag, type == "NTAG213"_L1 ? smallOpenSpoolData() : openSpoolData());
        d.place(&ntag);
    } else {
        if (used)
            writeOpenSpool(&classic);
        d.place(&classic);
    }
    const qsizetype size = ntag.data.size();
    osc::openspool::Data data = type == "NTAG213"_L1 ? smallOpenSpoolData() : openSpoolData();
    data.brand.front() = 'B';
    d.session.begin(osd::openSpoolMode(data, osc::TagProtection::None, d.passwords), d.now);
    QCOMPARE(d.session.view().title.render(), "Write");
    QCOMPARE(d.session.view().subtitle.render(), "OpenSpool");
    QCOMPARE(d.session.view().subject.colorHex, "FF00AA");
    QVERIFY(d.until([&] { return d.session.view().state != State::Wait && d.session.view().state != State::Check
                                 && d.session.view().state != State::Write; }));
    QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
    QCOMPARE(d.session.view().message.render(), ""); // "Done" says it
    QVERIFY(d.session.view().repeats);
    QCOMPARE(d.releases, 1);
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.content, Content::OpenSpool);
    QCOMPARE(d.session.view().card.brand, data.brand);
    QCOMPARE(ntag.data.size(), size);
}

void TestDevice::writeBar_data()
{
    QTest::addColumn<QString>("type");
    QTest::addColumn<bool>("used");
    QTest::addColumn<int>("protection");
    QTest::addColumn<int>("steps");
    for (const bool used : {false, true}) {
        const char *state = used ? "used" : "new";
        QTest::addRow("NTAG215 %s", state) << u"NTAG215"_s << used << int(osc::TagProtection::None) << 5;
        QTest::addRow("1K %s", state) << u"1K"_s << used << int(osc::TagProtection::None) << 16;
        QTest::addRow("4K %s", state) << u"4K"_s << used << int(osc::TagProtection::None) << 30;
    }
    QTest::newRow("NTAG215 password") << u"NTAG215"_s << false << int(osc::TagProtection::Password) << 6;
    QTest::newRow("1K password") << u"1K"_s << false << int(osc::TagProtection::Password) << 16;
    QTest::newRow("NTAG215 lock") << u"NTAG215"_s << false << int(osc::TagProtection::Lock) << 6;
    QTest::newRow("1K lock") << u"1K"_s << false << int(osc::TagProtection::Lock) << 30;
    QTest::newRow("NTAG215 factory password") << u"NTAG215 factory"_s << false << int(osc::TagProtection::None) << 6;
}

// Device::checkBar() refuses every step back
void TestDevice::writeBar()
{
    QFETCH(QString, type);
    QFETCH(bool, used);
    QFETCH(int, protection);
    QFETCH(int, steps);
    Device d;
    Saved saved(&d);
    FakeNtag ntag(u"NTAG215"_s);
    FakeClassic classic(type == "4K"_L1 ? 256 : 64);
    const bool isNtag = type.startsWith("NTAG"_L1);
    if (type.endsWith("factory"_L1))
        ntag.auth0 = 4;
    if (used && isNtag)
        writeOpenSpool(&ntag);
    else if (used)
        writeOpenSpool(&classic);
    if (isNtag)
        d.place(&ntag);
    else
        d.place(&classic);
    const auto wanted = osc::TagProtection(protection);
    d.session.begin(osd::openSpoolMode(openSpoolData(), wanted, d.passwords,
                                       wanted == osc::TagProtection::Password ? "Shelf" : ""), d.now);
    QVERIFY(d.until([&] { return d.session.view().state == State::Ask || d.session.view().state == State::Done; }));
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(d.session.view().total, 0); // no bar at the end
    QStringList all;
    for (const int percent : d.steps)
        all << QString::number(percent);
    const QByteArray course = all.join(u' ').toUtf8();
    QVERIFY2(d.steps.size() >= steps, course);
    QCOMPARE(d.steps.first(), 0);
    // NTAG: the last command is a third
    const bool changes = isNtag && (wanted != osc::TagProtection::None || type.endsWith("factory"_L1));
    QVERIFY2(d.steps.last() >= (isNtag ? 65 : 80) && d.steps.last() <= (changes ? 67 : 100), course);
    // No long stop at one place
    for (qsizetype i = 1; i < d.steps.size(); ++i)
        QVERIFY2(d.steps.at(i) - d.steps.at(i - 1) <= 35, course);
}

void TestDevice::writeRefused_data()
{
    QTest::addColumn<QString>("kind");
    QTest::addColumn<QString>("reason");
    QTest::newRow("Bambu Lab") << u"bambu"_s << u"Bambu Lab"_s;
    QTest::newRow("locked NTAG") << u"locked"_s << u"locked (read-only)"_s;
    QTest::newRow("NTAG with password") << u"ntagpwd"_s << u"does not know it"_s;
    QTest::newRow("Classic with password") << u"classicpwd"_s << u"does not know it"_s;
    QTest::newRow("too small") << u"small"_s << u"does not fit on the NTAG213"_s;
}

void TestDevice::writeRefused()
{
    QFETCH(QString, kind);
    QFETCH(QString, reason);
    for (const osc::TagProtection protection : {osc::TagProtection::None, osc::TagProtection::Lock}) {
        Device d;
        FakeClassic classic = bambuTag();
        FakeNtag ntag(kind == "small"_L1 ? u"NTAG213"_s : u"NTAG215"_s);
        if (kind == "classicpwd"_L1) {
            classic = FakeClassic(64);
            QString error;
            for (const mfc::Write &w : mfc::planNdef(64, corebridge::toQByteArray(openSpoolMessage()),
                                                     mfc::Protection::Password, QByteArray::fromHex("A0B1C2D3E4F5"),
                                                     &error))
                classic.memory.replace(w.block * 16, w.data.size(), w.data);
            QVERIFY2(error.isEmpty(), qPrintable(error));
        }
        if (kind == "locked"_L1)
            ntag.lock = QByteArray::fromHex("FFFFFF0FBD");
        if (kind == "ntagpwd"_L1) {
            ntag.auth0 = 4;
            ntag.pwd = QByteArray::fromHex("A1B2C3D4");
        }
        if (kind == "bambu"_L1 || kind == "classicpwd"_L1)
            d.place(&classic);
        else
            d.place(&ntag);
        d.session.begin(osd::openSpoolMode(openSpoolData(), protection, d.passwords), d.now);
        QVERIFY(d.until([&] { return d.session.view().state == State::Refused || d.session.view().state == State::Ask
                                     || d.session.view().state == State::Done || d.session.view().state == State::Failed; }));
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(d.session.view().reasons.size(), size_t(1));
        const std::string text = d.session.view().reasons.front().render();
        QVERIFY2(QString::fromStdString(text).contains(reason), text.c_str());
        const std::string uid = d.session.view().card.uid; // what the check saw
        QVERIFY(!uid.empty());
        d.pc = true;
        QVERIFY(d.until(Tag::PcBusy));
        QCOMPARE(d.session.view().card.uid, uid);
        QCOMPARE(writes(d), 0);
        QCOMPARE(d.releases, 1);
    }
}

void TestDevice::writeLock_data()
{
    QTest::addColumn<bool>("ntag");
    QTest::addColumn<QString>("answer");
    for (const char *answer : {"yes", "no", "none"}) {
        QTest::addRow("NTAG, %s", answer) << true << QString::fromLatin1(answer);
        QTest::addRow("Classic, %s", answer) << false << QString::fromLatin1(answer);
    }
}

void TestDevice::writeLock()
{
    QFETCH(bool, ntag);
    QFETCH(QString, answer);
    Device d;
    FakeNtag a(u"NTAG215"_s);
    FakeClassic b(64);
    if (ntag)
        d.place(&a);
    else
        d.place(&b);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    const osc::Question &q = d.session.view().question;
    QCOMPARE(q.id, "lock-permanent");
    QCOMPARE(q.acceptText.render(), "Write and lock");
    QVERIFY(!q.checkText.isEmpty());
    QCOMPARE(writes(d), 0);
    if (answer != "yes"_L1) {
        if (answer == "no"_L1)
            d.session.answer(false, d.now);
        else
            d.run(121000);
        QCOMPARE(d.session.view().state, State::None);
        QCOMPARE(writes(d), 0);
        QCOMPARE(d.releases, 1);
        return;
    }
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    const std::string message = d.session.view().message.render();
    QCOMPARE(message.rfind("Tag locked permanently."), message.size() - 23);
    QVERIFY2(message.find("written") == std::string::npos, message.c_str());
    // Refused from now on
    d.session.leave(d.now);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
}

void TestDevice::writeNewCc()
{
    for (const osc::TagProtection protection : {osc::TagProtection::None, osc::TagProtection::Lock}) {
        for (const bool yes : {false, true}) {
            Device d;
            FakeNtag a(u"NTAG215"_s);
            a.cc = QByteArray(4, '\0');
            d.place(&a);
            d.session.begin(osd::openSpoolMode(openSpoolData(), protection, d.passwords), d.now);
            QVERIFY(d.until(State::Ask));
            const osc::Question &q = d.session.view().question;
            QCOMPARE(q.id, protection == osc::TagProtection::None ? "ntag-cc" : "lock-permanent");
            QVERIFY(q.text.render().find("not formatted yet") != std::string::npos);
            QVERIFY(!q.checkText.isEmpty());
            d.session.answer(yes, d.now);
            QVERIFY(d.until(yes ? State::Done : State::None));
            QByteArray cc = ntag::defaultCc(u"NTAG215"_s);
            if (protection == osc::TagProtection::Lock)
                cc[3] = 0x0F;
            QCOMPARE(a.cc, yes ? cc : QByteArray(4, '\0'));
            QCOMPARE(writes(d) > 0, yes);
            QCOMPARE(d.releases, 1);
        }
    }
}

void TestDevice::writeTagChanged()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    FakeNtag b(u"NTAG215"_s);
    b.uid = u"04AABBCCDDEE80"_s;
    d.place(&a);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.place(&b);
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Failed));
    QCOMPARE(d.session.view().code, "tag_mismatch");
    QCOMPARE(a.writes + b.writes, 0);
    // Lifted during the question
    d.session.retry(d.now);
    QVERIFY(d.until(State::Ask));
    d.noTag();
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Failed));
    QCOMPARE(d.session.view().message.render(), "No tag on the reader.");
    d.place(&b);
    d.session.retry(d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(d.claims, d.releases);

    // Lost while writing, then again
    FakeClassic c(64);
    int left = 2;
    d.tag = [&](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == "mfcwrite"_L1 && left-- <= 0)
            return error("tag_lost");
        return c.handle(o);
    };
    d.session.leave(d.now);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Failed));
    QVERIFY(!d.session.view().resetUid.empty());
    d.place(&c);
    d.session.retry(d.now);
    QVERIFY(d.until(State::Done));
}

void TestDevice::writeSilentReader()
{
    // Silent from the nth command of the flow
    for (const char *from : {"ntagread", "ntagwrite"}) {
        Device d;
        FakeNtag a(u"NTAG215"_s);
        d.place(&a);
        bool asked = false;
        d.tag = [&](const QJsonObject &o) {
            if (asked && o.value(u"cmd"_s) == QLatin1StringView(from))
                d.silent = true;
            return a.handle(o);
        };
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock, d.passwords), d.now);
        QVERIFY(d.until(State::Ask));
        asked = true;
        d.session.answer(true, d.now);
        // The command that turns silent is answered still
        QVERIFY(d.until([&] { return d.silent; }));
        QVERIFY(d.until(State::Failed));
        const std::string message = d.session.view().message.render();
        QVERIFY2(message.find("did not answer") != std::string::npos
                     || message.find("could not be changed") != std::string::npos
                     || message.find("Writing failed") != std::string::npos,
                 message.c_str());
        QCOMPARE(d.releases, 1);
    }
}

void TestDevice::writeNextTag()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    FakeNtag b(u"NTAG215"_s);
    b.uid = u"04AABBCCDDEE80"_s;
    d.place(&a);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    const int once = a.writes; // several commands
    d.session.retry(d.now);
    QVERIFY(d.session.view().otherTag);
    d.run(3000);
    QCOMPARE(d.session.view().state, State::Wait);
    QCOMPARE(a.writes, once);
    // Both while swapping: goes on waiting
    d.tag = [](const QJsonObject &) { return error("several_tags"); };
    d.run(3000);
    QCOMPARE(d.session.view().state, State::Wait);
    QVERIFY(d.session.view().otherTag);
    QCOMPARE(a.writes, once);
    // Straight on to the next one
    d.place(&b);
    QVERIFY(d.until(State::Done));
    QCOMPARE(a.writes, once);
    QCOMPARE(b.writes, once);
    QCOMPARE(d.claims, d.releases);
    // Every tag passes the check
    d.session.retry(d.now);
    FakeClassic bambu = bambuTag();
    d.place(&bambu);
    QVERIFY(d.until(State::Refused));
    // Left: the tag may be written again
    d.session.leave(d.now);
    d.place(&b);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(b.writes, 2 * once);
}

void TestDevice::writeSameTagOnce()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    const int once = a.writes;
    // Never lifted: back to the start screen
    d.session.retry(d.now);
    const long long start = d.now;
    QVERIFY(d.until(State::None));
    QVERIFY(d.now - start >= 60000 && d.now - start < 62000);
    QCOMPARE(a.writes, once);
    QCOMPARE(d.claims, d.releases);

    // Lifted and placed again
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(a.writes, 2 * once);
    d.session.retry(d.now);
    for (int i = 0; i < 5; ++i) {
        d.noTag();
        d.run(1500);
        d.place(&a);
        d.run(1500);
        QCOMPARE(d.session.view().state, State::Wait);
        QVERIFY(d.session.view().otherTag);
    }
    QCOMPARE(a.writes, 2 * once);
    // The reader fails while it lies there
    int failures = 6;
    d.tag = [&](const QJsonObject &o) { return failures-- > 0 ? error("busy") : a.handle(o); };
    d.run(5000);
    QCOMPARE(a.writes, 2 * once);
}

void TestDevice::writeInvalid()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    osc::openspool::Data data = openSpoolData();
    data.colorHex = "FF00";
    d.session.begin(osd::openSpoolMode(data, osc::TagProtection::None, d.passwords), d.now);
    QCOMPARE(d.session.view().state, State::Failed);
    QVERIFY(!d.session.view().message.isEmpty());
    d.run(5000);
    QCOMPARE(writes(d), 0);
    QCOMPARE(d.claims, d.releases);
}

void TestDevice::openSpoolTile()
{
    Device d;
    bool present = true;
    QVERIFY(d.session.openSpoolReasons(openSpoolMessage(), osc::TagProtection::None, &present).empty());
    QVERIFY(!present);
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(d.session.openSpoolReasons(openSpoolMessage(), osc::TagProtection::None, &present).empty());
    QVERIFY(present);
    FakeNtag small(u"NTAG213"_s);
    small.uid = u"04AABBCCDDEE80"_s;
    d.place(&small);
    QVERIFY(d.until([&] { return d.session.view().card.uid == "04AABBCCDDEE80"; }));
    QCOMPARE(d.session.openSpoolReasons(openSpoolMessage(), osc::TagProtection::None, &present).size(), size_t(1));
    QVERIFY(present);
}

namespace {

// One of both kinds
struct AnyTag
{
    AnyTag(Device *d, bool isNtag) : ntag(isNtag)
    {
        d->tag = [this](const QJsonObject &o) { return handle(o); };
    }
    QJsonObject handle(const QJsonObject &o) { return ntag ? a.handle(o) : b.handle(o); }
    std::string uid() const { return (ntag ? a.uid : b.uid).toStdString(); }
    // PWD and PACK, empty: none
    osc::Bytes password() const
    {
        if (ntag)
            return a.auth0 < a.pages ? corebridge::toBytes(a.pwd + a.pack) : osc::Bytes();
        const QByteArray keyB = b.memory.mid(7 * 16 + 10, 6);
        return keyB == QByteArray(6, char(0xFF)) ? osc::Bytes() : corebridge::toBytes(keyB);
    }
    FakeNtag a{u"NTAG215"_s};
    FakeClassic b{64};
    bool ntag;
};

void tagKinds()
{
    QTest::addColumn<bool>("ntag");
    QTest::newRow("NTAG") << true;
    QTest::newRow("Classic") << false;
}

} // namespace

void TestDevice::passwordWrites_data()
{
    tagKinds();
}

void TestDevice::passwordWrites()
{
    QFETCH(bool, ntag);
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, ntag);
    const auto write = [&](osc::TagProtection protection, const std::string &name) {
        d.session.leave(d.now);
        d.session.begin(osd::openSpoolMode(openSpoolData(), protection, d.passwords, name), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
    };
    // New, the same again, another one
    for (const std::string name : {"Shelf", "Shelf", "Box"}) {
        write(osc::TagProtection::Password, name);
        const std::string message = d.session.view().message.render();
        QVERIFY2(d.session.view().state == State::Done, message.c_str());
        QVERIFY2(message.find("protected with password \"" + name + "\" (saved)") != std::string::npos, message.c_str());
        QVERIFY2(message.find("Only this device has the password “" + name + "”") != std::string::npos, message.c_str());
        QVERIFY(!saved.passwords.isOpen());
        QVERIFY(tag.password() == saved.digits(name));
        QCOMPARE(saved.links(tag.uid()), name);
    }
    // The start screen knows it, too
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(d.session.view().card.canReset);
    QVERIFY(!saved.passwords.isOpen());
    bool present = false;
    QVERIFY(d.session.openSpoolReasons(openSpoolMessage(), osc::TagProtection::None, &present).empty());
    // Exported: no note any more
    saved.passwords.open();
    saved.passwords.setBackedUp();
    saved.passwords.close();
    write(osc::TagProtection::Password, "Box");
    QCOMPARE(d.session.view().state, State::Done);
    QVERIFY(d.session.view().message.render().find("Only this device") == std::string::npos);
    // None asks first
    const int before = writes(d);
    write(osc::TagProtection::None, {});
    QCOMPARE(d.session.view().state, State::Ask);
    QCOMPARE(d.session.view().question.id, std::string("protection-remove"));
    QVERIFY(d.session.view().question.text.render().find("“Box”") != std::string::npos);
    d.session.answer(false, d.now);
    QCOMPARE(d.session.view().state, State::None);
    QCOMPARE(writes(d), before);
    QVERIFY(!saved.passwords.isOpen());
    write(osc::TagProtection::None, {});
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QVERIFY(tag.password().empty());
    QCOMPARE(saved.links(tag.uid()), std::string());
    // Not protected: no question
    write(osc::TagProtection::None, {});
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(d.claims, d.releases);
}

void TestDevice::passwordReset_data()
{
    tagKinds();
}

void TestDevice::passwordReset()
{
    QFETCH(bool, ntag);
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, ntag);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QVERIFY(d.until(State::Done));
    // Without the card: refused with the reason
    saved.card.state = osd::Storage::State::NoCard;
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(!d.session.view().card.canReset);
    QCOMPARE(d.session.view().card.resetBlockers.back().render(), "No microSD card found. Insert a card formatted with FAT32.");
    const int before = writes(d);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    QCOMPARE(d.session.view().reasons.back().render(), "No microSD card found. Insert a card formatted with FAT32.");
    QCOMPARE(writes(d), before);
    // Inserted meanwhile
    saved.card.state = osd::Storage::State::Ready;
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    d.session.begin(osd::resetMode(d.session.view().card.uid, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    if (d.session.view().state == State::Ask)
        d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QVERIFY(tag.password().empty());
    QCOMPARE(saved.links(tag.uid()), std::string());
    QVERIFY(!saved.passwords.isOpen());
}

// Removing it stopped before the directory
void TestDevice::passwordInDirectory()
{
    Device d;
    Saved saved(&d);
    FakeClassic tag(64);
    d.place(&tag);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QVERIFY(d.until(State::Done));
    const QByteArray key = tag.keyB(0);
    for (int s = 1; s < 16; ++s)
        tag.setTrailer(s, mfc::ndefKeyA(), QByteArray::fromHex("7F0788"), 0x40, mfc::transportKey());
    const QByteArray half = tag.memory;
    const auto card = [&]() -> const osd::Card & {
        d.session.leave(d.now);
        d.noTag();
        d.until(Tag::None);
        d.place(&tag);
        d.until(Tag::Present);
        return d.session.view().card;
    };
    const auto run = [&](const std::shared_ptr<osd::Mode> &mode) {
        d.session.leave(d.now);
        d.session.begin(mode, d.now);
        QVERIFY(d.until([&] { return ended(d); }));
    };
    QVERIFY(card().protection == osc::TagProtection::Password);
    QVERIFY(d.session.view().card.canReset && !d.session.view().card.needsPassword);
    // Without the card: told, not one write
    saved.card.state = osd::Storage::State::NoCard;
    const int before = writes(d);
    QVERIFY(!card().canReset && d.session.view().card.needsPassword);
    QCOMPARE(d.session.view().card.resetBlockers.back().render(), "No microSD card found. Insert a card formatted with FAT32.");
    run(osd::resetMode({}, d.passwords));
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(d.session.view().reasons.back().render(), "No microSD card found. Insert a card formatted with FAT32.");
    QCOMPARE(writes(d), before);
    saved.card.state = osd::Storage::State::Ready;
    // Never known here: writing works, the directory stays
    d.passwords = nullptr;
    run(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(tag.keyB(0), key);
    // Known: asked, then removed
    d.passwords = &saved.passwords;
    run(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords));
    QCOMPARE(d.session.view().state, State::Ask);
    QCOMPARE(d.session.view().question.id, "protection-remove");
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(tag.keyB(0), mfc::transportKey());
    QCOMPARE(saved.links(tag.uid.toStdString()), std::string());
    // Reset from the same state
    tag.memory = half;
    saved.passwords.open();
    saved.passwords.setForUid(tag.uid.toStdString(), "Shelf");
    saved.passwords.close();
    QVERIFY(card().canReset);
    run(osd::resetMode({}, d.passwords));
    if (d.session.view().state == State::Ask)
        d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.access(s), QByteArray::fromHex("FF0780"));
    // Only a reset asks for the directory's password
    tag.memory = half;
    tag.setTrailer(5, QByteArray::fromHex("0A0B0C0D0E0F"), QByteArray::fromHex("7F0788"), 0x40, mfc::transportKey());
    saved.card.state = osd::Storage::State::NoCard;
    QVERIFY(card().needsPassword);
    QCOMPARE(d.session.view().card.resetBlockers.size(), size_t(3)); // sector 0, sector 5, card
    bool ok = false;
    QCOMPARE(d.session.openSpoolReasons(openSpoolMessage(), osc::TagProtection::None, &ok).size(), size_t(1));
    QVERIFY(ok);
    run(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords));
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(d.session.view().reasons.size(), size_t(1));
    QCOMPARE(d.session.view().reasons[0].render(), "Sector 5: no known key fits.");
    QVERIFY(!saved.passwords.isOpen());
}

// Data that never fits: no reset offered
void TestDevice::openSpoolTooLarge()
{
    Device d;
    FakeNtag tag(u"NTAG213"_s);
    d.place(&tag);
    for (const char fill : {'\0', 'x'}) { // empty, and in use
        tag.data.fill(fill);
        d.session.leave(d.now);
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(d.session.view().reasons.size(), size_t(1));
        QVERIFY(d.session.view().reasons[0].render().find("does not fit") != std::string::npos);
        QVERIFY(d.session.view().resetUid.empty());
        QCOMPARE(tag.writes, 0);
    }
}

// Block 0 repaired: the sectors keep their password
void TestDevice::passwordWrongType_data()
{
    QTest::addColumn<bool>("other");
    QTest::addColumn<bool>("locked");
    QTest::addColumn<bool>("obeys");
    QTest::newRow("this tag") << false << false << false;
    QTest::newRow("another tag before") << true << false << false;
    QTest::newRow("password in sector 0") << false << true << false;
    QTest::newRow("password keeps block 0") << false << true << true;
}

void TestDevice::passwordWrongType()
{
    QFETCH(bool, other);
    QFETCH(bool, locked);
    QFETCH(bool, obeys);
    Device d;
    Saved saved(&d);
    FakeNtag before(u"NTAG215"_s);
    FakeClassic tag(64);
    d.place(&tag);
    if (locked) {
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
        QVERIFY(d.until(State::Done));
        d.session.leave(d.now);
    }
    tag.block0Writable = true;
    tag.block0Obeys = obeys;
    tag.sakFromBlock0 = true;
    tag.memory.replace(0, 16, QByteArray::fromHex("3A1C6DAEE500440003EF37C33A19A090"));
    const std::string uid = tag.uid.toStdString();
    saved.passwords.open();
    saved.passwords.setForUid(uid, "Shelf");
    saved.passwords.close();
    const int written = writes(d);
    if (other)
        d.place(&before);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    if (other) {
        QVERIFY(d.until([&] { return saved.passwords.isOpen(); }));
        d.noTag(); // lifted while it is read
        d.run(3000);
        d.place(&tag);
    }
    QVERIFY(d.until([&] { return ended(d); }));
    if (obeys) {
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(writes(d), written);
    } else {
        QCOMPARE(d.session.view().state, State::Ask);
        d.session.answer(true, d.now);
        QVERIFY(d.until(State::Done));
        QCOMPARE(tag.block(0), QByteArray::fromHex("3A1C6DAEE508040003EF37C33A19A090"));
    }
    QVERIFY(!saved.passwords.isOpen());
    QCOMPARE(saved.links(uid), std::string("Shelf"));
}

void TestDevice::passwordUnknown_data()
{
    tagKinds();
}

void TestDevice::passwordUnknown()
{
    QFETCH(bool, ntag);
    Device other, d;
    Saved elsewhere(&other), saved(&d);
    AnyTag tag(&other, ntag);
    elsewhere.vault.drawn = 500;
    elsewhere.passwords.open();
    QCOMPARE(elsewhere.passwords.create("Strange", false), osd::Secrets::State::Ok);
    elsewhere.passwords.close();
    other.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, other.passwords, "Strange"),
                        other.now);
    QVERIFY(other.until(State::Done));
    d.tag = [&](const QJsonObject &o) { return tag.handle(o); };
    for (const osc::TagProtection protection : {osc::TagProtection::None, osc::TagProtection::Password}) {
        d.session.leave(d.now);
        d.session.begin(osd::openSpoolMode(openSpoolData(), protection, d.passwords,
                                           protection == osc::TagProtection::Password ? "Shelf" : ""), d.now);
        QVERIFY(d.until(State::Refused));
        QCOMPARE(d.session.view().reasons.size(), size_t(1));
        QVERIFY(d.session.view().reasons[0].render().find("does not know it") != std::string::npos);
        QVERIFY(!saved.passwords.isOpen());
    }
    QCOMPARE(writes(d), 0);
    QCOMPARE(saved.links(tag.uid()), std::string());
    // Whether the chosen one fits is still open
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    bool present = false;
    QCOMPARE(d.session.openSpoolReasons(openSpoolMessage(), osc::TagProtection::None, &present).size(), size_t(1));
    QVERIFY(d.session.openSpoolReasons(openSpoolMessage(), osc::TagProtection::Password, &present).empty());
    // Same digits under another name: chosen, it fits
    osd::Passwords::Merged merged;
    elsewhere.passwords.open();
    osc::pwexport::Content content = elsewhere.passwords.content();
    content.linked.clear();
    content.pending.clear();
    saved.passwords.open();
    QCOMPARE(saved.passwords.merge(content, false, &merged), osd::Secrets::State::Ok);
    saved.passwords.close();
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Strange"), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(saved.links(tag.uid()), std::string("Strange"));
}

void TestDevice::passwordNotStarted()
{
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    const auto begin = [&](const std::string &name) {
        d.session.leave(d.now);
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, name), d.now);
        return d.session.view().message.render();
    };
    QCOMPARE(begin("Gone"), "Choose or create a password first.");
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(begin(""), "Choose or create a password first.");
    saved.card.state = osd::Storage::State::NoCard;
    QCOMPARE(begin("Shelf"), "No microSD card found. Insert a card formatted with FAT32.");
    QCOMPARE(d.session.view().state, State::Failed);
    saved.card.state = osd::Storage::State::Ready;
    saved.card.files.clear();
    QVERIFY(begin("Shelf").find("does not have the key") != std::string::npos);
    QVERIFY(!saved.passwords.isOpen());
    d.session.leave(d.now);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, nullptr, "Shelf"), d.now);
    QCOMPARE(d.session.view().state, State::Failed);
    d.run(3000);
    QCOMPARE(writes(d), 0);
    QCOMPARE(d.claims, d.releases);
    // No protection needs no card
    d.session.leave(d.now);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
}

void TestDevice::passwordNotNoted_data()
{
    tagKinds();
}

// Nothing is written unless the device noted it
void TestDevice::passwordNotNoted()
{
    QFETCH(bool, ntag);
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, ntag);
    saved.vault.full = true;
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(d.session.view().code, std::string("save_failed"));
    const std::string message = d.session.view().message.render();
    QVERIFY2(message.find("nothing written.\nThe tag passwords could not be saved") != std::string::npos, message.c_str());
    QCOMPARE(writes(d), 0);
    QVERIFY(!saved.passwords.isOpen());
    saved.vault.full = false;
    d.session.retry(d.now);
    QVERIFY(d.until(State::Done));
}

// After the first write the card is unneeded
void TestDevice::passwordCardPulled()
{
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    d.tag = [&](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == "ntagwrite"_L1)
            saved.card.state = osd::Storage::State::NoCard;
        return tag.handle(o);
    };
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    saved.card.state = osd::Storage::State::Ready;
    QVERIFY(tag.password() == saved.digits("Shelf"));
    QCOMPARE(saved.links(tag.uid()), std::string("/Shelf")); // known all the same
    d.tag = [&](const QJsonObject &o) { return tag.handle(o); };
    d.session.leave(d.now);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(saved.links(tag.uid()), std::string("Shelf"));
}

void TestDevice::passwordRemovedWithCc()
{
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    const osc::Bytes digits = saved.digits("Box");
    tag.a.cc = QByteArray(4, '\0');
    tag.a.auth0 = 4;
    tag.a.pwd = corebridge::toQByteArray(digits.substr(0, 4));
    tag.a.pack = corebridge::toQByteArray(digits.substr(4));
    saved.passwords.open();
    saved.passwords.setForUid(tag.uid(), "Box");
    saved.passwords.close();
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    const osc::Question &q = d.session.view().question;
    QCOMPARE(q.id, std::string("ntag-cc"));
    QVERIFY(q.text.render().find("“Box”") != std::string::npos);
    QVERIFY(q.text.render().find("not formatted yet") != std::string::npos);
    QVERIFY(!q.checkText.isEmpty());
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QVERIFY(tag.password().empty());
}

// The form still knows an earlier choice's name
void TestDevice::passwordOnlyForPassword()
{
    for (const osc::TagProtection protection : {osc::TagProtection::None, osc::TagProtection::Lock}) {
        Device d;
        Saved saved(&d);
        AnyTag tag(&d, true);
        const auto write = [&] {
            d.session.leave(d.now);
            d.session.begin(osd::openSpoolMode(openSpoolData(), protection, d.passwords, "Shelf"), d.now);
            QVERIFY(d.until([&] { return ended(d); }));
        };
        // Has it, but the device does not know
        const osc::Bytes digits = saved.digits("Shelf");
        tag.a.auth0 = 4;
        tag.a.pwd = corebridge::toQByteArray(digits.substr(0, 4));
        tag.a.pack = corebridge::toQByteArray(digits.substr(4));
        write();
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(writes(d), 0);
        tag.a.auth0 = 0xFF;
        write();
        if (protection == osc::TagProtection::Lock)
            d.session.answer(true, d.now);
        QVERIFY(d.until(State::Done));
        QVERIFY(d.session.view().message.render().find("password") == std::string::npos);
    }
}

// AUTHLIM: wrong passwords lock the tag for good
// Reading needs the password, too
void TestDevice::passwordReadProtected()
{
    Device d;
    Saved saved(&d);
    FakeNtag tag(u"NTAG215"_s);
    d.place(&tag);
    const auto write = [&] {
        d.session.leave(d.now);
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
    };
    write();
    QCOMPARE(d.session.view().state, State::Done);
    tag.access = 0x80;
    tag.data.fill('\0');
    write();
    QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
    QVERIFY(tag.data.count('\0') < tag.data.size());
}

void TestDevice::passwordLimitedTries()
{
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    int wrong = 0;
    bool stop = false;
    d.tag = [&](const QJsonObject &o) {
        const bool protect = o.value(u"cmd"_s) == "ntagprotect"_L1;
        const QJsonObject reply = tag.handle(o);
        wrong = reply.value(u"code"_s) == "auth_failed"_L1 ? wrong + 1 : o.contains(u"pwd"_s) ? 0 : wrong;
        return stop && protect ? error("tag_lost") : reply;
    };
    const auto write = [&](const std::string &name) {
        d.session.leave(d.now);
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, name), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
    };
    tag.a.access = 3;
    write("Shelf");
    QCOMPARE(d.session.view().state, State::Done);
    write("Box");
    QCOMPARE(d.session.view().state, State::Done);
    stop = true;
    write("Shelf"); // the tag has it, the reply is lost
    QCOMPARE(d.session.view().state, State::Failed);
    stop = false;
    QCOMPARE(saved.links(tag.uid()), std::string("Box/Shelf"));
    // Laid down again and again: no guess
    d.session.leave(d.now);
    for (int i = 0; i < 5; ++i) {
        const auto lying = d.tag;
        d.noTag();
        d.run(2000);
        d.tag = lying;
        QVERIFY(d.until(Tag::Present));
        QVERIFY(!d.session.view().card.canReset);
        QVERIFY(d.session.view().card.needsPassword);
        QCOMPARE(d.session.view().card.resetBlockers.size(), size_t(1));
        QCOMPARE(d.session.view().card.resetBlockers[0].render(),
                 "A password protects the tag, and it counts wrong ones. The saved password is only tried when writing "
                 "or resetting.");
    }
    QCOMPARE(wrong, 0);
    // One for each request
    write("Shelf");
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(wrong, 1);
    QCOMPARE(d.session.view().reasons.size(), size_t(1));
    QCOMPARE(d.session.view().reasons[0].render(),
             "The tag refused the saved password “Box”. It counts wrong passwords and locks itself for good after too "
             "many of them. The next try uses “Shelf”.");
    write("Shelf");
    QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
    QCOMPARE(saved.links(tag.uid()), std::string("Shelf"));
    QCOMPARE(wrong, 0);
    // A single one is no proof
    tag.a.pwd = QByteArray(4, '\x77');
    d.session.leave(d.now);
    for (int i = 0; i < 5; ++i) {
        QVERIFY(d.until(Tag::Present));
        QVERIFY(!d.session.view().card.canReset);
        d.session.checkAgain();
        d.run(3000);
    }
    QCOMPARE(wrong, 0);
    const QByteArray before = tag.a.data;
    write("Box");
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(wrong, 1);
    write("Box");
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(wrong, 2);
    QCOMPARE(d.session.view().reasons[0].render(),
             "The tag refused the saved password “Box”. It counts wrong passwords and locks itself for good after too "
             "many of them.");
    QCOMPARE(tag.a.data, before);
    // Not readable: the limit is unknown
    tag.a.access = 0x82;
    wrong = 0;
    d.session.leave(d.now);
    d.run(5000);
    QCOMPARE(wrong, 0);
    write("Box");
    QCOMPARE(wrong, 1);
}

void TestDevice::passwordLimitedPending_data()
{
    QTest::addColumn<int>("access");
    QTest::addColumn<bool>("reset"); // else protection None
    for (const int access : {0, 3}) {
        QTest::addRow("reset, limit %d", access) << access << true;
        QTest::addRow("none, limit %d", access) << access << false;
    }
}

// Change cut; the tag has the new one
void TestDevice::passwordLimitedPending()
{
    QFETCH(int, access);
    QFETCH(bool, reset);
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    bool stop = false;
    int wrong = 0;
    d.tag = [&](const QJsonObject &o) {
        const QJsonObject reply = tag.handle(o);
        wrong += reply.value(u"code"_s) == "auth_failed"_L1;
        return stop && o.value(u"cmd"_s) == "ntagprotect"_L1 ? error("tag_lost") : reply;
    };
    tag.a.access = access;
    for (const char *name : {"Shelf", "Box"}) {
        d.session.leave(d.now);
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, name), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        stop = true;
    }
    stop = false;
    QCOMPARE(saved.links(tag.uid()), std::string("Shelf/Box"));
    QCOMPARE(wrong, 0);
    const auto begin = [&] {
        d.session.leave(d.now);
        d.session.begin(reset ? osd::resetMode({}, d.passwords)
                              : osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
    };
    if (access) {
        begin();
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(wrong, 1);
        const std::string reason = d.session.view().reasons.back().render();
        QVERIFY2(reason.find("“Shelf”") != std::string::npos && reason.find("“Box”") != std::string::npos,
                 reason.c_str());
    }
    begin();
    QCOMPARE(d.session.view().state, State::Ask);
    QCOMPARE(d.session.view().question.id, std::string(reset ? "reset" : "protection-remove"));
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QVERIFY(tag.password().empty());
    QCOMPARE(saved.links(tag.uid()), std::string());
}

void TestDevice::passwordHalfReset_data()
{
    QTest::addColumn<int>("access");
    QTest::newRow("no limit") << 0;
    QTest::newRow("limit") << 1;
}

// PWD is written before AUTH0
void TestDevice::passwordHalfReset()
{
    QFETCH(int, access);
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    int wrong = 0;
    bool stop = false;
    d.tag = [&](const QJsonObject &o) {
        if (stop && o.value(u"cmd"_s) == "ntagprotect"_L1) {
            tag.a.pwd = QByteArray::fromHex(o.value(u"newpwd"_s).toString().toLatin1());
            return error("tag_lost");
        }
        const QJsonObject reply = tag.handle(o);
        wrong += reply.value(u"code"_s) == "auth_failed"_L1;
        return reply;
    };
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QVERIFY(d.until(State::Done));
    tag.a.access = access;
    for (const bool cut : {true, false}) {
        stop = cut;
        d.session.leave(d.now);
        d.session.begin(osd::resetMode({}, d.passwords), d.now);
        QVERIFY(d.until(State::Ask));
        d.session.answer(true, d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, cut ? State::Failed : State::Done);
        QCOMPARE(tag.a.pwd, QByteArray(4, '\xFF'));
        QVERIFY(tag.password().empty());
    }
    QCOMPARE(wrong, 0);
    QCOMPARE(saved.links(tag.uid()), std::string());
}

// The card cannot help there
void TestDevice::passwordOtherFamily()
{
    Device d(Pn5180);
    Saved saved(&d);
    AnyTag tag(&d, true);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QVERIFY(d.until(State::Done));
    saved.card.state = osd::Storage::State::NoCard;
    d.session.leave(d.now);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Refused));
    QCOMPARE(d.session.view().reasons.back().render(), "No microSD card found. Insert a card formatted with FAT32.");
    d.noTag();
    d.run(2000);
    const std::shared_ptr<fake::TagV> other = fake::slix2Genuine();
    other->locked = {3};
    other->pointer = 40;
    other->conditions = 0x02; // a password does not help
    FakeReaderV reader({other});
    d.place(&reader);
    d.session.retry(d.now); // the same process goes on
    QVERIFY(d.until(State::Refused));
    QCOMPARE(d.session.view().reasons.size(), size_t(1));
    QCOMPARE(d.session.view().reasons[0].render(), "The tag is locked for good.");
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(!d.session.view().card.needsPassword);
}

// The link goes once the card is back
void TestDevice::resetWithoutCard()
{
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    saved.passwords.open();
    saved.passwords.setForUid(tag.uid(), "Shelf");
    saved.passwords.close();
    QCOMPARE(saved.links(tag.uid()), std::string("Shelf"));
    saved.card.state = osd::Storage::State::NoCard;
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QVERIFY(!saved.passwords.isOpen());
    saved.card.state = osd::Storage::State::Ready;
    QCOMPARE(saved.links(tag.uid()), std::string());
}

// The tag stays on the reader
void TestDevice::passwordReadAgain()
{
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QVERIFY(d.until(State::Done));
    saved.card.state = osd::Storage::State::NoCard;
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(!d.session.view().card.canReset);
    QVERIFY(d.session.view().card.needsPassword);
    saved.card.state = osd::Storage::State::Ready;
    d.run(5000);
    QVERIFY(!d.session.view().card.canReset);
    const unsigned placed = d.session.view().placed;
    d.session.checkAgain();
    d.run(5000);
    QCOMPARE(d.session.view().tag, Tag::Present);
    QVERIFY(d.session.view().card.canReset);
    QVERIFY(!d.session.view().card.needsPassword);
    QCOMPARE(d.session.view().placed, placed);
    // Read once, not all the time
    const auto commands = d.commands.size();
    d.run(500);
    const auto pause = d.commands.size() - commands;
    d.run(500);
    QVERIFY(d.commands.size() - commands <= 2 * pause + 2);
    // During a process: nothing
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.checkAgain();
    QCOMPARE(d.session.view().state, State::Ask);
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
}

// From a stopped reset: no question, no password
void TestDevice::passwordFactory()
{
    for (const osc::TagProtection protection : {osc::TagProtection::None, osc::TagProtection::Password}) {
        Device d;
        Saved saved(&d);
        AnyTag tag(&d, true);
        tag.a.auth0 = 4;
        d.session.begin(osd::openSpoolMode(openSpoolData(), protection, d.passwords,
                                           protection == osc::TagProtection::Password ? "Shelf" : ""), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        QVERIFY(tag.password() == (protection == osc::TagProtection::Password ? saved.digits("Shelf") : osc::Bytes()));
    }
}

void TestDevice::passwordBreaks_data()
{
    QTest::addColumn<bool>("ntag");
    QTest::addColumn<bool>("answered"); // the command still ran
    QTest::addColumn<QString>("what");
    for (const char *what : {"protect", "change", "remove", "reset"}) {
        for (const bool ntag : {true, false}) {
            QTest::addRow("%s, %s, not run", ntag ? "NTAG" : "Classic", what) << ntag << false << QString::fromLatin1(what);
            QTest::addRow("%s, %s, run", ntag ? "NTAG" : "Classic", what) << ntag << true << QString::fromLatin1(what);
        }
    }
}

// Lost at every write command, then the restart
void TestDevice::passwordBreaks()
{
    QFETCH(bool, ntag);
    QFETCH(bool, answered);
    QFETCH(QString, what);
    for (int at = 0;; ++at) {
        QVERIFY(at < 100);
        Device d;
        Saved saved(&d);
        AnyTag tag(&d, ntag);
        const auto begin = [&](bool same) {
            d.session.leave(d.now);
            const std::string name = same || what != "change"_L1 ? "Shelf" : "Box";
            if (what == "reset"_L1 && !same)
                d.session.begin(osd::resetMode({}, d.passwords), d.now);
            else if (what == "remove"_L1 && !same)
                d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
            else
                d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, name),
                                d.now);
            bool reached = d.until([&] { return ended(d); });
            if (reached && d.session.view().state == State::Ask) {
                d.session.answer(true, d.now);
                reached = d.until([&] { return ended(d); });
            }
            return reached;
        };
        if (what != "protect"_L1) {
            QVERIFY(begin(true));
            QCOMPARE(d.session.view().state, State::Done);
        }
        int left = at;
        bool broken = false;
        d.tag = [&](const QJsonObject &o) {
            const QString cmd = o.value(u"cmd"_s).toString();
            if (broken)
                return error("no_tag");
            if ((cmd.startsWith("ntag"_L1) && cmd != "ntagread"_L1) || cmd == "mfcwrite"_L1) {
                if (left-- == 0) {
                    broken = true;
                    if (answered)
                        tag.handle(o);
                    return error("tag_lost");
                }
            }
            return tag.handle(o);
        };
        QVERIFY(begin(false));
        if (!broken) { // more commands than writes
            QCOMPARE(d.session.view().state, State::Done);
            QVERIFY(at > 1);
            return;
        }
        QCOMPARE(d.session.view().state, State::Failed);
        QVERIFY(!saved.passwords.isOpen());
        // Restart
        Device again;
        again.passwords = &saved.passwords;
        again.tag = [&](const QJsonObject &o) { return tag.handle(o); };
        const bool toBox = what == "change"_L1;
        again.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, again.passwords,
                                               toBox ? "Box" : "Shelf"), again.now);
        QVERIFY(again.until([&] { return ended(again); }));
        QVERIFY2(again.session.view().state == State::Done,
                 qPrintable(u"command %1: "_s.arg(at) + QString::fromStdString(again.session.view().message.render()
                     + (again.session.view().reasons.empty() ? "" : again.session.view().reasons[0].render()))));
        QVERIFY(tag.password() == saved.digits(toBox ? "Box" : "Shelf"));
        QCOMPARE(saved.links(tag.uid()), std::string(toBox ? "Box" : "Shelf"));
    }
}

void TestDevice::passwordsClosed()
{
    Device d;
    Saved saved(&d);
    AnyTag tag(&d, true);
    // Waiting
    d.noTag();
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    d.run(1000);
    QCOMPARE(d.session.view().state, State::Wait);
    QVERIFY(saved.passwords.isOpen());
    d.session.leave(d.now);
    QVERIFY(!saved.passwords.isOpen());
    // Asking, no answer
    d.tag = [&](const QJsonObject &o) { return tag.handle(o); };
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    QVERIFY(saved.passwords.isOpen());
    d.run(121000);
    QCOMPARE(d.session.view().state, State::None);
    QVERIFY(!saved.passwords.isOpen());
    // The PC uses the reader
    d.pc = true;
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    QCOMPARE(d.session.view().state, State::Failed);
    QVERIFY(!saved.passwords.isOpen());
}

void TestDevice::pickColor()
{
    namespace fil = osd::filaments;
    const fil::Maker makers[] = {{"Acme", 0, 2}};
    const fil::Material materials[] = {{"PLA+", 0, 2}, {"HTPLA+", 2, 1}};
    const fil::Color colors[] = {{"Pink", 0x00FF00, 0, 6}, {"Klar", 0x3CD8100C, 1, 8}, {"Red", 0xFF0000, 1, 6}};
    const fil::Values values[] = {{200, 215, {1000}, {175}}, {0, 0, {250, 1000}, {175, 285}}};
    const fil::Table t = {makers, materials, colors, values, 1, 2, 3, 2};

    osd::Filament f;
    f.data.note = "mine";
    f.pickColor(t, 0, 0, 0);
    QVERIFY(f.listed && !f.ownCode);
    QCOMPARE(f.data.brand, "Acme");
    QCOMPARE(f.data.material, "PLA+");
    QCOMPARE(f.data.type, osc::openspool::typeForMaterial("PLA+"));
    QCOMPARE(f.data.colorName, "Pink");
    QCOMPARE(f.data.colorHex, "00FF00");
    QCOMPARE(f.data.minTemp, 200);
    QCOMPARE(f.data.maxTemp, 215);
    QCOMPARE(f.data.weight, "1000");
    QCOMPARE(f.data.diameter, "1.75");
    QCOMPARE(f.data.note, "mine");
    QVERIFY(osc::openspool::validate(f.data).empty());
    // Several values: none chosen; no temperature: by type
    f.pickColor(t, 0, 0, 1);
    QVERIFY(f.data.colorHex.empty());
    QVERIFY(f.listed && f.ownCode);
    QVERIFY(f.data.weight.empty());
    QVERIFY(f.data.diameter.empty());
    int lo = 0, hi = 0;
    QVERIFY(osc::openspool::defaultTemperatures(f.data.type, &lo, &hi));
    QCOMPARE(f.data.minTemp, lo);
    QCOMPARE(f.data.maxTemp, hi);
    QVERIFY(!osc::openspool::validate(f.data).empty()); // no color code
    // Unknown type: nothing left over
    f.pickColor(t, 0, 1, 2);
    QVERIFY(f.data.type.empty());
    QCOMPARE(f.data.minTemp, 0);
    f.pickType("PLA");
    QCOMPARE(f.data.type, "PLA");
    QCOMPARE(f.data.minTemp, lo);
    // Out of range: unchanged
    const std::string brand = f.data.brand;
    f.pickColor(t, 1, 0, 0);
    f.pickColor(t, 0, 2, 0);
    f.pickColor(t, 0, 0, 3);
    f.pickColor(t, -1, -1, -1);
    QCOMPARE(f.data.brand, brand);
    QCOMPARE(f.data.colorName, "Red");
    QCOMPARE(int(f.values.weights[1]), 1000);
}

// vendor|material|filament|colors|temperature|weight|diameter
void TestDevice::pickSpool_data()
{
    QTest::addColumn<QString>("spool");
    // brand|type|material|name|hex|min|max|weight|diameter|index
    QTest::addColumn<QString>("form");
    QTest::newRow("listed") << u"Acme|PLA+|Pink||0|0|0"_s << u"Acme|PLA|PLA+|Pink|00FF00|200|215|1000|1.75|0"_s;
    QTest::newRow("same color") << u"ACME|pla+|pink|00ff00|0|0|0"_s << u"Acme|PLA|PLA+|Pink|00FF00|200|215|1000|1.75|0"_s;
    QTest::newRow("material in its name") << u"Acme|PLA+|Red|FF0000|0|0|0"_s << u"Acme|PLA|PLA+|PLA+ Red|FF0000|200|215|1000|1.75|0"_s;
    QTest::newRow("other shade") << u"Acme|PLA+|Pink|FF00FF|0|0|0"_s << u"Acme|PLA|PLA+|Pink|FF00FF|200|215|1000|1.75|-1"_s;
    QTest::newRow("values of the server") << u"Acme|PLA+|Pink|00FF00|222|750.4|2.85"_s
                                          << u"Acme|PLA|PLA+|Pink|00FF00|222|222|750|2.85|0"_s;
    QTest::newRow("not listed") << u"Own|PETG|Blue|0000FF|240|1000|1.75"_s << u"Own|PETG||Blue|0000FF|240|240|1000|1.75|-1"_s;
    QTest::newRow("type temperature") << u"Own|PETG|Blue|0000FF|0|0|0"_s << u"Own|PETG||Blue|0000FF|?|?||" "|-1"_s;
    QTest::newRow("alpha") << u"Own|PETG|Blue|0000FF80|240|0|0"_s << u"Own|PETG||Blue|0000FF|240|240|||-1"_s;
    QTest::newRow("several colors") << u"Own|PETG|Silk|FF0000,00FF00|240|0|0"_s << u"Own|PETG||Silk|FF0000|240|240|||-1"_s;
    QTest::newRow("bad color") << u"Own|PETG|Blue|12345|240|0|0"_s << u"Own|PETG||Blue||240|240|||-1"_s;
    QTest::newRow("no maker") << u"|PETG|Blue|0000FF|240|0|0"_s << u"|PETG||Blue|0000FF|240|240|||-1"_s;
    QTest::newRow("no material") << u"Own||Blue|0000FF|240|0|0"_s << u"Own|||Blue|0000FF|240|240|||-1"_s;
    QTest::newRow("blend") << u"Own|PC+ABS|Blue|0000FF|240|0|0"_s << u"Own||PC+ABS|Blue|0000FF|240|240|||-1"_s;
    QTest::newRow("too hot") << u"Own|PETG|Blue|0000FF|501|1e9|1000"_s << u"Own|PETG||Blue|0000FF|?|?|||-1"_s;
    QTest::newRow("too small") << u"Own|PETG|Blue|0000FF|240|0.4|0.004"_s << u"Own|PETG||Blue|0000FF|240|240|||-1"_s;
    QTest::newRow("spelled apart") << u"Ac-Me|PLA +|pink|00FF00|0|0|0"_s << u"Acme|PLA|PLA+|Pink|00FF00|200|215|1000|1.75|0"_s;
    QTest::newRow("no name, only one of its color") << u"Acme|PLA+||00FF00|0|0|0"_s << u"Acme|PLA|PLA+|Pink|00FF00|200|215|1000|1.75|0"_s;
    QTest::newRow("spaces") << u" Own | PETG | Blue |0000FF|240|0|0"_s << u"Own|PETG||Blue|0000FF|240|240|||-1"_s;
}

void TestDevice::pickSpool()
{
    QFETCH(QString, spool);
    QFETCH(QString, form);
    namespace fil = osd::filaments;
    const fil::Maker makers[] = {{"Acme", 0, 1}};
    const fil::Material materials[] = {{"PLA+", 0, 2}};
    const fil::Color colors[] = {{"Pink", 0x00FF00, 0, 6}, {"PLA+ Red", 0xFF0000, 0, 6}};
    const fil::Values values[] = {{200, 215, {1000}, {175}}};
    const fil::Table t = {makers, materials, colors, values, 1, 1, 2, 1};
    const QStringList in = spool.split(u'|');
    osc::spoolman::Spool s;
    s.vendor = in[0].toStdString();
    s.material = in[1].toStdString();
    s.filament = in[2].toStdString();
    s.colorHex = in[3].toStdString();
    s.values = {in[4].toInt(), in[5].toDouble(), in[6].toDouble()};
    s.fullWeight = s.values.weight;
    s.remainingWeight = 123; // never in the weight

    osd::Filament f;
    f.data.weight = "9";
    f.data.diameter = "9";
    f.data.minTemp = 9;
    f.pickSpool(t, s);
    const osc::openspool::Data &d = f.data;
    int lo = 0, hi = 0;
    osc::openspool::defaultTemperatures(d.type, &lo, &hi);
    const bool typical = form.contains(u"|?|?|"_s);
    const auto degrees = [typical](int value, int usual) { return typical && value == usual ? u"?"_s : QString::number(value); };
    const QStringList got = {QString::fromStdString(d.brand), QString::fromStdString(d.type), QString::fromStdString(d.material),
                             QString::fromStdString(d.colorName), QString::fromStdString(d.colorHex), degrees(d.minTemp, lo),
                             degrees(d.maxTemp, hi), QString::fromStdString(d.weight), QString::fromStdString(d.diameter),
                             QString::number(f.listed ? 0 : -1)};
    QCOMPARE(got.join(u'|'), form);
    QCOMPARE(f.typicalTemps, typical);
    // The numbers of the product, whatever the shade
    QCOMPARE(int(f.values.weights[0]), form.startsWith(u"Acme|PLA|PLA+|"_s) ? 1000 : 0);
}

// A used spool with its own values
void TestDevice::pickUsedSpool()
{
    const osc::opt::Spec &spec = osd::openprinttag::shipped();
    osc::spoolman::Spool s;
    s.vendor = "Own";
    s.material = "PETG";
    s.filament = "Blue";
    s.colorHex = "0000FF";
    s.values = {240, 1000, 1.75, 70, 1.27, 187.5};
    s.fullWeight = 750;
    s.remainingWeight = 215.4;
    osd::Filament f;
    const auto used = [&](const osd::Filament &filament) {
        const osc::opt::Request r = osd::openPrintTagRequest(filament, osc::TagProtection::None);
        if (!osc::opt::inputErrors(spec, r).empty())
            return -1.0;
        const osc::opt::Value v = osc::opt::valueAt(r.aux, "consumed_weight");
        return v.isNumber() ? v.toDouble() : 0.0;
    };
    f.pickSpool(osd::filaments::shipped(), s);
    QCOMPARE(f.data.weight, "750");
    QCOMPARE(used(f), 535.0);
    QCOMPARE(f.left().value_or(-1), 215);
    const osc::opt::Request r = osd::openPrintTagRequest(f, osc::TagProtection::None);
    const auto number = [&r](const char *field) { return osc::opt::valueAt(r.main, field).toDouble(); };
    QCOMPARE(number("nominal_netto_full_weight"), 750.0);
    QCOMPARE(number("min_bed_temperature"), 70.0);
    QCOMPARE(number("max_bed_temperature"), 70.0);
    QCOMPARE(number("density"), 1.27);
    QCOMPARE(number("empty_container_weight"), 187.5);
    QCOMPARE(osd::tigerTagData(f, {}).measure, 750u);
    QCOMPARE(osd::tigerTagData(f, {}).available, 215u);
    // Another full weight: the rest stays
    f.data.weight = "1000";
    QCOMPARE(used(f), 785.0);
    for (const char *weight : {"215", "100", ""}) {
        f.data.weight = weight;
        QCOMPARE(used(f), 0.0);
    }
    QCOMPARE(osd::tigerTagData(f, {}).available, 0u);
    // Weight by hand: full, its reel unknown
    const auto reel = [&f] {
        const osc::opt::Request request = osd::openPrintTagRequest(f, osc::TagProtection::None);
        return osc::opt::valueAt(request.main, "empty_container_weight").toDouble();
    };
    f.pickSpool(osd::filaments::shipped(), s);
    f.pickWeight("750");
    QCOMPARE(used(f), 0.0);
    QCOMPARE(reel(), 187.5);
    f.pickWeight("3000");
    QCOMPARE(reel(), 0.0);
    // Form and tag round alike
    s.fullWeight = 1000;
    for (const auto &[left, shown] : std::initializer_list<std::pair<double, int>>{
             {215.5, 216}, {215.4, 215}, {999.7, -1}, {999.4, 999}, {0.4, 0}, {1e300, -1}}) {
        s.remainingWeight = left;
        f.pickSpool(osd::filaments::shipped(), s);
        QCOMPARE(f.left().value_or(-1), shown);
        QCOMPARE(used(f), shown < 0 ? 0.0 : 1000.0 - shown);
        QCOMPARE(osd::tigerTagData(f, {}).available, shown < 0 ? 1000u : std::max(shown, 1)); // 0: full
    }
    s.fullWeight = 1000.5;
    s.remainingWeight = 1000.5;
    f.pickSpool(osd::filaments::shipped(), s);
    QCOMPARE(f.data.weight, "1001");
    QVERIFY(!f.left());
    s.fullWeight = 750;
    // Another type: no values of the old
    const auto bed = [&f] {
        const osc::opt::Request request = osd::openPrintTagRequest(f, osc::TagProtection::None);
        return QList<bool>{request.main.count("min_bed_temperature") > 0, request.main.count("density") > 0};
    };
    f.pickSpool(osd::filaments::shipped(), s);
    f.pickMaterialType("PETG");
    QCOMPARE(bed(), QList<bool>({true, true}));
    f.pickMaterialType("PLA");
    QCOMPARE(bed(), QList<bool>({false, false}));
    f.pickSpool(osd::filaments::shipped(), s);
    f.pickType("ABS");
    QCOMPARE(bed(), QList<bool>({false, false}));
    // A refill has no reel
    s.values.emptySpool = 0;
    f.pickSpool(osd::filaments::shipped(), s);
    QCOMPARE(reel(), 0.0);
    // Empty, full, unknown, wrong
    for (const auto &[left, expected] : std::initializer_list<std::pair<std::optional<double>, double>>{
             {0.0, 750.0}, {750.0, 0.0}, {749.8, 0.0}, {800.0, 0.0}, {std::nullopt, 0.0}, {-5.0, 0.0}}) {
        s.remainingWeight = left;
        f.pickSpool(osd::filaments::shipped(), s);
        QCOMPARE(used(f), expected);
    }
    // Another filament is another spool
    s.remainingWeight = 215;
    f.pickSpool(osd::filaments::shipped(), s);
    f.pickOwn("Own", "PETG", "00FF00", "Green");
    QCOMPARE(used(f), 0.0);
    QVERIFY(!osd::openPrintTagRequest(f, osc::TagProtection::None).main.count("empty_container_weight"));
    f.pickSpool(osd::filaments::shipped(), s);
    f.pickColor(osd::filaments::shipped(), 0, osd::filaments::materials(osd::filaments::shipped(), 0).first,
                osd::filaments::colors(osd::filaments::shipped(), osd::filaments::materials(osd::filaments::shipped(), 0).first).first);
    QVERIFY(!f.remaining && !f.emptySpool);
    // Values out of range are left out
    s.values = {240, 1000, 1.75, 5000, 99, 0};
    f.pickSpool(osd::filaments::shipped(), s);
    QCOMPARE(int(f.values.maxBed), 0);
    QCOMPARE(int(f.values.density), 0);
}

// brand|material|detail|name|color|min|max|weight|diameter of the tag
void TestDevice::pickTag_data()
{
    QTest::addColumn<QString>("tag");
    // brand|type|material|name|hex|min|max|weight|diameter|listed|bed|density
    QTest::addColumn<QString>("form");
    QTest::newRow("one product") << u"Acme Lab|PLA|PLA Basic||000000FF|190|230|750|1.75"_s
                                 << u"Acme Lab|PLA|PLA|Black|000000|190|230|750|1.75|1|45-60|12400"_s;
    QTest::newRow("its finish") << u"acme-lab|PLA|PLA Matte||888888|0|0||"_s
                                << u"Acme Lab|PLA|PLA|Matte Ash|888888|?|?||1.75|1|0-0|13000"_s;
    QTest::newRow("two products") << u"Acme Lab|PLA|PLA Basic||FFFFFFFF|190|230|1000|1.75"_s
                                  << u"Acme Lab|PLA|PLA Basic||FFFFFF|190|230|1000|1.75|0|0-0|0"_s;
    QTest::newRow("no product") << u"Acme Lab|PLA|PLA Matte||123456FF|190|230|1000|1.75"_s
                                << u"Acme Lab|PLA|PLA Matte||123456|190|230|1000|1.75|0|0-0|0"_s;
    QTest::newRow("only another finish") << u"Acme Lab|PLA|PLA Basic||888888FF|190|230|1000|1.75"_s
                                         << u"Acme Lab|PLA|PLA Basic||888888|190|230|1000|1.75|0|0-0|0"_s;
    QTest::newRow("transparent") << u"Acme Lab|PETG|PETG Clear||00000000|230|260|1000|1.75"_s
                                 << u"Acme Lab|PETG|PETG Clear|||230|260|1000|1.75|0|0-0|0"_s;
    QTest::newRow("by its name") << u"Acme Lab|PETG||blue|0000FF|0|0||"_s
                                 << u"Acme Lab|PETG|PETG|PETG Blue|0000FF|230|250|1000|1.75|1|70-80|12700"_s;
    QTest::newRow("other shade") << u"Acme Lab|PETG||Blue|0000AA|0|0||"_s
                                 << u"Acme Lab|PETG|PETG|PETG Blue|0000AA|230|250|1000|1.75|0|70-80|12700"_s;
    QTest::newRow("other weight") << u"Acme Lab|PETG||Blue|0000FF|0|0|3000|2.85"_s
                                  << u"Acme Lab|PETG|PETG|PETG Blue|0000FF|230|250|3000|2.85|1|70-80|12700"_s;
    QTest::newRow("type by the material") << u"Acme Lab|TPU-AMS|TPU for AMS||000000FF|0|230||"_s
                                          << u"Acme Lab|TPU-AMS|TPU for AMS||000000|230|230|||0|0-0|0"_s;
    QTest::newRow("no brand") << u"|PLA||Black|000000|0|0||"_s << u"|PLA||Black|000000|?|?|||0|0-0|0"_s;
    QTest::newRow("only a color") << u"||||FF0000|0|0||"_s << u"||||FF0000|?|?|||0|0-0|0"_s;
    QTest::newRow("weight without a use") << u"Own|PLA||Black|000000|190|600|heavy|thin"_s
                                          << u"Own|PLA||Black|000000|190|600|heavy|thin|0|0-0|0"_s;
}

void TestDevice::pickTag()
{
    QFETCH(const QString, tag);
    QFETCH(const QString, form);
    namespace fil = osd::filaments;
    const fil::Maker makers[] = {{"Other", 0, 0}, {"Acme Lab", 0, 2}};
    const fil::Material materials[] = {{"PLA", 0, 5}, {"PETG", 5, 1}};
    const fil::Color colors[] = {{"Black", 0x000000, 0, 6}, {"Matte Charcoal", 0x000000, 1, 6}, {"Matte Ash", 0x888888, 1, 6},
                                 {"White", 0xFFFFFF, 0, 6}, {"Clear", 0xFFFFFF, 0, 6},          {"PETG Blue", 0x0000FF, 2, 6}};
    const fil::Values values[] = {{200, 215, {1000}, {175}, 45, 60, 12400, {2000}},
                                  {0, 0, {250, 1000}, {175}, 0, 0, 13000, {0, 2192}},
                                  {230, 250, {1000}, {175}, 70, 80, 12700, {}}};
    const fil::Table t = {makers, materials, colors, values, 2, 2, 6, 3};
    const QStringList in = tag.split(u'|');
    osc::filamenttag::TagValues v;
    v.brand = in[0].toStdString();
    v.material = in[1].toStdString();
    v.detail = in[2].toStdString();
    v.color = in[3].toStdString();
    v.hex = in[4].toStdString();
    v.nozzleMin = in[5].toInt();
    v.nozzleMax = in[6].toInt();
    v.weight = in[7].toStdString();
    v.diameter = in[8].toStdString();
    // Left over from a used spool
    osd::Filament f;
    f.spoolId = 7;
    f.remaining = 100;
    f.emptySpool = 200;
    f.tigerMaterial = 38219;
    f.data.weight = f.data.diameter = "9";
    f.pickTag(t, v);
    const osc::openspool::Data &d = f.data;
    int lo = 0, hi = 0;
    osc::openspool::defaultTemperatures(d.type, &lo, &hi);
    const bool typical = form.contains(u"|?|?|"_s);
    const auto degrees = [typical](int value, int usual) { return typical && value == usual ? u"?"_s : QString::number(value); };
    const QStringList got = {QString::fromStdString(d.brand), QString::fromStdString(d.type), QString::fromStdString(d.material),
                             QString::fromStdString(d.colorName), QString::fromStdString(d.colorHex), degrees(d.minTemp, lo),
                             degrees(d.maxTemp, hi), QString::fromStdString(d.weight), QString::fromStdString(d.diameter),
                             QString::number(int(f.listed)), u"%1-%2"_s.arg(f.values.minBed).arg(f.values.maxBed),
                             QString::number(f.values.density)};
    QCOMPARE(got.join(u'|'), form);
    QCOMPARE(f.typicalTemps, typical);
    QCOMPARE(f.spoolId, 0);
    QVERIFY(!f.remaining && !f.emptySpool);
    QCOMPARE(int(f.tigerMaterial), 0);
}

// All a tag can tell, for each format
void TestDevice::pickTagOwnValues()
{
    osc::filamenttag::TagValues v;
    v.brand = "Bambu Lab";
    v.material = "PLA";
    v.detail = "PLA Basic";
    v.hex = "000000FF";
    v.nozzleMin = 195;
    v.nozzleMax = 225;
    v.bedMin = 41;
    v.bedMax = 42;
    v.density = 1.3;
    v.diameter = "1.75";
    v.weight = "750.4";
    v.remaining = 215.4;
    v.emptySpool = 187.5;
    osd::Filament f;
    f.pickTag(osd::filaments::shipped(), v);
    QVERIFY(f.listed); // Bambu Lab's black
    QCOMPARE(f.data.colorName, "Black");
    QCOMPARE(f.data.material, "PLA");
    const osc::opt::Request r = osd::openPrintTagRequest(f, osc::TagProtection::None);
    QVERIFY(osc::opt::inputErrors(osd::openprinttag::shipped(), r).empty());
    const auto number = [&r](const char *field) { return osc::opt::valueAt(r.main, field).toDouble(); };
    QCOMPARE(osc::opt::textAt(r.main, "material_type"), "PLA");
    QCOMPARE(osc::opt::textAt(r.main, "primary_color"), "#000000");
    QCOMPARE(number("min_print_temperature"), 195.0);
    QCOMPARE(number("max_print_temperature"), 225.0);
    QCOMPARE(number("min_bed_temperature"), 41.0);
    QCOMPARE(number("max_bed_temperature"), 42.0);
    QCOMPARE(number("density"), 1.3);
    QCOMPARE(number("nominal_netto_full_weight"), 750.0);
    QCOMPARE(number("empty_container_weight"), 187.5);
    QCOMPARE(osc::opt::valueAt(r.aux, "consumed_weight").toDouble(), 535.0);
    QVERIFY(osc::openspool::validate(f.data).empty());
    osc::tigerdb::Tables names;
    QVERIFY(osc::tigerdb::parseTables(osd::tigertag::shippedNames(), &names));
    const osc::tiger::Data d = osd::tigerTagData(f, names);
    QCOMPARE(names.brand(d.brand)->name, "Bambu Lab");
    QCOMPARE(names.material(d.material)->name, "PLA");
    QCOMPARE(int(d.bedMin), 41);
    QCOMPARE(int(d.bedMax), 42);
    QCOMPARE(d.measure, 750u);
    QCOMPARE(d.available, 215u);
    // More than the list can hold: left out
    v.density = 7;
    v.brand = "Own";
    f.pickTag(osd::filaments::shipped(), v);
    QCOMPARE(int(f.values.density), 0);
    // Another filament afterwards
    f.pickOwn("Me", "PLA", "FF0000", {});
    QVERIFY(!f.remaining && !f.emptySpool);
}

void TestDevice::pickOwn()
{
    osd::Filament f;
    f.data.weight = "750";
    f.pickOwn("Own", "PLA-CF", "#12ab34", {});
    QVERIFY(!f.listed && f.ownCode);
    QCOMPARE(f.data.type, "PLA-CF");
    QVERIFY(f.data.material.empty()); // the type says it
    QCOMPARE(f.product(), "PLA-CF");
    QCOMPARE(f.data.colorHex, "12AB34");
    QVERIFY(f.data.colorName.empty());
    QVERIFY(f.data.weight.empty());
    QVERIFY(f.data.minTemp > 0);
    QVERIFY(osc::openspool::validate(f.data).empty());
    // Same product, next color
    f.data.weight = "750";
    f.pickOwn("Own", "PLA-CF", "000000", "Black");
    QCOMPARE(f.data.weight, "750");
    QCOMPARE(f.data.colorName, "Black");
    f.pickOwn("Own", "PLA-CF", "00000", "Black");
    QVERIFY(f.data.colorHex.empty());
    // Correcting the type replaces the old one
    f.pickType("PETG");
    QCOMPARE(f.product(), "PETG");
    QVERIFY(osc::openspool::typeHint(f.data.type, f.data.material).isEmpty());
    // A material with its own name stays
    f.pickOwn("Own", "PLA Silk", "000000", {});
    QCOMPARE(f.data.type, "PLA");
    f.pickType("PETG");
    QCOMPARE(f.data.material, "PLA Silk");
    QVERIFY(!osc::openspool::typeHint(f.data.type, f.data.material).isEmpty());
}

void TestDevice::sizeAndHint()
{
    QCOMPARE(osd::diameterText(175), "1.75");
    QCOMPARE(osd::diameterText(285), "2.85");
    QCOMPARE(osd::diameterText(300), "3");
    QCOMPARE(osd::diameterText(205), "2.05");
    QCOMPARE(osd::diameterText(250), "2.5");
    osc::openspool::Data d = openSpoolData();
    QVERIFY(osc::openspool::typeHint(d.type, d.material).isEmpty());
    d.type = "PETG";
    QVERIFY(!osc::openspool::typeHint(d.type, d.material).isEmpty());
    d.type.clear();
    QVERIFY(osc::openspool::typeHint(d.type, d.material).isEmpty());
    d.type = "PLA";
}

void TestDevice::bambuRead()
{
    Device d;
    FakeCard card;
    d.dumps = card.dumps();
    FakeClassic a = bambuTag(), b = bambuTag("5A2B3C4D");
    const auto read = [&] { return osd::bambuReadMode(corebridge::hmacSha256, d.dumps); };
    d.session.begin(read(), d.now);
    QVERIFY(!d.session.view().writes);
    d.run(2000);
    QCOMPARE(d.session.view().state, State::Wait);
    d.place(&a);
    QVERIFY(d.until(State::Check));
    QVERIFY(d.until([&] { return ended(d); }));
    QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
    QCOMPARE(d.session.view().message.render(), "Saved under \"Own scans\".");
    QCOMPARE(d.session.view().subject.text, "PLA Basic");
    QCOMPARE(d.session.view().subject.colorHex, "112233FF");
    QVERIFY(d.session.view().repeats);
    QCOMPARE(card.files.size(), size_t(1));

    // The next tag; the same one never twice
    d.session.retry(d.now);
    d.run(3000);
    QCOMPARE(d.session.view().state, State::Wait);
    QVERIFY(d.session.view().otherTag);
    QVERIFY(d.session.view().subject.text.empty());
    d.place(&b);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(card.files.size(), size_t(2));
    QCOMPARE(writes(d), 0);
    QCOMPARE(d.claims, d.releases);

    // Same file as the app, keys derived
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    BambuDumpStore app(dir.filePath(u"collection"_s), dir.filePath(u"scans"_s));
    for (const FakeClassic *tag : {&a, &b}) {
        BambuDump dump;
        dump.uid = tag->uid;
        dump.data = tag->memory;
        for (int s = 0; s < 16; ++s) // key B never reads back
            dump.data.replace(mfc::trailerBlock(s) * 16 + 10, 6, QByteArray(6, '\0'));
        dump.addDerivedKeys();
        QString path;
        QVERIFY(app.saveScan(dump, &path));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(corebridge::toQByteArray(card.files[FakeCard::scan(tag->uid.toStdString())]), file.readAll());
    }
    // Copied from the card, the app finds them
    QTemporaryDir copy;
    for (const auto &[path, content] : card.files) {
        QFile file(copy.filePath(QString::fromStdString(path).section(u'/', -1)));
        QVERIFY(file.open(QIODevice::WriteOnly) && file.write(corebridge::toQByteArray(content)) > 0);
    }
    BambuDumpStore other(dir.filePath(u"collection"_s), copy.path());
    other.load();
    QCOMPARE(other.uids(u"PLA"_s, u"PLA Basic / #112233FF"_s), QStringList({u"3A1C6DAE"_s, u"5A2B3C4D"_s}));
}

void TestDevice::bambuReadStored_data()
{
    QTest::addColumn<QByteArray>("file");
    QTest::addColumn<bool>("collection");
    QTest::addColumn<int>("state");
    const QByteArray full = appDump(bambuTag());
    QByteArray other = full;
    other.replace("504C41204261736963", "504C41204D61747465"); // PLA Matte
    QVERIFY(other != full);
    QTest::newRow("scan with key B") << full << false << int(State::Done);
    QTest::newRow("collection") << full << true << int(State::Done);
    QTest::newRow("spaced, other order")
        << QJsonDocument::fromJson(full).toJson(QJsonDocument::Indented) << false << int(State::Done);
    QTest::newRow("other content") << other << false << int(State::Refused);
    QTest::newRow("other content in the collection") << other << true << int(State::Refused);
}

void TestDevice::bambuReadStored()
{
    QFETCH(const QByteArray, file);
    QFETCH(const bool, collection);
    QFETCH(const int, state);
    Device d;
    FakeCard card;
    d.dumps = card.dumps();
    if (collection)
        putDumps(&card.files, {parseDump(corebridge::toBytes(file))});
    else
        card.files[FakeCard::scan("3A1C6DAE")] = corebridge::toBytes(file);
    const auto before = card.files;
    FakeClassic a = bambuTag();
    d.place(&a);
    d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(int(d.session.view().state), state);
    if (d.session.view().state == State::Done)
        QVERIFY(d.session.view().message.render().find("already saved") != std::string::npos);
    else
        QVERIFY(d.session.view().reasons.front().render().find("differs") != std::string::npos);
    QVERIFY(d.session.view().resetUid.empty()); // resetting is no help here
    QVERIFY(card.files == before);
    QCOMPARE(card.writes, 0);
    QCOMPARE(writes(d), 0);
}

// Such a file counts as none
void TestDevice::bambuReadReplacesInvalid_data()
{
    QTest::addColumn<QByteArray>("file");
    const QByteArray full = appDump(bambuTag());
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("half") << full.left(full.size() / 2);
    QTest::newRow("no JSON") << QByteArray("x");
    QJsonObject o = QJsonDocument::fromJson(full).object();
    QJsonArray blocks = o.value(u"blocks"_s).toArray();
    blocks.append(blocks.first());
    o.insert(u"blocks"_s, blocks);
    QTest::newRow("65 blocks") << QJsonDocument(o).toJson(QJsonDocument::Compact);
    blocks.removeLast();
    blocks[5] = 7;
    o.insert(u"blocks"_s, blocks);
    QTest::newRow("number as block") << QJsonDocument(o).toJson(QJsonDocument::Compact);
}

void TestDevice::bambuReadReplacesInvalid()
{
    QFETCH(const QByteArray, file);
    Device d;
    FakeCard card;
    d.dumps = card.dumps();
    card.files[FakeCard::scan("3A1C6DAE")] = corebridge::toBytes(file);
    FakeClassic a = bambuTag();
    d.place(&a);
    d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(card.writes, 1);
    osc::bambu::Dump dump;
    QCOMPARE(d.dumps->find("3A1C6DAE", &dump), osd::Dumps::Found::Dump);
}

void TestDevice::bambuReadKeepsFiles_data()
{
    QTest::addColumn<QByteArray>("file");
    QTest::addColumn<int>("readFaults");
    QTest::addColumn<int>("state");
    const QByteArray full = appDump(bambuTag());
    QTest::newRow("not readable now") << full << 2 << int(State::Failed);
    QTest::newRow("broken, not readable now") << full.left(100) << 2 << int(State::Failed);
    QTest::newRow("other UID") << QByteArray(full).replace("\"uid\":\"3A1C6DAE\"", "\"uid\":\"3A1C6DAF\"") << 0
                               << int(State::Failed);
    QTest::newRow("UID in small letters")
        << QByteArray(full).replace("\"uid\":\"3A1C6DAE\"", "\"uid\":\"3a1c6dae\"") << 0 << int(State::Done);
}

void TestDevice::bambuReadKeepsFiles()
{
    QFETCH(const QByteArray, file);
    QFETCH(const int, readFaults);
    QFETCH(const int, state);
    Device d;
    FakeCard card;
    d.dumps = card.dumps();
    const std::string path = FakeCard::scan("3A1C6DAE");
    card.files[path] = corebridge::toBytes(file);
    FakeClassic a = bambuTag();
    d.place(&a);
    d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
    QVERIFY(d.until(State::Check));
    card.readFaults = readFaults; // both folders
    QVERIFY(d.until([&] { return ended(d); }));
    QVERIFY(card.readFaults <= 0);
    QCOMPARE(int(d.session.view().state), state);
    if (d.session.view().state == State::Failed) {
        QCOMPARE(d.session.view().code, "save_failed");
        QVERIFY(d.session.view().message.render().find("It stays") != std::string::npos);
    }
    QCOMPARE(card.writes, 0);
    QCOMPARE(corebridge::toQByteArray(card.files[path]), file);
}

// A file nobody saw is never replaced
void TestDevice::dumpNeverReplacesUnseen()
{
    FakeCard card;
    const std::shared_ptr<const osd::Dumps> dumps = card.dumps();
    osc::bambu::Dump dump = parseDump(corebridge::toBytes(appDump(bambuTag())));
    const std::string path = FakeCard::scan(dump.uid);
    card.files[path] = "x";
    QCOMPARE(dumps->save(dump, false), osd::Storage::Written::Failed);
    QCOMPARE(card.files[path], "x");
    osc::bambu::Dump found;
    QCOMPARE(dumps->find(dump.uid, &found), osd::Dumps::Found::Broken);
    QCOMPARE(dumps->save(dump, true), osd::Storage::Written::Ok);
    QCOMPARE(dumps->find(dump.uid, &found), osd::Dumps::Found::Dump);
    card.state = osd::Storage::State::NoCard;
    QCOMPARE(dumps->find(dump.uid, &found), osd::Dumps::Found::Kept);
    card.state = osd::Storage::State::Ready;
    // A broken collection stops nothing
    card.files.clear();
    putDumps(&card.files, {dump, parseDump(corebridge::toBytes(appDump(bambuTag("5A2B3C4D"))))});
    const auto good = card.files;
    const std::string index = osd::dataPath(osc::originals::indexName(Bambu)), data = osd::dataPath(osc::originals::dataName(Bambu));
    for (const std::string &file : {index, data}) {
        for (const osc::Bytes &bad : {osc::Bytes("x"), osc::Bytes(), good.at(file).substr(0, 60)}) {
            card.files = good;
            card.files[file] = bad;
            QCOMPARE(dumps->find(dump.uid, &found), osd::Dumps::Found::None);
        }
        QVERIFY(file == data || osd::dataState(card.storage(), Bambu).date.empty());
    }
    card.files = good;
    QCOMPARE(osd::dataState(card.storage(), Bambu).date, "2026-01-02T03:04:05Z");
    QCOMPARE(dumps->find("5a2b3c4d", &found), osd::Dumps::Found::Dump);
    QCOMPARE(found.uid, "5A2B3C4D");
    QCOMPARE(dumps->find("5A2B3C4E", &found), osd::Dumps::Found::None);
    // Power lost while it was replaced
    card.files[index + ".old"] = card.files[index];
    card.files.erase(index);
    QCOMPARE(dumps->find(dump.uid, &found), osd::Dumps::Found::Dump);
    QVERIFY(card.files == good);
}

void TestDevice::bambuReadCardFaults()
{
    using Card = osd::Storage::State;
    using Written = osd::Storage::Written;
    FakeClassic a = bambuTag();
    const auto text = [](const Device &d) { return QString::fromStdString(d.session.view().message.render()); };
    for (const Card state : {Card::NoCard, Card::NoFileSystem}) {
        Device d;
        FakeCard card;
        d.dumps = card.dumps();
        d.place(&a);
        QVERIFY(d.until(Tag::Present)); // needs no card
        QCOMPARE(d.session.view().card.content, Content::Bambu);
        card.state = state;
        const qsizetype sent = d.commands.size();
        d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
        QCOMPARE(d.session.view().state, State::Failed); // before any command
        QVERIFY2(text(d).contains(u"FAT32"_s) && text(d).contains(u"exFAT"_s) == (state == Card::NoFileSystem),
                 qPrintable(text(d)));
        QCOMPARE(d.commands.size(), sent);
        QCOMPARE(d.claims, d.releases);
        // Inserted meanwhile
        card.state = Card::Ready;
        d.session.retry(d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        QCOMPARE(card.files.size(), size_t(1));
    }
    for (const Written fault : {Written::Full, Written::Failed}) {
        Device d;
        FakeCard card;
        d.dumps = card.dumps();
        d.place(&a);
        card.fault = fault;
        d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Failed);
        QCOMPARE(d.session.view().code, "save_failed");
        QVERIFY(text(d).contains(fault == Written::Full ? u"full"_s : u"could not be saved"_s));
        QVERIFY(card.files.empty());
        card.fault = Written::Ok;
        d.session.retry(d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        QCOMPARE(d.claims, d.releases);
    }
    // Pulled out while the tag is read
    Device d;
    FakeCard card;
    d.dumps = card.dumps();
    d.place(&a);
    d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
    QVERIFY(d.until(State::Check));
    card.state = Card::NoCard;
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(d.session.view().code, "save_failed");
    QVERIFY2(text(d).contains(u"No microSD card"_s), qPrintable(text(d)));
    QVERIFY(card.files.empty());
}

void TestDevice::bambuReadOtherTags()
{
    FakeNtag ntag(u"NTAG215"_s);
    FakeClassic empty(64), large(256), openSpool(64), foreign = bambuTag();
    writeOpenSpool(&openSpool);
    foreign.setTrailer(7, mfc::transportKey(), QByteArray::fromHex("FF0780"), 0x69, mfc::transportKey());
    const std::shared_ptr<fake::TagV> slix2 = fake::slix2();
    FakeReaderV nfcV({slix2});
    const std::vector<Handler> tags = {
        [&](const QJsonObject &o) { return ntag.handle(o); },      [&](const QJsonObject &o) { return empty.handle(o); },
        [&](const QJsonObject &o) { return large.handle(o); },     [&](const QJsonObject &o) { return openSpool.handle(o); },
        [&](const QJsonObject &o) { return foreign.handle(o); },   [&](const QJsonObject &o) { return nfcV.handle(o); },
    };
    for (const Handler &tag : tags) {
        Device d(Pn5180);
        FakeCard card;
        d.dumps = card.dumps();
        d.tag = tag;
        d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(d.session.view().reasons.size(), size_t(1));
        QVERIFY(d.session.view().reasons.front().render().find("Bambu Lab tags") != std::string::npos);
        QVERIFY(d.session.view().resetUid.empty());
        QVERIFY(d.session.view().subject.text.empty());
        QCOMPARE(writes(d), 0);
        QCOMPARE(slix2->writes, 0);
        // Another tag after that
        FakeClassic a = bambuTag("5A2B3C4D");
        d.session.retry(d.now);
        QVERIFY(d.until(State::Wait));
        d.place(&a);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        QCOMPARE(card.files.size(), size_t(1));
        QCOMPARE(d.claims, d.releases);
    }
}

void TestDevice::bambuReadErrors()
{
    FakeClassic a = bambuTag();
    FakeCard card;
    const auto begin = [&](Device &d) {
        d.dumps = card.dumps();
        d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
    };
    const auto isRead = [](const QJsonObject &o, int block, int count) {
        return o.value(u"cmd"_s) == "mfcread"_L1 && o.value(u"block"_s).toInt() == block
            && o.value(u"count"_s).toInt() == count;
    };
    {
        // Two sectors do not read, their trailers do
        Device d;
        d.tag = [&](const QJsonObject &o) {
            return isRead(o, 12, 4) || isRead(o, 16, 4) ? error("read_failed") : a.handle(o);
        };
        begin(d);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Failed);
        QCOMPARE(d.session.view().code, "read_failed");
        QCOMPARE(d.session.view().message.render(), "Sectors 3\u20134 could not be read; the scan was not saved.");
        d.place(&a);
        d.session.retry(d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        card.files.clear();
    }
    {
        // Lifted half way, then placed again
        Device d;
        int left = 8;
        d.tag = [&](const QJsonObject &o) { return left-- > 0 ? a.handle(o) : error("no_tag"); };
        begin(d);
        QVERIFY(d.until([&] { return left < -3; }));
        d.run(10000);
        QCOMPARE(d.session.view().state, State::Check);
        QVERIFY(card.files.empty());
        d.place(&a);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        card.files.clear();
    }
    {
        // The reader falls silent
        Device d;
        d.place(&a);
        begin(d);
        QVERIFY(d.until(State::Check));
        d.silent = true;
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Failed);
        QVERIFY(d.session.view().message.render().find("written") == std::string::npos);
        QCOMPARE(d.claims, d.releases);
    }
    {
        // Left while it reads
        Device d;
        d.place(&a);
        begin(d);
        QVERIFY(d.until(State::Check));
        d.session.leave(d.now);
        QCOMPARE(d.session.view().state, State::None);
        d.run(3000);
        QCOMPARE(d.claims, d.releases);
    }
    {
        Device d;
        d.pc = true;
        begin(d);
        QCOMPARE(d.session.view().state, State::Failed);
        QCOMPARE(d.session.view().code, "busy");
    }
    QVERIFY(card.files.empty());
}

// Its dump gives the keys B
void TestDevice::dumpOpensClone()
{
    for (const bool stored : {false, true}) {
        Device d;
        FakeCard card;
        d.dumps = card.dumps();
        FakeClassic a = bambuTag();
        a.block0Writable = true;
        if (stored)
            putDumps(&card.files, {parseDump(corebridge::toBytes(appDump(a)))});
        d.place(&a);
        QVERIFY(d.until(Tag::Present));
        QCOMPARE(d.session.view().card.canReset, stored);
        if (!stored)
            continue;
        d.session.begin(osd::resetMode({}, d.passwords), d.now);
        QVERIFY(d.until(State::Ask));
        d.session.answer(true, d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
        for (int s = 0; s < 16; ++s)
            QCOMPARE(a.keyA(s), mfc::transportKey());
        QCOMPARE(card.writes, 0);
    }
}

namespace {

// As real dumps: key B from the UID
osc::bambu::Dump dumpOf(const QByteArray &uid = "11223344")
{
    osc::bambu::Dump dump = parseDump(corebridge::toBytes(appDump(bambuTag(uid))));
    for (int s = 0; s < 16; ++s)
        dump.data.replace(size_t(s * 64 + 58), 6, 6, '\0');
    dump.addDerivedKeys(corebridge::hmacSha256);
    return dump;
}

enum Kind { Cuid, Fuid, Ufuid, Gen4, Plain };

FakeClassic magicTag(int kind)
{
    FakeClassic tag(64);
    tag.block0Writable = kind == Cuid || kind == Fuid;
    tag.gen1a = kind == Ufuid;
    tag.gen4 = kind == Gen4;
    if (kind == Fuid || kind == Ufuid)
        tag.extraMagic << (kind == Fuid ? u"fuid"_s : u"uscuid"_s);
    return tag;
}

// FUID takes block 0 once; UFUID is sealable
Handler handler(FakeClassic *tag, int kind)
{
    return [tag, kind, blank = tag->uid](const QJsonObject &o) {
        const QString data = o.value(u"data"_s).toString();
        if (o.value(u"cmd"_s) == "raw"_L1 && (data == "E100"_L1 || data == "85000000000000000000000000000008"_L1)) {
            tag->gen1a = data == "E100"_L1;
            if (!tag->gen1a)
                tag->extraMagic.clear();
            return QJsonObject{{u"status"_s, u"ok"_s}, {u"data"_s, u"0A"_s}};
        }
        const QJsonObject r = tag->handle(o);
        if (kind == Fuid && tag->uid != blank)
            tag->block0Writable = false;
        return r;
    };
}

std::shared_ptr<osd::Mode> cloneMode(Device *d, const osc::bambu::Dump &dump, bool once = false,
                                     osc::bambu::CloneFlow::OwnDump own = {})
{
    d->until([d] { return d->session.readerInfo().valid; }); // as the start screen
    return osd::bambuCloneMode(dump, corebridge::hmacSha256, [d] { return d->session.readerInfo(); }, d->passwords, once,
                               std::move(own));
}

} // namespace

void TestDevice::cloneMagic_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<QString>("question");
    QTest::addColumn<bool>("caution");
    QTest::newRow("CUID") << int(Cuid) << u"magic-cuid"_s << true;
    QTest::newRow("FUID") << int(Fuid) << u"magic-fuid"_s << false;
    QTest::newRow("UFUID") << int(Ufuid) << u"magic-ufuid"_s << false;
    QTest::newRow("Gen 4") << int(Gen4) << QString() << false;
}

void TestDevice::cloneMagic()
{
    QFETCH(int, kind);
    QFETCH(QString, question);
    QFETCH(bool, caution);
    const osc::bambu::Dump dump = dumpOf();
    FakeClassic tag = magicTag(kind);
    Device d;
    d.tag = handler(&tag, kind);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(d.session.view().fullRaw);
    d.session.begin(cloneMode(&d, dump), d.now);
    QCOMPARE(d.session.view().subject.text, "PLA Basic");
    QCOMPARE(d.session.view().subject.colorHex, "112233FF");
    if (!question.isEmpty()) {
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Ask);
        QCOMPARE(QString::fromStdString(d.session.view().question.id), question);
        QCOMPARE(tag.writes, 0);
        d.session.answer(true, d.now);
    }
    QVERIFY(d.until([&] { return ended(d); }));
    const osd::View &v = d.session.view();
    QVERIFY2(v.state == State::Done, v.message.render().c_str());
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
    // Writing and comparing share one bar
    QVERIFY(d.steps.first() < 10);
    QVERIFY2(d.steps.size() > 25 && d.steps.last() >= 65, qPrintable(QString::number(d.steps.size())));
    // Only what nobody knows yet
    QCOMPARE(v.message.render(), std::string(caution ? "" : "The AMS cannot overwrite this tag."));
    QVERIFY(v.message.render().find("written") == std::string::npos);
    QCOMPARE(!v.caution.isEmpty(), caution);
    QCOMPARE(v.caution.render().find("Do not put this tag into the AMS") != std::string::npos, caution);
    QVERIFY(!v.repeats && v.cloneUid.empty());
    QVERIFY(kind != Ufuid || !tag.gen1a); // sealed
    QCOMPARE(d.claims, d.releases);
    // A warning stays until the user leaves it
    FakeClassic next(64);
    next.uid = u"01020304"_s;
    d.noTag();
    d.run(3000);
    d.place(&next);
    d.run(3000);
    QCOMPARE(v.state, caution ? State::Done : State::None);
    // Nothing of it stays in the next process
    d.session.leave(d.now);
    d.noTag();
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QVERIFY(d.session.view().caution.isEmpty());
}

void TestDevice::cloneQuestions_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<bool>("late");
    QTest::newRow("CUID") << int(Cuid) << false;
    QTest::newRow("FUID") << int(Fuid) << false;
    QTest::newRow("FUID late") << int(Fuid) << true;
    QTest::newRow("UFUID") << int(Ufuid) << false;
    QTest::newRow("UFUID late") << int(Ufuid) << true;
}

// No, or no answer: nothing written
void TestDevice::cloneQuestions()
{
    QFETCH(int, kind);
    QFETCH(bool, late);
    FakeClassic tag = magicTag(kind);
    const QByteArray before = tag.memory;
    Device d;
    d.tag = handler(&tag, kind);
    d.session.begin(cloneMode(&d, dumpOf()), d.now);
    QVERIFY(d.until(State::Ask));
    const osc::Question &q = d.session.view().question;
    const bool permanent = kind != Cuid;
    QVERIFY(q.kind == osc::Question::Kind::Warning);
    QCOMPARE(!q.checkText.isEmpty(), permanent);
    QVERIFY(!q.acceptText.isEmpty()); // no mere "Yes"
    QCOMPARE(q.text.render().find("11223344") != std::string::npos, kind == Fuid);
    if (late)
        d.run(121000);
    else
        d.session.answer(false, d.now);
    QVERIFY(d.session.view().state != State::Ask && d.session.view().state != State::Done);
    d.run(3000);
    QCOMPARE(writes(d), 0);
    QCOMPARE(tag.memory, before);
    QCOMPARE(d.claims, d.releases);
}

// Gen 4 tags may hold data: asks first
void TestDevice::cloneOverwrites()
{
    const osc::bambu::Dump dump = dumpOf();
    FakeClassic tag = bambuTag("5A2B3C4D");
    tag.gen4 = true;
    const QByteArray before = tag.memory;
    Device d;
    d.place(&tag);
    d.session.begin(cloneMode(&d, dump), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Ask);
    QCOMPARE(d.session.view().question.id, "magic-overwrite");
    QVERIFY(d.session.view().question.text.render().find("5A2B3C4D") != std::string::npos);
    d.session.answer(false, d.now);
    d.run(3000);
    QCOMPARE(d.session.view().state, State::None);
    QCOMPARE(tag.memory, before);
    QCOMPARE(d.claims, d.releases);
    d.session.begin(cloneMode(&d, dump), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
}

// Tag with a saved password: emptied, then written
void TestDevice::cloneInUse()
{
    const osc::bambu::Dump dump = dumpOf();
    Device d;
    Saved saved(&d);
    const QByteArray key = corebridge::toQByteArray(saved.digits("Shelf"));
    for (const bool known : {true, false}) {
        FakeClassic tag = magicTag(Cuid);
        tag.setTrailer(0, QByteArray::fromHex("A0A1A2A3A4A5"), QByteArray::fromHex("787788"), 0xC1, key);
        for (int s = 1; s < 16; ++s)
            tag.setTrailer(s, QByteArray::fromHex("D3F7D3F7D3F7"), QByteArray::fromHex("787788"), 0x40, key);
        const QByteArray before = tag.memory;
        saved.passwords.open();
        saved.passwords.clearUid(tag.uid.toStdString());
        if (known)
            saved.passwords.setForUid(tag.uid.toStdString(), "Shelf");
        saved.passwords.close();
        d.place(&tag);
        d.session.begin(cloneMode(&d, dump), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        if (!known) {
            QCOMPARE(d.session.view().state, State::Refused);
            QVERIFY(!d.session.view().reasons.empty());
            QCOMPARE(tag.memory, before);
            QCOMPARE(d.claims, d.releases);
            continue;
        }
        QCOMPARE(d.session.view().state, State::Ask);
        QVERIFY(d.session.view().question.text.render().find(tag.uid.toStdString()) != std::string::npos);
        d.session.answer(true, d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
        QCOMPARE(saved.links("3A1C6DAE"), std::string()); // the tag is another one now
        QCOMPARE(d.claims, d.releases);
        d.session.leave(d.now);
        d.noTag();
        d.run(3000);
    }
}

// Bad dumps never reach the reader
void TestDevice::cloneInvalid()
{
    const osc::bambu::Dump good = dumpOf();
    const auto refuses = [&](const osc::bambu::Dump &dump, const osc::HmacSha256 &hmac) {
        FakeClassic tag = magicTag(Cuid);
        Device d;
        d.place(&tag);
        if (!d.until(Tag::Present))
            return false;
        const qsizetype sent = d.commands.size();
        d.session.begin(osd::bambuCloneMode(dump, hmac, [&d] { return d.session.readerInfo(); }, d.passwords), d.now);
        return d.session.view().state == State::Failed && d.commands.size() == sent && d.claims == d.releases
            && !d.session.view().message.isEmpty() && tag.writes == 0;
    };
    QVERIFY(!refuses(good, corebridge::hmacSha256));
    QVERIFY(refuses(good, {}));
    QVERIFY(refuses({}, corebridge::hmacSha256));
    osc::bambu::Dump bad = good;
    bad.data[63 * 16] = char(bad.data[63 * 16] ^ 1); // last key A
    QVERIFY(refuses(bad, corebridge::hmacSha256));
    bad = good;
    bad.data[4] = char(bad.data[4] ^ 1); // check byte
    QVERIFY(refuses(bad, corebridge::hmacSha256));
    bad = good;
    bad.data[3 * 16 + 6] = char(0xFF); // access bits
    QVERIFY(refuses(bad, corebridge::hmacSha256));
    bad = good;
    bad.uid = "11223345";
    QVERIFY(refuses(bad, corebridge::hmacSha256));
    bad = good;
    bad.data.pop_back();
    QVERIFY(refuses(bad, corebridge::hmacSha256));
    // Missing keys come from the UID
    bad = good;
    bad.data.replace(7 * 16, 6, 6, '\0');
    QVERIFY(!refuses(bad, corebridge::hmacSha256));
}

void TestDevice::cloneRefused_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<bool>("filled");
    QTest::addColumn<bool>("raw");
    QTest::newRow("no magic tag") << int(Plain) << false << true;
    QTest::newRow("CUID with data") << int(Cuid) << true << true;
    QTest::newRow("FUID with data") << int(Fuid) << true << true;
    QTest::newRow("UFUID, reader without raw") << int(Ufuid) << false << false;
}

void TestDevice::cloneRefused()
{
    QFETCH(int, kind);
    QFETCH(bool, filled);
    QFETCH(bool, raw);
    FakeClassic tag = magicTag(kind);
    if (filled)
        tag.setTrailer(1, QByteArray(6, char(0xA0)), QByteArray::fromHex("FF0780"), 0x69, QByteArray(6, char(0xB0)));
    const QByteArray before = tag.memory;
    Device d(raw ? Rc522 : R"({"id":0,"chip":"PN532","rf":["14443a"]})");
    d.tag = handler(&tag, kind);
    d.session.begin(cloneMode(&d, dumpOf()), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QVERIFY(d.session.view().state == State::Refused || d.session.view().state == State::Failed);
    QVERIFY(!d.session.view().message.isEmpty() || !d.session.view().reasons.empty());
    QCOMPARE(d.session.view().fullRaw, raw);
    QCOMPARE(tag.writes, 0);
    QCOMPARE(tag.memory, before);
    QCOMPARE(d.claims, d.releases);
}

// Another tag during the question
void TestDevice::cloneSwapped()
{
    for (const int kind : {Cuid, Fuid, Ufuid}) {
        FakeClassic a = magicTag(kind), b = magicTag(kind);
        b.uid = u"5A2B3C4D"_s;
        b.memory.replace(0, 5, QByteArray::fromHex("5A2B3C4D00"));
        const QByteArray before = b.memory;
        Device d;
        d.tag = handler(&a, kind);
        d.session.begin(cloneMode(&d, dumpOf()), d.now);
        QVERIFY(d.until(State::Ask));
        d.tag = [&b, h = handler(&b, kind)](const QJsonObject &o) {
            // As the reader: checks the UID first
            const QString uid = o.value(u"uid"_s).toString();
            return uid.isEmpty() || uid == b.uid ? h(o) : error("tag_mismatch");
        };
        d.session.answer(true, d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Failed);
        QCOMPARE(d.session.view().code, SP_ERR_TAG_MISMATCH);
        QVERIFY(d.session.view().resetUid.empty());
        QCOMPARE(b.memory, before);
        QCOMPARE(b.writes, 0);
    }
}

void TestDevice::cloneBreaks_data()
{
    QTest::addColumn<int>("sectors");
    QTest::newRow("before the first sector") << 0;
    QTest::newRow("after block 0") << 1;
    QTest::newRow("near the end") << 15;
}

// Half a clone can be reset, then written
void TestDevice::cloneBreaks()
{
    QFETCH(int, sectors);
    const osc::bambu::Dump dump = dumpOf();
    FakeClassic tag = magicTag(Cuid);
    Device d;
    d.place(&tag);
    d.session.begin(cloneMode(&d, dump), d.now);
    QVERIFY(d.until(State::Ask));
    tag.sectorsLeft = sectors;
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Failed);
    QVERIFY(!d.session.view().message.isEmpty());
    QCOMPARE(d.claims, d.releases);
    const bool resettable = !d.session.view().resetUid.empty();
    QCOMPARE(d.session.view().uidMayDiffer, resettable);
    tag.sectorsLeft = -1;
    d.session.leave(d.now);
    if (tag.memory != FakeClassic(64).memory) {
        QVERIFY(resettable);
        // The UID may be old or new
        d.session.begin(osd::resetMode({}, d.passwords), d.now);
        QVERIFY(d.until(State::Ask));
        d.session.answer(true, d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        d.session.leave(d.now);
    }
    d.session.begin(cloneMode(&d, dump), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Ask);
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
}

// "Try again" after a stopped clone
void TestDevice::cloneAgain_data()
{
    QTest::addColumn<bool>("once"); // from the collection
    // 0: no tag, 1: after block 0
    // 2: at block 0, 3: while sealing
    // 5: while emptying
    QTest::addColumn<int>("stop");
    QTest::addColumn<bool>("other"); // another tag lies there now
    QTest::addColumn<int>("state");
    QTest::newRow("same tag, new UID") << true << 1 << false << int(State::Ask);
    QTest::newRow("same tag, old UID") << true << 2 << false << int(State::Ask);
    QTest::newRow("other tag") << true << 1 << true << int(State::Refused);
    QTest::newRow("other tag, block 0 unclear") << true << 2 << true << int(State::Refused);
    QTest::newRow("other tag, seal unclear") << true << 3 << true << int(State::Refused);
    QTest::newRow("other tag, own dump") << false << 1 << true << int(State::Ask);
    QTest::newRow("other tag, nothing written") << true << 0 << true << int(State::Ask);
    QTest::newRow("other tag, stopped while emptying") << true << 5 << true << int(State::Ask);
}

void TestDevice::cloneAgain()
{
    QFETCH(bool, once);
    QFETCH(int, stop);
    QFETCH(bool, other);
    QFETCH(int, state);
    const int kind = stop == 3 ? Ufuid : Cuid;
    FakeClassic a = magicTag(kind), b = magicTag(Cuid);
    b.uid = u"5A2B3C4D"_s;
    b.memory.replace(0, 5, QByteArray::fromHex("5A2B3C4D00"));
    if (stop == 5)
        a.setTrailer(9, mfc::transportKey(), QByteArray::fromHex("7F0788"), 0x40, mfc::transportKey());
    Device d;
    bool asked = false, sealed = false;
    d.tag = [&, h = handler(&a, kind)](const QJsonObject &o) {
        const QString cmd = o.value(u"cmd"_s).toString();
        const bool write = cmd == "mfcwrite"_L1;
        sealed = sealed || o.value(u"data"_s) == "E100"_L1;
        if (asked && (stop == 0 || (stop == 1 && write && o.value(u"block"_s).toInt() != 0)))
            return error("no_tag");
        if (sealed && cmd == "select"_L1)
            return error("no_tag");
        if ((stop == 2 || stop == 5) && write)
            return error("write_failed");
        return h(o);
    };
    d.session.begin(cloneMode(&d, dumpOf(), once), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    asked = d.session.view().state == State::Ask;
    QVERIFY(asked);
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(a.uid == u"11223344"_s, stop == 1 || stop == 3);
    const QByteArray before = b.memory;
    for (int i = 0; i < 2; i++) { // not only the first time
        d.place(other ? &b : &a);
        d.session.retry(d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(int(d.session.view().state), state);
        if (state != int(State::Refused))
            return;
        QCOMPARE(d.session.view().reasons.size(), size_t(1));
        QVERIFY(QString::fromStdString(d.session.view().reasons[0].render()).startsWith(u"The tag of the stopped clone"_s));
        QVERIFY(d.session.view().resetUid.empty()); // would not help
        QCOMPARE(b.memory, before);
        QCOMPARE(b.writes, 0);
        d.noTag();
        d.run(2000);
    }
    // Its own tag goes on
    if (stop == 3)
        return; // sealed
    d.place(&a);
    d.session.retry(d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
}

// Another dump drawn: the FUID keeps its own
void TestDevice::cloneFuidOwnDump()
{
    const osc::bambu::Dump mine = dumpOf(), drawn = dumpOf("55667788");
    const auto own = [&mine](const std::string &uid) { return uid == mine.uid ? mine : osc::bambu::Dump(); };
    FakeClassic tag(64);
    tag.uid = u"11223344"_s;
    tag.memory.replace(0, 64, corebridge::toQByteArray(mine.data.substr(0, 64)));
    const QByteArray half = tag.memory;
    Device d;
    d.tag = [&](const QJsonObject &o) { return tag.handle(o); };
    d.session.begin(cloneMode(&d, drawn, true), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(tag.memory, half);
    d.session.leave(d.now);
    d.session.begin(cloneMode(&d, drawn, true, own), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(corebridge::toBytes(tag.memory), mine.data);
}

void TestDevice::cloneSealUnconfirmed()
{
    FakeClassic tag = magicTag(Ufuid);
    Device d;
    const Handler h = handler(&tag, Ufuid);
    bool sealed = false;
    d.tag = [&](const QJsonObject &o) {
        sealed = sealed || o.value(u"data"_s) == "E100"_L1;
        return sealed && o.value(u"cmd"_s) == "select"_L1 ? error("no_tag") : h(o);
    };
    d.session.begin(cloneMode(&d, dumpOf()), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(d.session.view().code, "seal_unconfirmed");
    QVERIFY(d.session.view().resetUid.empty());
}

// The original still lies on the reader
void TestDevice::cloneAfterRead()
{
    FakeCard card;
    FakeClassic original = bambuTag(), blank = magicTag(Cuid);
    blank.uid = u"5A2B3C4D"_s;
    blank.memory.replace(0, 4, QByteArray::fromHex("5A2B3C4D"));
    const QByteArray before = original.memory;
    Device d;
    d.dumps = card.dumps();
    d.place(&original);
    d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(d.session.view().cloneUid, "3A1C6DAE");
    osc::bambu::Dump dump;
    QCOMPARE(d.dumps->find(d.session.view().cloneUid, &dump), osd::Dumps::Found::Dump);
    d.session.leave(d.now);
    const int sent = writes(d);
    d.session.begin(cloneMode(&d, dump), d.now, "3A1C6DAE");
    QVERIFY(d.session.view().otherTag);
    d.run(5000);
    QCOMPARE(d.session.view().state, State::Wait);
    QCOMPARE(original.memory, before);
    d.place(&blank);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Ask);
    QCOMPARE(writes(d), sent);
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(corebridge::toBytes(blank.memory), dump.data);
    QCOMPARE(blank.memory.left(16), before.left(16));
    // Failed reads offer nothing to clone
    d.session.leave(d.now);
    FakeClassic empty(64);
    d.place(&empty);
    d.session.begin(osd::bambuReadMode(corebridge::hmacSha256, d.dumps), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QVERIFY(d.session.view().state != State::Done && d.session.view().cloneUid.empty());
}

void TestDevice::dumpFileNames()
{
    FakeCard card;
    const std::shared_ptr<const osd::Dumps> dumps = card.dumps();
    int reads = 0;
    card.onRead = [&] { ++reads; };
    osc::bambu::Dump found;
    for (const char *uid : {"", "../3A1C6DAE", "a/b", "A.B", "A B", "123456789012345678901", "\xC3\xA4"}) {
        QCOMPARE(dumps->find(uid, &found), osd::Dumps::Found::None);
        osc::bambu::Dump dump;
        dump.uid = uid;
        dump.data = osc::Bytes(64 * 16, '\0');
        QCOMPARE(dump.isValid(), *uid != '\0');
        QCOMPARE(dumps->save(dump, true), osd::Storage::Written::Failed);
    }
    QCOMPARE(reads, 0);
    QCOMPARE(card.writes, 0);
    osc::bambu::Dump none;
    none.uid = "3A1C6DAE";
    QCOMPARE(dumps->save(none, true), osd::Storage::Written::Failed);
}

namespace {

QJsonObject materialsOf(const osd::Collection::Tree &tree)
{
    QJsonObject materials;
    for (const auto &m : tree.materials()) {
        QJsonObject types;
        for (std::uint32_t t = m.first; t < m.first + m.count; ++t) {
            const auto &type = tree.types()[t];
            for (std::uint32_t c = type.first; c < type.first + type.count; ++c) {
                const auto &color = tree.colors()[c];
                QJsonArray uids;
                for (std::uint32_t u = color.first; u < color.first + color.count; ++u)
                    uids << QString::fromStdString(tree.uid(u));
                types.insert(QString::fromUtf8(tree.name(type)) + u" / "_s + QString::fromUtf8(tree.name(color)), uids);
            }
        }
        materials.insert(QString::fromUtf8(tree.name(m)), types);
    }
    return materials;
}

osd::Collection::State readAll(osd::Collection *collection)
{
    while (collection->step() == osd::Collection::State::Reading) {
    }
    return collection->step();
}

} // namespace

// The device offers what the app offers
void TestDevice::collectionShipped()
{
    NEED_ORIGINALS();
    BambuDumpStore app(realoriginals::folder(), QString());
    QVERIFY(app.load());
    FakeCard card;
    for (const std::string &name : {osc::originals::dataName(Bambu), osc::originals::indexName(Bambu)}) {
        QFile file(datafiles::path(realoriginals::folder(), name));
        QVERIFY(file.open(QIODevice::ReadOnly));
        card.files[osd::dataPath(name)] = corebridge::toBytes(file.readAll());
    }
    const std::unique_ptr<osd::Collection> collection = card.dumps()->collection();
    QCOMPARE(readAll(collection.get()), osd::Collection::State::Read);
    const osd::Collection::Tree &tree = collection->tree();
    const auto sorted = [](QStringList list) {
        list.sort();
        return list;
    };
    const QJsonObject offered = materialsOf(tree);
    QCOMPARE(offered.keys(), sorted(app.materials()));
    for (auto m = offered.begin(); m != offered.end(); ++m) {
        const QJsonObject types = m->toObject();
        QCOMPARE(types.keys(), sorted(app.variants(m.key())));
        for (auto t = types.begin(); t != types.end(); ++t)
            QCOMPARE(sorted(t->toVariant().toStringList()), sorted(app.uids(m.key(), t.key())));
    }
    QVERIFY(tree.count() > 9000);
    // Every dump is there, with few reads
    osc::bambu::Dump dump;
    for (std::uint32_t i = 0; i < tree.count(); i += 97) {
        card.parts = 0;
        QCOMPARE(card.dumps()->find(tree.uid(i), &dump), osd::Dumps::Found::Dump);
        QCOMPARE(dump.uid, tree.uid(i));
        QVERIFY(card.parts <= 20); // halving takes 14
    }
}

void TestDevice::collectionCard()
{
    using State = osd::Collection::State;
    FakeCard card;
    const auto dumps = card.dumps();
    const auto read = [&dumps] { return readAll(dumps->collection().get()); };
    QCOMPARE(read(), State::Missing);
    putDumps(&card.files, {dumpOf("0308411C"), dumpOf("1311961C")}, "ABS/ABS/Red");
    std::unique_ptr<osd::Collection> collection = dumps->collection();
    QVERIFY(!collection->isRead());
    QCOMPARE(readAll(collection.get()), State::Read);
    QCOMPARE(collection->step(), State::Read); // stays
    QCOMPARE(materialsOf(collection->tree()),
             QJsonObject({{u"ABS"_s, QJsonObject{{u"ABS / Red"_s, QJsonArray{u"0308411C"_s, u"1311961C"_s}}}}}));
    // Damaged, or without a dump
    const auto good = card.files;
    osc::Bytes &index = card.files[osd::dataPath(osc::originals::indexName(Bambu))];
    for (std::size_t size = 0; size < index.size(); size += 7) {
        index.resize(size);
        QCOMPARE(read(), State::Failed);
        card.files = good;
    }
    card.files.erase(osd::dataPath(osc::originals::dataName(Bambu)));
    QCOMPARE(read(), State::Failed);
    // Pulled out at any read
    card.files = good;
    card.parts = 0;
    QCOMPARE(read(), State::Read);
    const int parts = card.parts;
    QVERIFY(parts > 2);
    for (int at = 0; at < parts; ++at) {
        card.parts = 0;
        card.failingPart = at;
        const State state = read();
        QVERIFY2(state == State::Failed || state == State::Read, qPrintable(QString::number(at)));
    }
    card.failingPart = -1;
    card.state = osd::Storage::State::NoCard;
    QCOMPARE(read(), State::Failed);
}

void TestDevice::dumpScans()
{
    using Read = osd::Storage::Read;
    FakeCard card;
    const auto dumps = card.dumps();
    std::vector<std::string> uids{"x"};
    QCOMPARE(dumps->scans(&uids), Read::Missing);
    QVERIFY(uids.empty());
    for (const char *name : {"3A1C6DAE.json", "5a2b3c4d.JSON", "index.json", "04A1B2C3D4E5F6.json", "3A1C6D/E.json",
                             "3A1C6DAE.txt", ".json", "aufraeum.json", "0B1C6DAE.jso", "3A1C6DAG.json"})
        card.files[std::string("/OmniSpool/bambu_scans/") + name] = "{}";
    QCOMPARE(dumps->scans(&uids), Read::Ok);
    QCOMPARE(uids, (std::vector<std::string>{"5a2b3c4d", "3A1C6DAE"})); // reverse folder order
    // Only the own scan, whatever the collection holds
    const std::string scan = dumpOf("3A1C6DAE").toJson();
    osc::bambu::Dump dump;
    putDumps(&card.files, {dumpOf("3B1C6DAE")});
    QCOMPARE(dumps->findScan("3B1C6DAE", &dump), osd::Dumps::Found::None);
    QCOMPARE(dumps->findScan("3A1C6DAE", &dump), osd::Dumps::Found::Broken);
    card.files["/OmniSpool/bambu_scans/3A1C6DAE.json"] = scan;
    card.files[osd::dataPath(osc::originals::indexName(Bambu))] = "broken";
    QCOMPARE(dumps->findScan("3A1C6DAE", &dump), osd::Dumps::Found::Dump);
    QCOMPARE(dump.uid, "3A1C6DAE");
    card.readFaults = 1;
    QCOMPARE(dumps->scans(&uids), Read::Failed);
    QVERIFY(uids.empty());
    card.state = osd::Storage::State::NoCard;
    QCOMPARE(dumps->scans(&uids), Read::Failed);
}

// Own values with the numbers of TigerTag
void TestDevice::tigerTagData()
{
    namespace fil = osd::filaments;
    osc::tigerdb::Tables names;
    QVERIFY(osc::tigerdb::parseTables(osd::tigertag::shippedNames(), &names));
    const auto number = [](const auto &entries, const char *name) {
        for (const auto &e : entries) {
            if (e.name == name)
                return int(e.id);
        }
        return -1;
    };
    const fil::Maker makers[] = {{"Bambu Lab", 0, 2}};
    const fil::Material materials[] = {{"petg", 0, 1}, {"PLA+", 1, 1}};
    const fil::Color colors[] = {{"Pink", 0x00FF00, 0, 6}, {"Red", 0xFF0000, 1, 6}};
    const fil::Values values[] = {{230, 250, {750, 1000}, {175}, 60, 80, 11965, {0, 2192}},
                                  {0, 0, {1000}, {285}, 0, 0, 0, {}}};
    const fil::Table t = {makers, materials, colors, values, 1, 2, 2, 2};
    osd::Filament f;
    f.pickColor(t, 0, 0, 0);
    f.data.weight = "750";
    osc::tiger::Data d = osd::tigerTagData(f, names);
    QVERIFY(d.kind == osc::tiger::Kind::Standard);
    QCOMPARE(int(d.brand), number(names.brands, "Bambu Lab"));
    QCOMPARE(int(d.material), number(names.materials, "PETG"));
    QCOMPARE(int(d.aspect1), int(osc::tiger::BasicAspect));
    QVERIFY(d.color == (osc::tiger::Rgb{0x00, 0xFF, 0x00}));
    QCOMPARE(int(d.nozzleMin), 230);
    QCOMPARE(int(d.nozzleMax), 250);
    QCOMPARE(int(d.bedMin), 60);
    QCOMPARE(int(d.bedMax), 80);
    QVERIFY(d.dryTemp > 0 && d.dryTime > 0); // of the material
    QCOMPARE(osc::tiger::grams(d), 750u);
    QCOMPARE(d.available, 750u);
    QVERIFY(d.diameter == osc::tiger::Diameter175);
    QCOMPARE(d.timestamp, 0u);
    QVERIFY(osc::tigertag::inputErrors(d).empty());
    // Without a usable color code
    std::vector<osc::Text> errors;
    osd::tigerTagData(f, names, &errors);
    QVERIFY(errors.empty());
    for (const char *hex : {"", "00FF0", "00FF0080", "GG0000"}) {
        osd::Filament bad = f;
        bad.data.colorHex = hex;
        errors.clear();
        osd::tigerTagData(bad, names, &errors);
        QCOMPARE(errors.size(), size_t(1));
        QCOMPARE(errors[0].render(), osc::openspool::colorError(hex).render());
    }
    // Limits of the tag, valid and not
    osc::tiger::Data limits = d;
    limits.message = std::string(osc::tiger::MessageBytes, 'm');
    QVERIFY(osc::tigertag::inputErrors(limits).empty());
    limits.message += 'm';
    QCOMPARE(osc::tigertag::inputErrors(limits).front().render(), std::string("The message is too long."));
    limits = d;
    limits.available = limits.measure + 1;
    QCOMPARE(osc::tigertag::inputErrors(limits).front().render(), std::string("More is left than the spool weighs."));
    // Chosen by the user
    f.tigerMaterial = 38219;
    f.tigerAspect = 21;
    f.data.diameter = "2.85";
    f.data.weight.clear();
    f.data.brand = " bambu lab ";
    d = osd::tigerTagData(f, names);
    QCOMPARE(int(d.material), 38219);
    QCOMPARE(int(d.aspect1), 21);
    QVERIFY(d.diameter == osc::tiger::Diameter285);
    QCOMPARE(osc::tiger::grams(d), 0u);
    QCOMPARE(int(d.brand), number(names.brands, "Bambu Lab"));
    // Another choice forgets it
    f.pickColor(t, 0, 1, 1);
    d = osd::tigerTagData(f, names);
    QVERIFY(int(d.material) != 38219);
    QCOMPARE(int(d.aspect1), int(osc::tiger::BasicAspect));
    // The bed values of the chosen material
    f.pickColor(t, 0, 0, 0);
    QCOMPARE(int(osd::tigerTagData(f, names).bedMin), 60);
    // Without the lower one: as the material
    const int bedMin = f.values.minBed;
    f.values.minBed = 0;
    d = osd::tigerTagData(f, names);
    QCOMPARE(int(d.bedMin), names.material(d.material)->bedMin);
    QCOMPARE(int(d.bedMax), names.material(d.material)->bedMax);
    f.values.minBed = bedMin;
    f.tigerMaterial = 38219;
    QCOMPARE(int(osd::tigerTagData(f, names).bedMin), names.material(38219)->bedMin);
    // Another type forgets the material
    osd::Filament own;
    own.pickOwn("Me", "PLA", "FF0000", {});
    own.tigerMaterial = 38219;
    own.pickType("PLA");
    QCOMPARE(int(own.tigerMaterial), 38219);
    own.pickType("PETG");
    QCOMPARE(int(osd::tigerTagData(own, names).material), number(names.materials, "PETG"));
    // Only two diameters exist
    for (const char *mm : {"3", "2.8", "1.75 "}) {
        own.data.diameter = mm;
        QCOMPARE(int(osd::tigerTagData(own, names).diameter), 0);
        QVERIFY(!osc::tigertag::inputErrors(osd::tigerTagData(own, names)).empty());
    }
    own.data.diameter.clear();
    QVERIFY(osd::tigerTagData(own, names).diameter == osc::tiger::Diameter175);
    // Unknown to TigerTag
    f.data.brand = "Nobody";
    QCOMPARE(int(osd::tigerTagData(f, names).brand), int(osc::tiger::GenericBrand));
    osd::Filament none;
    d = osd::tigerTagData(none, names);
    QCOMPARE(int(d.brand), int(osc::tiger::GenericBrand));
    QCOMPARE(int(d.material), 0);
    QVERIFY(!osc::tigertag::inputErrors(d).empty());
    f.data.colorHex = "XYZ";
    QVERIFY(osd::tigerTagData(f, names).color == osc::tiger::Rgb{});
}

namespace {

osc::tiger::Data tigerPla()
{
    osc::tiger::Data d;
    d.kind = osc::tiger::Kind::Standard;
    d.material = 38219;
    d.brand = osc::tiger::GenericBrand;
    d.aspect1 = osc::tiger::BasicAspect;
    d.diameter = osc::tiger::Diameter175;
    d.color = {0x11, 0x22, 0x33};
    d.measure = d.available = 1000;
    d.nozzleMin = 190;
    d.nozzleMax = 230;
    return d;
}

} // namespace

// Written as a used spool, shown as one
void TestDevice::cardTellsRest()
{
    osd::Filament f;
    f.data = openSpoolData();
    f.materialType = "PLA";
    f.data.weight = "1000";
    f.remaining = 215.4;
    Device d(Pn5180);
    const std::shared_ptr<fake::TagV> slix = fake::slix2Genuine();
    FakeReaderV reader({slix});
    d.place(&reader);
    QVERIFY(d.until(Tag::Present));
    d.session.begin(osd::openPrintTagMode(osd::openPrintTagRequest(f, osc::TagProtection::None), fakeRandom, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Done);
    QVERIFY(d.steps.size() > 10 && d.steps.first() == 0 && d.steps.last() >= 90);
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.weight, "1000");
    QCOMPARE(d.session.view().card.left, "215");

    FakeCard card;
    osd::TigerData names(card.originals(), osd::tigertag::shippedNames());
    const osc::JsonParser parse = corebridge::parseJsonObject;
    osc::taganalysis::Report report;
    report.content = Content::TigerTag;
    report.tiger = osd::tigerTagData(f, names.names());
    QCOMPARE(osd::cardOf(report, parse, false, &names).weight, "1000");
    QCOMPARE(osd::cardOf(report, parse, false, &names).left, "215");
    osc::tiger::setFull(&report.tiger);
    QCOMPARE(osd::cardOf(report, parse, false, &names).left, "");
    // New from the maker: 0 is not given
    report.tiger.available = 0;
    QCOMPARE(osd::cardOf(report, parse, false, &names).weight, "1000");
    QCOMPARE(osd::cardOf(report, parse, false, &names).left, "");
}

// From a TigerTag onto the next one
void TestDevice::tigerTagAgain()
{
    FakeCard card;
    osd::TigerData names(card.originals(), osd::tigertag::shippedNames());
    const osc::tigerdb::Tables &tables = names.names();
    const osc::JsonParser parse = corebridge::parseJsonObject;
    osc::taganalysis::Report report;
    report.content = Content::TigerTag;
    report.tiger = tigerPla();
    osd::Card shown = osd::cardOf(report, parse, false, &names);
    QCOMPARE(shown.brand, "Generic");
    QCOMPARE(shown.material, "PLA");
    QVERIFY(shown.values.usable() && shown.values.brand.empty());
    for (const osc::tigerdb::Brand &b : tables.brands) {
        if (b.name == "Bambu Lab")
            report.tiger.brand = b.id;
    }
    report.tiger.aspect1 = 92; // Silk
    report.tiger.bedMin = 48;  // not as usual for PLA
    report.tiger.bedMax = 52;
    report.tiger.available = 215;
    shown = osd::cardOf(report, parse, false, &names);
    QCOMPARE(shown.brand, "Bambu Lab");
    QCOMPARE(shown.material, "PLA Silk");
    QCOMPARE(shown.left, "215");
    osd::Filament f;
    f.pickTag(osd::filaments::shipped(), shown.values);
    QCOMPARE(f.data.type, "PLA");
    QCOMPARE(f.data.material, "PLA Silk");
    osc::tiger::Data d = osd::tigerTagData(f, tables);
    QVERIFY(osc::tiger::sameFilament(d, report.tiger));
    QCOMPARE(int(d.nozzleMin), 190);
    QCOMPARE(int(d.nozzleMax), 230);
    QCOMPARE(int(d.bedMin), 48);
    QCOMPARE(int(d.bedMax), 52);
    QCOMPARE(d.measure, 1000u);
    QCOMPARE(d.available, 215u);
    // Another material by hand: its bed values
    for (const osc::tigerdb::Material &m : tables.materials) {
        if (m.name == "PETG")
            f.tigerMaterial = m.id;
    }
    d = osd::tigerTagData(f, tables);
    QCOMPARE(int(d.bedMin), tables.material(f.tigerMaterial)->bedMin);
    QVERIFY(int(d.bedMin) != 48);
    // Prepared, but without data
    report.tiger.kind = osc::tiger::Kind::Init;
    shown = osd::cardOf(report, parse, false, &names);
    QVERIFY(!shown.values.usable() && shown.brand.empty() && shown.material.empty());
}

// Numbers of Bambu Lab, kept for another tag
void TestDevice::bambuCard()
{
    Device d;
    FakeClassic tag = bambuTag();
    tag.memory.replace(5 * 16, 16, QByteArray::fromHex("112233FFE80300000000E03F00000000"));
    tag.memory.replace(6 * 16, 16, QByteArray::fromHex("3700080001002300E600BE0000000000"));
    d.place(&tag);
    QVERIFY(d.until(Tag::Present));
    const osd::Card card = d.session.view().card;
    QCOMPARE(card.material, "PLA Basic");
    QCOMPARE(card.colorHex, "112233FF");
    QCOMPARE(card.weight, "1000");
    QCOMPARE(card.diameter, "1.75");
    QCOMPARE(card.minTemp, 190);
    QCOMPARE(card.maxTemp, 230);
    QVERIFY(card.left.empty());
    QCOMPARE(card.values.material, "PLA");
    QCOMPARE(card.values.bedMax, 0);
    // The next tag leaves the copy alone
    FakeNtag empty(u"NTAG215"_s);
    d.place(&empty);
    QVERIFY(d.until([&] { return d.session.view().card.content == Content::Empty; }));
    QVERIFY(!d.session.view().card.values.usable());
    QCOMPARE(card.values.rgb(), "112233");
}

void TestDevice::tigerTagWrite()
{
    FakeCard card;
    osd::TigerData names(card.originals(), osd::tigertag::shippedNames());
    for (const char *type : {"NTAG213", "NTAG215", "NTAG216"}) {
        Device d(Rc522, 300, &names);
        FakeNtag tag(QString::fromLatin1(type));
        d.place(&tag);
        QVERIFY(d.until(Tag::Present));
        d.session.begin(osd::tigerTagMode(tigerPla(), {"Generic PLA", "112233"}, d.passwords), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        const osc::tiger::Data written = osc::tiger::parse(tag.data.toStdString());
        QVERIFY(written.kind == osc::tiger::Kind::Standard);
        // No clock: untimed, but "tag 1 of 1"
        QCOMPARE(written.timestamp, 0u);
        QCOMPARE(int(written.tagIndex), 0x11);
        d.session.leave(d.now);
        QVERIFY(d.until([&] { return d.session.view().card.content == Content::TigerTag; }));
        const osd::Card &shown = d.session.view().card;
        QCOMPARE(shown.brand, "Generic");
        QCOMPARE(shown.material, "PLA");
        QCOMPARE(shown.colorHex, "112233");
        QCOMPARE(shown.minTemp, 190);
        QCOMPARE(shown.maxTemp, 230);
        QCOMPARE(shown.weight, "1000");
        QCOMPARE(shown.diameter, "1.75");
        // A tag's own time stays
        osc::tiger::Data dated = tigerPla();
        dated.timestamp = 1000;
        d.session.begin(osd::tigerTagMode(dated, {}, d.passwords), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Done);
        QCOMPARE(osc::tiger::parse(tag.data.toStdString()).timestamp, 1000u);
        QCOMPARE(int(osc::tiger::parse(tag.data.toStdString()).tagIndex), 0);
    }
}

// Never tried where the tag cannot hold it
void TestDevice::tigerTagRefused()
{
    const auto refused = [](auto *tag, bool resetHelps) {
        Device d;
        d.place(tag);
        QVERIFY(d.until(Tag::Present));
        bool present = false;
        QVERIFY(!d.session.tigerTagReasons(&present).empty());
        QVERIFY(present);
        d.session.begin(osd::tigerTagMode(tigerPla(), {}, d.passwords), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Refused);
        QVERIFY(!d.session.view().reasons.empty());
        QCOMPARE(!d.session.view().resetUid.empty(), resetHelps);
        QVERIFY(!d.commands.contains(u"ntagwrite"_s) && !d.commands.contains(u"mfcwrite"_s));
    };
    FakeClassic classic(64);
    refused(&classic, false); // wrong kind of tag
    FakeNtag locked(u"NTAG213"_s);
    locked.lock[0] = char(0xF0);
    refused(&locked, false);
    FakeNtag secret(u"NTAG215"_s);
    secret.auth0 = 4;
    refused(&secret, true);
    // Values that make no TigerTag
    Device d;
    FakeNtag tag(u"NTAG213"_s);
    d.place(&tag);
    QVERIFY(d.until(Tag::Present));
    osc::tiger::Data bad = tigerPla();
    bad.material = 0;
    d.session.begin(osd::tigerTagMode(bad, {}, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Failed);
    QVERIFY(!d.commands.contains(u"ntagwrite"_s));
}

// Reset first only if the password is known
void TestDevice::tigerTagPassword()
{
    Device d;
    Saved saved(&d);
    FakeNtag tag(u"NTAG215"_s);
    FakeClassic classic(64);
    const auto lay = [&](auto *next) {
        d.session.leave(d.now);
        d.noTag();
        d.until(Tag::None);
        d.place(next);
        QVERIFY(d.until(Tag::Present));
    };
    const auto protect = [&](auto *next) {
        lay(next);
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
        QVERIFY(d.until(State::Done));
    };
    protect(&classic);
    protect(&tag);
    const int before = writes(d);
    const auto refused = [&](auto *next, const std::vector<std::string> &reasons, bool resetHelps) {
        lay(next);
        bool present = false;
        std::vector<std::string> form, result;
        for (const osc::Text &reason : d.session.tigerTagReasons(&present))
            form.push_back(reason.render());
        QVERIFY(present);
        d.session.begin(osd::tigerTagMode(tigerPla(), {}, d.passwords), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Refused);
        for (const osc::Text &reason : d.session.view().reasons)
            result.push_back(reason.render());
        QVERIFY(result == reasons && form == reasons);
        QCOMPARE(!d.session.view().resetUid.empty(), resetHelps);
        QCOMPARE(writes(d), before);
        QVERIFY(!saved.passwords.isOpen());
    };
    const std::string unknown = "A password protects the tag, and OmniSpool does not know it.";
    refused(&tag, {"TigerTag works without a password only. Reset the tag first."}, true);
    saved.card.state = osd::Storage::State::NoCard;
    refused(&tag, {unknown, "No microSD card found. Insert a card formatted with FAT32."}, false);
    // No card helps here
    refused(&classic, {"TigerTag needs an NTAG213, NTAG215 or NTAG216."}, false);
    tag.access = 0x40;
    refused(&tag, {"The protection of this tag can never be changed again."}, false);
    tag.access = 0;
    saved.card.state = osd::Storage::State::Ready;
    // It counts wrong ones: one try, and told
    FakeNtag counting = tag;
    counting.access = 3;
    counting.pwd = QByteArray::fromHex("01020304");
    lay(&counting);
    int tries = 0;
    d.tag = [&](const QJsonObject &o) {
        tries += o.contains(u"pwd"_s);
        return counting.handle(o);
    };
    // Never a clone: not one try
    d.session.begin(cloneMode(&d, dumpOf()), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(tries, 0);
    QCOMPARE(d.session.view().reasons.size(), size_t(1));
    d.session.leave(d.now);
    d.session.begin(osd::tigerTagMode(tigerPla(), {}, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(tries, 1);
    QCOMPARE(d.session.view().reasons.size(), size_t(1));
    QCOMPARE(d.session.view().reasons[0].render(),
             std::string("The tag refused the saved password “Shelf”. It counts wrong passwords and locks itself for good "
                         "after too many of them."));
    QVERIFY(!saved.passwords.isOpen());
    // Not readable: closed as well
    FakeNtag secret(u"NTAG215"_s);
    secret.auth0 = 4;
    secret.access = 0x80;
    secret.pwd = QByteArray::fromHex("01020304");
    d.session.leave(d.now);
    d.place(&secret);
    d.session.begin(osd::tigerTagMode(tigerPla(), {}, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Failed);
    QVERIFY(!saved.passwords.isOpen());
    QCOMPARE(writes(d), before);
    d.passwords = nullptr;
    refused(&tag, {unknown}, false);
}

void TestDevice::openPrintTagData()
{
    namespace fil = osd::filaments;
    using osc::opt::textAt;
    const auto number = [](const osc::opt::Request &r, const char *field) {
        return osc::opt::valueAt(r.main, field).toDouble();
    };
    const auto missing = [](const osc::opt::Request &r, const char *field) {
        return osc::opt::valueAt(r.main, field).kind == osc::opt::Value::Kind::Missing;
    };
    const fil::Maker makers[] = {{"Acme", 0, 2}};
    const fil::Material materials[] = {{"pla", 0, 2}, {"PLA+", 2, 1}};
    const fil::Color colors[] = {{"Pink", 0x00FF00, 0, 6}, {"Klar", 0x3CD8100C, 1, 8}, {"Red", 0xFF0000, 1, 6}};
    const fil::Values values[] = {{200, 215, {750, 1000}, {175}, 50, 60, 11965, {0, 2192}},
                                  {0, 0, {1000}, {285}, 0, 0, 0, {}}};
    const fil::Table t = {makers, materials, colors, values, 1, 2, 3, 2};
    const auto request = [&](const osd::Filament &f) {
        const osc::opt::Request r = osd::openPrintTagRequest(f, osc::TagProtection::None);
        const std::vector<osc::Text> errors = osc::opt::inputErrors(osd::openprinttag::shipped(), r);
        if (!errors.empty())
            QTest::qFail(errors.front().render().c_str(), __FILE__, __LINE__);
        return r;
    };

    osd::Filament f;
    f.pickColor(t, 0, 0, 0);
    f.data.weight = "1000";
    osc::opt::Request r = request(f);
    QVERIFY(r.clear);
    QCOMPARE(textAt(r.main, "material_class"), "FFF");
    QCOMPARE(textAt(r.main, "material_type"), "PLA"); // as listed
    QCOMPARE(textAt(r.main, "brand_name"), "Acme");
    QCOMPARE(textAt(r.main, "material_name"), "Pink");
    QCOMPARE(textAt(r.main, "primary_color"), "#00FF00");
    QCOMPARE(number(r, "min_print_temperature"), 200.0);
    QCOMPARE(number(r, "max_print_temperature"), 215.0);
    QCOMPARE(number(r, "min_bed_temperature"), 50.0);
    QCOMPARE(number(r, "max_bed_temperature"), 60.0);
    QCOMPARE(number(r, "density"), 1.1965);
    QCOMPARE(number(r, "filament_diameter"), 1.75);
    QCOMPARE(number(r, "nominal_netto_full_weight"), 1000.0);
    QCOMPARE(number(r, "empty_container_weight"), 219.2);
    // The empty spool belongs to the weight
    for (const char *weight : {"750", "500", ""}) {
        f.data.weight = weight;
        QVERIFY2(missing(request(f), "empty_container_weight"), weight);
    }

    // Typical temperatures are no data of the product
    f.pickColor(t, 0, 1, 2);
    QVERIFY(f.data.minTemp > 0);
    r = request(f);
    QCOMPARE(textAt(r.main, "material_type"), "PLA");
    for (const char *field : {"min_print_temperature", "max_print_temperature", "min_bed_temperature",
                              "density", "empty_container_weight"})
        QVERIFY2(missing(r, field), field);
    f.typicalTemps = false; // taken over by the user
    QCOMPARE(number(request(f), "min_print_temperature"), double(f.data.minTemp));
    f.pickMaterialType("PETG");
    QCOMPARE(f.data.material, "PLA+"); // listed: only the type
    QCOMPARE(textAt(request(f).main, "material_type"), "PETG");
    // 8 digits: no color code
    f.pickColor(t, 0, 0, 1);
    QVERIFY(missing(request(f), "primary_color"));

    // Own product: no values of the list
    f.pickOwn("Mine", "PEEK", "123456", {});
    r = request(f);
    QCOMPARE(textAt(r.main, "material_type"), "PEEK");
    QVERIFY(missing(r, "material_name"));
    QVERIFY(missing(r, "density"));
    QVERIFY(missing(r, "filament_diameter"));
    f.pickMaterialType("PETG");
    QCOMPARE(f.data.type, "PETG");
    QCOMPARE(f.product(), "PETG");
    f.pickMaterialType({});
    QVERIFY(missing(request(f), "material_type"));
    QCOMPARE(f.product(), "PETG");

    // Types that only OpenSpool lists keep their name
    f.pickOwn("Mine", "PLA-CF", "123456", {});
    QCOMPARE(f.materialType, "PLA");
    for (const char *type : {"PETG", "PLA"}) {
        f.pickMaterialType(type);
        QCOMPARE(f.data.type, "PLA-CF");
        QCOMPARE(f.product(), "PLA-CF");
        QCOMPARE(f.materialType, type);
    }
    f.pickOwn("Mine", "PLA+", "123456", {});
    QCOMPARE(f.materialType, "PLA");
    f.pickMaterialType("PETG");
    QCOMPARE(f.product(), "PLA+");
    // A blend names no single type
    f.pickOwn("Mine", "PC+ABS", "123456", {});
    QVERIFY(f.materialType.empty());
    // Own temperatures stay with the same type
    f.pickOwn("Mine", "PA", "123456", {});
    f.data.minTemp = 270;
    f.data.maxTemp = 280;
    f.typicalTemps = false;
    f.pickMaterialType("PA6");
    QCOMPARE(f.data.minTemp, 270);
    QCOMPARE(number(request(f), "max_print_temperature"), 280.0);
    // Named by the type, also after "not set"
    f.pickOwn("Mine", "PA12", "123456", {});
    f.pickMaterialType({});
    f.pickMaterialType("PETG");
    QCOMPARE(f.product(), "PETG");
    QCOMPARE(f.data.type, "PETG");

    // Limits of the text fields, in bytes
    const osc::opt::Spec &spec = osd::openprinttag::shipped();
    const auto fits = [&](const std::string &brand, const std::string &name) {
        f.data.brand = brand;
        f.data.colorName = name;
        return osc::opt::inputErrors(spec, osd::openPrintTagRequest(f, osc::TagProtection::None)).empty();
    };
    QVERIFY(fits(std::string(31, 'b'), std::string(63, 'n')));
    QVERIFY(!fits(std::string(32, 'b'), "n"));
    QVERIFY(!fits("b", std::string(64, 'n')));
    std::string umlauts;
    for (int i = 0; i < 16; ++i)
        umlauts += "\xC3\xBC";
    QVERIFY(!fits(umlauts, "n"));

    QCOMPARE(osc::opt::materialTypeFor(osd::openprinttag::shipped(), " petg "), "PETG");
    QCOMPARE(osc::opt::materialTypeFor(osd::openprinttag::shipped(), "PLA+"), "PLA");
    QVERIFY(osc::opt::materialTypeFor(osd::openprinttag::shipped(), "").empty());
    QCOMPARE(osd::randomUuid(osc::Bytes(16, '\xFF')), "FFFFFFFF-FFFF-4FFF-BFFF-FFFFFFFFFFFF");
    QCOMPARE(osd::randomUuid({}), "00000000-0000-4000-8000-000000000000");
}

namespace {

osc::opt::Request pinkRequest(osc::TagProtection protection = osc::TagProtection::None)
{
    osd::Filament f;
    f.data = openSpoolData();
    f.materialType = "PLA";
    return osd::openPrintTagRequest(f, protection);
}


osc::Bytes memoryOf(const fake::TagV &tag)
{
    osc::Bytes data;
    for (const fake::Bytes &block : tag.blocks)
        data.append(block.begin(), block.end());
    return data;
}

// Main fields on the tag
osc::opt::Fields mainOf(const fake::TagV &tag)
{
    osc::Bytes data;
    for (const fake::Bytes &b : tag.blocks)
        data.append(reinterpret_cast<const char *>(b.data()), b.size());
    osc::opt::Fields unknown;
    return osc::opt::toFields(osd::openprinttag::shipped(), osc::opt::Region::Main,
                              osc::opt::parseTag(data).main.section, &unknown);
}

} // namespace

void TestDevice::openPrintTagWrite()
{
    for (const bool st : {false, true}) {
        Device d(Pn5180);
        const std::shared_ptr<fake::TagV> tag = st ? fake::st25dv() : fake::slix2Genuine();
        FakeReaderV reader({tag});
        d.place(&reader);
        QVERIFY(d.until(Tag::Present));
        d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
        QCOMPARE(d.session.view().subtitle.render(), "OpenPrintTag");
        QCOMPARE(d.session.view().subject.text, "Acme PLA · Pink");
        QCOMPARE(d.session.view().subject.colorHex, "FF00AA");
        QVERIFY(d.until([&] { return ended(d); }));
        QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
        QCOMPARE(d.session.view().message.render(), "");
        osc::opt::Fields main = mainOf(*tag);
        QCOMPARE(osc::opt::textAt(main, "material_type"), "PLA");
        QCOMPARE(osc::opt::textAt(main, "primary_color"), "#ff00aa");
        QCOMPARE(osc::opt::valueAt(main, "filament_diameter").toDouble(), 1.75);
        QVERIFY(osc::opt::textAt(main, "instance_uuid").empty()); // new tag: UID counts
        d.session.leave(d.now);
        QVERIFY(d.until(Tag::Present));
        const osd::Card &card = d.session.view().card;
        QCOMPARE(card.content, Content::OpenPrintTag);
        QCOMPARE(card.brand, "Acme");
        QCOMPARE(card.material, "PLA");
        QCOMPARE(card.colorName, "Pink");
        QCOMPARE(card.colorHex, "FF00AA");
        QCOMPARE(card.minTemp, 190);
        QCOMPARE(card.maxTemp, 230);
        QCOMPARE(card.diameter, "1.75");
        QCOMPARE(card.weight, "1000");
        QCOMPARE(card.left, "");
        QVERIFY(card.detail.isEmpty());

        // Used tag: asked first, then replaced completely
        const int before = tag->writes;
        osc::opt::Request other = pinkRequest();
        other.main.erase("nominal_netto_full_weight");
        std::string uuid;
        for (const bool yes : {false, true, true}) {
            d.session.begin(osd::openPrintTagMode(other, fakeRandom, d.passwords), d.now);
            QVERIFY(d.until(State::Ask));
            QCOMPARE(d.session.view().question.id, "openprinttag-replace");
            d.session.answer(yes, d.now);
            if (!yes) {
                QCOMPARE(d.session.view().state, State::None);
                QCOMPARE(tag->writes, before);
                QVERIFY(d.until(Tag::Present));
                continue;
            }
            QVERIFY(d.until(State::Done));
            main = mainOf(*tag);
            QCOMPARE(osc::opt::valueAt(main, "nominal_netto_full_weight").kind, osc::opt::Value::Kind::Missing);
            const std::string now = osc::opt::textAt(main, "instance_uuid");
            QCOMPARE(now.size(), size_t(36));
            QCOMPARE(now[14], '4');
            QVERIFY(now != uuid); // of its own every time
            uuid = now;
            d.session.leave(d.now);
            QVERIFY(d.until(Tag::Present));
        }
    }
}

void TestDevice::openPrintTagRefused_data()
{
    QTest::addColumn<QString>("kind");
    QTest::addColumn<bool>("lock");
    QTest::addColumn<QString>("reason");
    QTest::newRow("NTAG") << u"ntag"_s << false << u"NFC-V"_s;
    QTest::newRow("Classic") << u"classic"_s << false << u"NFC-V"_s;
    QTest::newRow("password") << u"password"_s << false << u"A password protects the tag"_s;
    QTest::newRow("password, lock") << u"password"_s << true << u"A password protects the tag"_s;
    QTest::newRow("locked") << u"locked"_s << false << u"Block 0 is locked"_s;
    QTest::newRow("ST25DV, lock") << u"st"_s << true << u"Only ICODE SLIX2 tags can be protected."_s;
    QTest::newRow("too small") << u"small"_s << false << u"too small"_s;
    QTest::newRow("too many blocks") << u"large"_s << false << u"2048"_s;
}

void TestDevice::openPrintTagRefused()
{
    QFETCH(QString, kind);
    QFETCH(bool, lock);
    QFETCH(QString, reason);
    Device d(Pn5180);
    FakeNtag ntag(u"NTAG215"_s);
    FakeClassic classic(64);
    std::shared_ptr<fake::TagV> tag = kind == "st"_L1      ? fake::st25dv()
                                      : kind == "large"_L1 ? fake::st25dv(2049)
                                                           : fake::slix2Genuine();
    if (kind == "small"_L1)
        tag->blocks.resize(8);
    if (kind == "password"_L1) {
        tag->pointer = 40;
        tag->conditions = 0x02;
    }
    for (int i = 0; kind == "locked"_L1 && i < int(tag->blocks.size()); ++i)
        tag->locked.insert(i);
    FakeReaderV reader({tag});
    if (kind == "ntag"_L1)
        d.place(&ntag);
    else if (kind == "classic"_L1)
        d.place(&classic);
    else
        d.place(&reader);
    d.session.begin(osd::openPrintTagMode(
                        pinkRequest(lock ? osc::TagProtection::Lock : osc::TagProtection::None), fakeRandom, d.passwords),
                    d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, kind == "large"_L1 ? State::Failed : State::Refused);
    std::string text = d.session.view().message.render();
    for (const osc::Text &r : d.session.view().reasons)
        text += "\n" + r.render();
    QVERIFY2(QString::fromStdString(text).contains(reason), text.c_str());
    QCOMPARE(tag->writes, 0);
    QCOMPARE(tag->others, 0);
    QCOMPARE(writes(d), 0);
    QCOMPARE(d.releases, 1);
    QVERIFY(d.session.view().resetUid.empty()); // no help here
}

void TestDevice::openPrintTagLock()
{
    // Before the lock question: nothing, other data, OpenPrintTag
    for (const QByteArray content : {"", "openprinttag-overwrite", "openprinttag-replace"}) {
        for (const bool yes : {false, true}) {
            Device d(Pn5180);
            const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
            FakeReaderV reader({tag});
            d.place(&reader);
            if (content == "openprinttag-replace") {
                d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
                QVERIFY(d.until(State::Done));
                d.session.leave(d.now);
            } else if (!content.isEmpty()) {
                tag->blocks[0] = {0xE1, 0x40, 0x28, 0x01};
                tag->blocks[1] = {0x03, 0x05, 0xD1, 0x01};
                tag->blocks[2] = {0x01, 0x54, 0x00, 0xFE};
            }
            const int before = tag->writes;
            d.session.begin(osd::openPrintTagMode(pinkRequest(osc::TagProtection::Lock), fakeRandom, d.passwords), d.now);
            QVERIFY(d.until(State::Ask));
            if (!content.isEmpty()) {
                QCOMPARE(d.session.view().question.id, content.toStdString());
                d.session.answer(true, d.now);
                QVERIFY(d.until(State::Ask));
            }
            const osc::Question &q = d.session.view().question;
            QCOMPARE(q.id, "lock-permanent");
            QCOMPARE(q.acceptText.render(), "Write and lock");
            QVERIFY(!q.checkText.isEmpty());
            QCOMPARE(tag->writes, before);
            QVERIFY(tag->locked.empty());
            d.session.answer(yes, d.now);
            if (!yes) {
                QCOMPARE(d.session.view().state, State::None);
                QCOMPARE(tag->writes, before);
                QCOMPARE(tag->others, 0);
                continue;
            }
            QVERIFY(d.until([&] { return ended(d); }));
            QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
            QVERIFY(tag->locked.count(0));
            QVERIFY(!tag->locked.count(int(tag->blocks.size()) - 2)); // aux stays writable
            // Refused from now on
            const int after = tag->writes;
            d.session.leave(d.now);
            d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
            QVERIFY(d.until([&] { return ended(d); }));
            QCOMPARE(d.session.view().state, State::Refused);
            QCOMPARE(tag->writes, after);
        }
    }
}

// A stopped lock goes on, same UUID
void TestDevice::openPrintTagLockResumed()
{
    for (const bool used : {false, true}) {
        for (const bool again : {false, true}) { // same mode, or chosen anew
            Device d(Pn5180);
            const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
            FakeReaderV reader({tag});
            d.place(&reader);
            if (used) {
                d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
                QVERIFY(d.until(State::Done));
                d.session.leave(d.now);
            }
            tag->lockRefused = 20;
            const osc::opt::Request lock = pinkRequest(osc::TagProtection::Lock);
            d.session.begin(osd::openPrintTagMode(lock, fakeRandom, d.passwords), d.now);
            QVERIFY(d.until(State::Ask));
            if (used) {
                d.session.answer(true, d.now);
                QVERIFY(d.until(State::Ask));
            }
            d.session.answer(true, d.now);
            QVERIFY(d.until(State::Failed));
            QCOMPARE(d.session.view().code, "lock_incomplete");
            QVERIFY(tag->locked.count(0) || tag->locked.count(11));
            std::vector<fake::Bytes> blocks = tag->blocks;
            const int before = tag->writes;
            tag->lockRefused = -1;
            const bool printed = used && again;
            if (printed) { // {consumed weight: 5}
                const osc::Bytes data = memoryOf(*tag);
                const osc::opt::Record r = osc::opt::parseTag(data);
                tag->blocks[size_t(r.payloadStart + r.aux.offset) / 4] = {0xA1, 0x00, 0x05, 0x00};
                blocks = tag->blocks;
            }
            if (again) {
                d.session.leave(d.now);
                QVERIFY(d.until(Tag::Present));
                bool present = false;
                QVERIFY(d.session.openPrintTagReasons(lock, &present).empty());
                QVERIFY(present);
                // Other data is still refused
                osc::opt::Request other = lock;
                other.main["material_name"] = osc::opt::textValue("Blue");
                QVERIFY(!d.session.openPrintTagReasons(other, &present).empty());
                d.session.begin(osd::openPrintTagMode(lock, fakeRandom, d.passwords), d.now);
            } else {
                d.session.retry(d.now);
            }
            QVERIFY(d.until([&] { return ended(d); }));
            QCOMPARE(d.session.view().question.id, "lock-permanent"); // nothing to replace
            d.session.answer(true, d.now);
            QVERIFY(d.until([&] { return ended(d); }));
            QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
            QCOMPARE(tag->writes, before);
            QVERIFY(tag->blocks == blocks);
            QVERIFY(tag->locked.count(20));
            QVERIFY(d.session.view().message.render().rfind("The data on the tag is now locked", 0) == 0);
        }
    }

    // Lifted with AFI, DSFID and EAS left
    Device d(Pn5180);
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    d.tag = [&](const QJsonObject &o) {
        const QString code = o.value(u"data"_s).toString().left(2);
        const bool after = o.value(u"cmd"_s) == "i15xfer"_L1
            && QStringList({u"28"_s, u"2A"_s, u"A3"_s, u"A4"_s}).contains(code);
        return after ? error("no_tag") : reader.handle(o);
    };
    const osc::opt::Request lock = pinkRequest(osc::TagProtection::Lock);
    const auto run = [&] {
        d.session.begin(osd::openPrintTagMode(lock, fakeRandom, d.passwords), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        if (d.session.view().state != State::Ask)
            return;
        QCOMPARE(d.session.view().question.id, "lock-permanent");
        d.session.answer(true, d.now);
        QVERIFY(d.until([&] { return ended(d); }));
    };
    run();
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(d.session.view().message.render(), "");
    QVERIFY(!tag->afiLocked && !tag->dsfidLocked && !tag->easLocked);
    const int before = tag->writes;
    d.session.leave(d.now);
    d.place(&reader);
    tag->dsfidLocked = true; // not sent again
    run();
    QCOMPARE(d.session.view().state, State::Done);
    QVERIFY(d.session.view().message.render().rfind("The data on the tag is now locked", 0) == 0);
    QVERIFY(d.session.view().message.render().find("failed") == std::string::npos);
    QVERIFY(tag->afiLocked && tag->dsfidLocked && tag->easLocked && !tag->eas);
    QCOMPARE(tag->writes, before);
    // Complete: nothing left to do
    d.session.leave(d.now);
    run();
    QCOMPARE(d.session.view().state, State::Refused);
}

// Records in front stay and are locked too
void TestDevice::openPrintTagOtherRecords()
{
    const std::string link = "https://example.com/a%2";
    for (const bool uri : {true, false}) {
        for (const bool finish : {false, true}) {
            Device d(Pn5180);
            const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
            FakeReaderV reader({tag});
            initializeBehind(tag.get(), uri ? "U" : "T", '\0' + link);
            d.place(&reader);
            const fake::Bytes block = tag->blocks[4]; // part of the link
            tag->lockRefused = finish ? 2 : -1;
            for (int run = finish ? 0 : 1; run < 2; ++run) {
                d.session.begin(osd::openPrintTagMode(pinkRequest(osc::TagProtection::Lock), fakeRandom, d.passwords), d.now);
                QVERIFY(d.until(State::Ask));
                if (tag->locked.empty()) {
                    QCOMPARE(d.session.view().question.id, "openprinttag-replace");
                    QVERIFY(d.session.view().question.text.render().find("; it stays.") != std::string::npos);
                    d.session.answer(true, d.now);
                    QVERIFY(d.until(State::Ask));
                }
                if (run == 1)
                    break;
                d.session.answer(true, d.now);
                QVERIFY(d.until(State::Failed));
                QCOMPARE(d.session.view().code, "lock_incomplete");
                d.session.leave(d.now);
                tag->lockRefused = -1;
            }
            QCOMPARE(d.session.view().question.id, "lock-permanent");
            const std::string text = d.session.view().question.text.render();
            QVERIFY2(text.find("it stays and is locked too.") != std::string::npos, text.c_str());
            QCOMPARE(text.find('\n' + link + "\n\n") != std::string::npos, uri);
            d.session.answer(true, d.now);
            QVERIFY(d.until(State::Done));
            QVERIFY(tag->locked.count(4));
            QVERIFY(tag->blocks[4] == block);
        }
    }
    // A long link is cut between characters
    const std::string start = "https://example.com/" + std::string(79, 'b');
    for (const char *end : {"\xC3\xA4", "cd"}) {
        Device d(Pn5180);
        const std::shared_ptr<fake::TagV> tag = fake::st25dv(256);
        FakeReaderV reader({tag});
        initializeBehind(tag.get(), "U", '\0' + start + end);
        d.place(&reader);
        d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
        QVERIFY(d.until(State::Ask));
        const std::string text = d.session.view().question.text.render();
        QVERIFY2(text.find('\n' + start + (*end == 'c' ? "c" : "") + "...\n") != std::string::npos, text.c_str());
    }
}

// Writing replaces a damaged aux region too
void TestDevice::openPrintTagAuxDamaged()
{
    Device d(Pn5180);
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    d.place(&reader);
    d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    d.session.leave(d.now);
    const auto record = [&] { return osc::opt::parseTag(memoryOf(*tag)); };
    const osc::opt::Record good = record();
    QVERIFY(good.hasAux());
    const int aux = good.payloadStart + good.aux.offset;
    QCOMPARE(aux % 4, 0);
    for (const uint8_t value : {0x00, 0xFF}) { // both no map
        tag->blocks[size_t(aux / 4)] = fake::Bytes(4, value);
        QVERIFY(record().hasMain());
        QVERIFY(!record().hasAux());
        d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
        QVERIFY(d.until(State::Ask));
        d.session.answer(true, d.now);
        QVERIFY(d.until(State::Done));
        QVERIFY(record().hasAux());
        QVERIFY(record().aux.section.entries.empty());
        d.session.leave(d.now);
    }
}

void TestDevice::openPrintTagUnusual()
{
    Device d(Pn5180);
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    d.place(&reader);
    d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    d.session.leave(d.now);

    // No end mark: no valid NDEF message
    QCOMPARE(tag->blocks[2][0] & 0x40, 0x40);
    tag->blocks[2][0] &= uint8_t(~0x40);
    d.noTag();
    QVERIFY(d.until(Tag::None));
    d.place(&reader);
    QVERIFY(d.until(Tag::Present));
    // Shown as what reading and writing find
    QCOMPARE(d.session.view().card.content, Content::OpenPrintTag);
    const int before = tag->writes;
    d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Ask); // never replaced unasked
    d.session.answer(false, d.now);
    QCOMPARE(tag->writes, before);

    // One lost answer does not hide the password
    tag->pointer = 40;
    tag->conditions = 0x02;
    for (const int lost : {1, 2}) {
        int left = lost;
        d.tag = [&](const QJsonObject &o) {
            const bool info = o.value(u"data"_s).toString().startsWith(u"AB"_s);
            return info && left-- > 0 ? error("write_failed") : reader.handle(o);
        };
        d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(d.session.view().reasons.size(), size_t(1));
        QVERIFY(QString::fromStdString(d.session.view().reasons.front().render()).contains(u"A password protects"_s));
        QCOMPARE(tag->writes, before);
        d.session.leave(d.now);
    }
    // Nor does it lock out a free tag
    tag->pointer = 0;
    tag->conditions = 0;
    int left = 1;
    d.tag = [&](const QJsonObject &o) {
        const bool info = o.value(u"data"_s).toString().startsWith(u"AB"_s);
        return info && left-- > 0 ? error("write_failed") : reader.handle(o);
    };
    d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Ask);
    d.session.answer(false, d.now);
    QCOMPARE(tag->writes, before);

    // Never an answer: unknown, so refused
    d.tag = [&](const QJsonObject &o) {
        return o.value(u"data"_s).toString().startsWith(u"AB"_s) ? error("write_failed") : reader.handle(o);
    };
    d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(d.session.view().reasons.size(), size_t(1));
    QVERIFY(QString::fromStdString(d.session.view().reasons.front().render()).contains(u"does not tell"_s));
    QCOMPARE(tag->writes, before);
    d.session.leave(d.now);

    // A used tag needs room for the UUID
    const std::shared_ptr<fake::TagV> small = fake::slix2();
    small->blocks.resize(28);
    FakeReaderV smallReader({small});
    d.place(&smallReader);
    osc::opt::Request request = pinkRequest();
    request.newInstanceUuid = osd::randomUuid({});
    d.session.begin(osd::openPrintTagMode(request, fakeRandom, d.passwords), d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    bool present = false;
    QVERIFY(!d.session.openPrintTagReasons(request, &present).empty());
    QVERIFY(present);
}

void TestDevice::openPrintTagNextTag()
{
    Device d(Pn5180);
    const std::shared_ptr<fake::TagV> a = fake::slix2Genuine(), b = fake::slix2();
    FakeReaderV first({a}), second({b});
    d.place(&first);
    d.session.begin(osd::openPrintTagMode(pinkRequest(), fakeRandom, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    const int once = a->writes;
    d.session.retry(d.now);
    d.run(3000);
    QCOMPARE(a->writes, once); // never the same tag twice
    QVERIFY(d.session.view().otherTag);
    d.place(&second);
    QVERIFY(d.until(State::Done));
    QVERIFY(b->writes > 0);
    QCOMPARE(a->writes, once);

    // Damaged data: the card says so
    d.session.leave(d.now);
    const osc::opt::Record good = osc::opt::parseTag([&] {
        osc::Bytes data;
        for (const fake::Bytes &block : b->blocks)
            data.append(reinterpret_cast<const char *>(block.data()), block.size());
        return data;
    }());
    const size_t at = size_t(good.payloadStart + good.main.offset);
    b->blocks[at / 4][at % 4] = 0xFF;
    d.noTag();
    QVERIFY(d.until(Tag::None));
    d.place(&second);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.content, Content::OpenPrintTag);
    QVERIFY(d.session.view().card.brand.empty());
    QVERIFY(!d.session.view().card.detail.isEmpty());
}

void TestDevice::sparedTag_data()
{
    QTest::addColumn<QString>("format");
    QTest::newRow("OpenSpool, NTAG") << u"ntag"_s;
    QTest::newRow("OpenSpool, Classic") << u"classic"_s;
    QTest::newRow("TigerTag") << u"tiger"_s;
    QTest::newRow("OpenPrintTag") << u"slix"_s;
}

// The tag its values come from
void TestDevice::sparedTag()
{
    QFETCH(QString, format);
    const bool classic = format == "classic"_L1, tiger = format == "tiger"_L1, slix = format == "slix"_L1;
    FakeNtag ntags[] = {FakeNtag(u"NTAG215"_s), FakeNtag(u"NTAG215"_s), FakeNtag(u"NTAG215"_s)};
    ntags[1].uid = u"04AABBCCDDEE80"_s;
    ntags[2].uid = u"04AABBCCDDEE81"_s;
    FakeClassic classics[] = {FakeClassic(64), FakeClassic(64), FakeClassic(64)};
    for (int i = 1; i < 3; ++i) {
        const char *uid = i == 1 ? "5A2B3C4D00" : "0A2B3C4D50"; // with its check byte
        classics[i].uid = QString::fromLatin1(uid).first(8);
        classics[i].memory.replace(0, 5, QByteArray::fromHex(uid));
    }
    const std::shared_ptr<fake::TagV> tagsV[] = {fake::slix2Genuine(), fake::slix2(), fake::st25dv()};
    FakeReaderV readers[] = {FakeReaderV({tagsV[0]}), FakeReaderV({tagsV[1]}), FakeReaderV({tagsV[2]})};

    Device d(slix ? Pn5180 : Rc522);
    const osd::View &view = d.session.view();
    const auto lay = [&](int i) {
        if (slix)
            d.place(&readers[i]);
        else if (classic)
            d.place(&classics[i]);
        else
            d.place(&ntags[i]);
    };
    const auto writesOf = [&](int i) {
        return slix ? tagsV[i]->writes : classic ? classics[i].blockWrites : ntags[i].writes;
    };
    const auto begin = [&](const std::string &spared) {
        d.session.spare(spared);
        d.session.begin(slix    ? osd::openPrintTagMode(pinkRequest(), fakeRandom, nullptr)
                        : tiger ? osd::tigerTagMode(tigerPla(), {"Generic PLA", "112233"}, nullptr)
                                : osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, nullptr), d.now);
    };
    const auto waits = [&](bool other, bool spared) {
        return view.state == State::Wait && view.otherTag == other && view.sparedTag == spared;
    };
    // Has data as from any program
    lay(0);
    begin({});
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(view.state, State::Done);
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    const std::string uid = view.card.uid;
    const int before = writesOf(0);
    QVERIFY(before > 0 && !uid.empty());

    // Still there: told at once, then given up
    begin(uid);
    QVERIFY(waits(true, true));
    d.run(5000);
    QVERIFY(waits(true, true));
    const long long start = d.now;
    QVERIFY(d.until(State::None));
    QVERIFY(d.now - start < 62000);
    QCOMPARE(writesOf(0), before);
    QVERIFY(d.session.spared().empty());
    QCOMPARE(d.claims, d.releases);

    // Lifted before, then laid on again and again
    d.noTag();
    d.run(3000);
    begin(uid);
    QVERIFY(waits(false, false));
    for (int i = 0; i < 3; ++i) {
        lay(0);
        QVERIFY(d.until([&] { return waits(true, true); }));
        d.run(1500);
        QVERIFY(waits(true, true));
        d.noTag();
        QVERIFY(d.until([&] { return waits(false, false); }));
        d.run(1500);
    }
    QCOMPARE(writesOf(0), before);

    // Another one is written, without a tap
    lay(1);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(view.state, State::Done);
    const int once = writesOf(1);
    QVERIFY(once > 0);
    // Next tag: neither this one nor the first
    d.session.retry(d.now);
    QVERIFY(waits(true, false));
    lay(0);
    QVERIFY(d.until([&] { return waits(true, true); }));
    d.run(1500);
    lay(1);
    QVERIFY(d.until([&] { return waits(true, false); }));
    d.run(1500);
    QCOMPARE(writesOf(1), once);
    lay(2);
    QVERIFY(d.until([&] { return ended(d); }));
    QCOMPARE(view.state, State::Done);
    QVERIFY(writesOf(2) > 0);

    // The result ends with it: nothing written
    d.run(2000);
    lay(0);
    QVERIFY(d.until(State::None));
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(writesOf(0), before);
    // On purpose as ever
    begin({});
    QVERIFY(d.until([&] { return ended(d); }));
    if (view.state == State::Ask) {
        d.session.answer(true, d.now);
        QVERIFY(d.until([&] { return ended(d); }));
    }
    QCOMPARE(view.state, State::Done);
    QCOMPARE(d.claims, d.releases);
}

// "Try again" takes any tag but this one
// Some tags count wrong passwords and lock themselves
void TestDevice::sparedTagPassword()
{
    Device d;
    Saved saved(&d);
    FakeNtag source(u"NTAG215"_s), next(u"NTAG215"_s);
    writeOpenSpool(&source);
    source.pwd = QByteArray::fromHex("A1B2C3D4"); // of another program
    source.auth0 = 4;
    source.access = 3;
    next.uid = u"04AABBCCDDEE80"_s;
    int tries = 0;
    const auto lay = [&](FakeNtag *tag) {
        d.tag = [&tries, tag](const QJsonObject &o) {
            tries += o.contains(u"pwd"_s);
            return tag->handle(o);
        };
    };
    const osd::View &view = d.session.view();
    lay(&source);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(tries, 0);
    d.noTag();
    d.run(2000);
    d.session.spare(source.uid.toStdString());
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Password, d.passwords, "Shelf"), d.now);
    for (int i = 0; i < 5; ++i) {
        lay(&source);
        QVERIFY(d.until([&] { return view.state == State::Wait && view.sparedTag; }));
        d.run(1500);
        d.noTag();
        d.run(1500);
    }
    QCOMPARE(tries, 0);
    lay(&next);
    QVERIFY(d.until(State::Done));
}

void TestDevice::sparedTagAgain()
{
    Device d;
    const osd::View &view = d.session.view();
    FakeNtag source(u"NTAG215"_s), locked(u"NTAG215"_s);
    writeOpenSpool(&source);
    locked.uid = u"04AABBCCDDEE80"_s;
    locked.lock = QByteArray::fromHex("FFFFFF0FBD");
    const std::string uid = source.uid.toStdString();
    const auto begin = [&] {
        d.session.spare(uid);
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, nullptr), d.now);
    };
    const auto waits = [&] { return view.state == State::Wait && view.otherTag && view.sparedTag; };
    // Refused, swapped before the tap
    d.place(&locked);
    begin();
    QVERIFY(d.until(State::Refused));
    d.place(&source);
    d.run(2000);
    QCOMPARE(view.state, State::Refused);
    d.session.retry(d.now);
    QVERIFY(waits());
    // No other one while it runs
    d.session.spare({});
    QCOMPARE(d.session.spared(), uid);
    d.run(3000);
    QVERIFY(waits());
    // Another one is lost while writing
    FakeClassic classic(64);
    int left = 2;
    d.tag = [&](const QJsonObject &o) {
        return o.value(u"cmd"_s) == "mfcwrite"_L1 && left-- <= 0 ? error("tag_lost") : classic.handle(o);
    };
    QVERIFY(d.until(State::Failed));
    d.place(&source);
    d.session.retry(d.now);
    QVERIFY(d.until(waits));
    // The reader fails while it lies there
    int failures = 6;
    d.tag = [&](const QJsonObject &o) { return failures-- > 0 ? error("busy") : source.handle(o); };
    d.run(5000);
    d.session.leave(d.now);
    QVERIFY(d.session.spared().empty() && !view.sparedTag);
    QVERIFY(d.until(Tag::Present));
    // Nothing starts while the PC reads
    d.pc = true;
    begin();
    QCOMPARE(view.state, State::Failed);
    d.pc = false;
    d.session.retry(d.now);
    QVERIFY(d.until(waits));
    d.session.leave(d.now);
    // Nor is it reset with another one
    QVERIFY(d.until(Tag::Present));
    d.session.spare(uid);
    d.session.begin(osd::resetMode({}, nullptr), d.now);
    d.run(3000);
    QVERIFY(waits());
    d.session.leave(d.now);
    QCOMPARE(source.writes, 0);
    QCOMPARE(d.claims, d.releases);
    // Without it the same tag is asked for
    d.session.begin(osd::resetMode({}, nullptr), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.leave(d.now);
}

namespace {

// Read, write, privacy, destroy; empty: not all equal
osc::Bytes passwordOf(const fake::TagV &tag)
{
    const fake::Bytes &first = tag.passwords.at(0x01);
    for (const uint8_t id : {0x02, 0x04, 0x08}) {
        if (tag.passwords.at(id) != first)
            return {};
    }
    return {first.begin(), first.end()};
}

bool isFactory(const fake::TagV &tag)
{
    return tag.passwords == fake::TagV({0xE0, 0x04, 0, 0, 0, 0, 0, 0}, fake::TagV::Kind::Slix2, 1).passwords;
}

} // namespace

void TestDevice::openPrintTagPassword()
{
    Device d(Pn5180);
    Saved saved(&d);
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    d.place(&reader);
    const auto write = [&](osc::TagProtection protection, const std::string &name) {
        d.session.leave(d.now);
        d.session.begin(osd::openPrintTagMode(pinkRequest(protection), fakeRandom, d.passwords, name), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
    };
    const auto message = [&] { return d.session.view().message.render(); };
    std::string uid;
    // New, the same again, another one
    for (const std::string name : {"Shelf", "Shelf", "Box"}) {
        write(osc::TagProtection::Password, name);
        if (d.session.view().state == State::Ask) {
            QCOMPARE(d.session.view().question.id, "openprinttag-replace");
            QVERIFY(d.session.view().question.text.render().find("password") == std::string::npos);
            d.session.answer(true, d.now);
            QVERIFY(d.until([&] { return ended(d); }));
        }
        QVERIFY2(d.session.view().state == State::Done, message().c_str());
        QVERIFY2(message().find("protected with password \"" + name + "\" (saved)") != std::string::npos, message().c_str());
        QVERIFY2(message().find("Only this device has the password “" + name + "”") != std::string::npos, message().c_str());
        QVERIFY2(message().find("Warning") == std::string::npos, message().c_str());
        QVERIFY(!saved.passwords.isOpen());
        QCOMPARE(passwordOf(*tag), saved.digits(name).substr(0, 4));
        QCOMPARE(tag->conditions, uint8_t(0x02));
        QCOMPARE(tag->pointer, osc::opt::parseTag(memoryOf(*tag)).aux.offset > 0
                                   ? (osc::opt::parseTag(memoryOf(*tag)).payloadStart
                                      + osc::opt::parseTag(memoryOf(*tag)).aux.offset) / 4 : -1);
        QCOMPARE(osc::opt::textAt(mainOf(*tag), "write_protection"), "protect_page_unlockable");
        uid = osc::toHex(osc::Bytes(tag->uid.rbegin(), tag->uid.rend()));
        QCOMPARE(saved.links(uid), name);
    }
    // The form knows it, too
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    QVERIFY(!saved.passwords.isOpen());
    bool present = false;
    for (const osc::TagProtection p : {osc::TagProtection::None, osc::TagProtection::Password, osc::TagProtection::Lock})
        QVERIFY(d.session.openPrintTagReasons(pinkRequest(p), &present).empty());
    QVERIFY(present);
    // Exported: no note any more
    saved.passwords.open();
    saved.passwords.setBackedUp();
    saved.passwords.close();
    write(osc::TagProtection::Password, "Box");
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QVERIFY(message().find("Only this device") == std::string::npos);
    // None asks first
    const int before = tag->writes, others = tag->others;
    write(osc::TagProtection::None, {});
    QCOMPARE(d.session.view().state, State::Ask);
    QCOMPARE(d.session.view().question.id, "openprinttag-replace");
    QVERIFY(d.session.view().question.text.render().rfind("A password protects this tag.", 0) == 0);
    d.session.answer(false, d.now);
    QCOMPARE(d.session.view().state, State::None);
    QVERIFY(!saved.passwords.isOpen());
    QCOMPARE(tag->writes, before);
    QCOMPARE(tag->others, others);
    write(osc::TagProtection::None, {});
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QVERIFY2(d.session.view().state == State::Done, message().c_str());
    QVERIFY(message().find("password") == std::string::npos);
    QVERIFY(isFactory(*tag));
    QCOMPARE(tag->conditions, uint8_t(0));
    QCOMPARE(saved.links(uid), std::string());
    QVERIFY(!saved.passwords.isOpen());
    // Protected, but nothing on it: own question
    write(osc::TagProtection::Password, "Shelf");
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    for (fake::Bytes &block : tag->blocks)
        block.assign(4, 0);
    write(osc::TagProtection::None, {});
    QCOMPARE(d.session.view().question.id, "protection-remove");
    d.session.answer(false, d.now);
    QCOMPARE(d.session.view().state, State::None);
    QVERIFY(!saved.passwords.isOpen());
    write(osc::TagProtection::None, {});
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QVERIFY(isFactory(*tag));
    // Lock uses the saved one
    write(osc::TagProtection::Password, "Shelf");
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    write(osc::TagProtection::Lock, {});
    QCOMPARE(d.session.view().question.id, "openprinttag-replace");
    QVERIFY(d.session.view().question.text.render().find("password") == std::string::npos);
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return d.session.view().question.id == "lock-permanent"; }));
    d.session.answer(true, d.now);
    QVERIFY(d.until([&] { return ended(d); }));
    QVERIFY2(d.session.view().state == State::Done, message().c_str());
    QVERIFY(!tag->locked.empty());
    QCOMPARE(d.claims, d.releases);
}

void TestDevice::openPrintTagPasswordRefused()
{
    Device d(Pn5180);
    Saved saved(&d);
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    d.place(&reader);
    const auto write = [&](osc::TagProtection protection, const std::string &name) {
        d.session.leave(d.now);
        d.session.begin(osd::openPrintTagMode(pinkRequest(protection), fakeRandom, d.passwords, name), d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        if (d.session.view().state == State::Ask) {
            d.session.answer(true, d.now);
            QVERIFY(d.until([&] { return ended(d); }));
        }
    };
    const auto reason = [&] {
        return d.session.view().reasons.empty() ? std::string() : d.session.view().reasons.back().render();
    };
    // Only saved ones
    write(osc::TagProtection::Password, "Strange");
    QCOMPARE(d.session.view().code, SP_ERR_INVALID_ARGUMENT);
    QCOMPARE(tag->writes, 0);
    write(osc::TagProtection::Password, "Shelf");
    QCOMPARE(d.session.view().state, State::Done);
    const std::map<uint8_t, fake::Bytes> digits = tag->passwords;

    // Without the card: refused with the reason
    const std::string noCard = "No microSD card found. Insert a card formatted with FAT32.";
    saved.card.state = osd::Storage::State::NoCard;
    const int writes = tag->writes, others = tag->others;
    d.session.leave(d.now);
    d.noTag();
    QVERIFY(d.until(Tag::None));
    d.place(&reader);
    QVERIFY(d.until(Tag::Present));
    bool present = false;
    std::vector<osc::Text> reasons =
        d.session.openPrintTagReasons(pinkRequest(osc::TagProtection::None), &present);
    QCOMPARE(reasons.size(), size_t(2));
    QCOMPARE(reasons.back().render(), noCard);
    for (const osc::TagProtection p : {osc::TagProtection::None, osc::TagProtection::Lock}) {
        write(p, {});
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(reason(), noCard);
    }
    write(osc::TagProtection::Password, "Shelf");
    QCOMPARE(d.session.view().code, SP_ERR_INVALID_ARGUMENT);
    QCOMPARE(d.session.view().message.render(), noCard);
    saved.card.state = osd::Storage::State::Ready;

    // Changed elsewhere, not saved here
    for (auto &[id, password] : tag->passwords)
        password = {1, 2, 3, uint8_t(id)};
    const std::vector<fake::Bytes> blocks = tag->blocks;
    for (const char *name : {"", "Box"}) {
        write(*name ? osc::TagProtection::Password : osc::TagProtection::None, name);
        QCOMPARE(d.session.view().state, State::Failed);
        QCOMPARE(d.session.view().code, "password_needed");
        QVERIFY(!saved.passwords.isOpen());
        QCOMPARE(tag->writes, writes);
        QVERIFY(tag->blocks == blocks);
        QCOMPARE(tag->pointer > 0, true);
    }
    // No link: refused without a try
    saved.passwords.open();
    saved.passwords.clearUid(osc::toHex(osc::Bytes(tag->uid.rbegin(), tag->uid.rend())));
    saved.passwords.close();
    const int tried = tag->others;
    QVERIFY(tried > others);
    const auto refused = [&] {
        for (const osc::TagProtection p : {osc::TagProtection::None, osc::TagProtection::Lock}) {
            write(p, {});
            QCOMPARE(d.session.view().state, State::Refused);
            QCOMPARE(d.session.view().reasons.size(), size_t(1));
            QCOMPARE(reason(), "A password protects the tag, and OmniSpool does not know it.");
        }
        QCOMPARE(tag->others, tried);
        QCOMPARE(tag->writes, writes);
        d.session.leave(d.now);
        d.noTag();
        QVERIFY(d.until(Tag::None));
        d.place(&reader);
        QVERIFY(d.until(Tag::Present));
        QCOMPARE(d.session.openPrintTagReasons(pinkRequest(osc::TagProtection::None), &present).size(), size_t(1));
        // The chosen one may still fit
        QVERIFY(d.session.openPrintTagReasons(pinkRequest(osc::TagProtection::Password), &present).empty());
    };
    refused();
    // A device without saved passwords
    d.passwords = nullptr;
    refused();
    write(osc::TagProtection::Password, "Shelf");
    QCOMPARE(d.session.view().code, SP_ERR_INVALID_ARGUMENT);

    // The new password cannot be noted: nothing written
    d.passwords = &saved.passwords;
    tag->passwords = digits;
    saved.vault.full = true;
    write(osc::TagProtection::Password, "Shelf");
    QCOMPARE(d.session.view().code, "save_failed");
    QVERIFY(d.session.view().message.render().find('\n') != std::string::npos);
    QCOMPARE(tag->writes, writes);
    QVERIFY(tag->passwords == digits);
    QVERIFY(!saved.passwords.isOpen());
}

void TestDevice::resetNfcV()
{
    using osc::TagProtection;
    Device d(Pn5180);
    Saved saved(&d);
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    const std::string uid = osc::toHex(osc::Bytes(tag->uid.rbegin(), tag->uid.rend()));
    const auto place = [&]() -> const osd::Card & {
        d.session.leave(d.now);
        d.noTag();
        d.until(Tag::None);
        d.place(&reader);
        d.until(Tag::Present);
        return d.session.view().card;
    };
    const auto write = [&](TagProtection protection) {
        d.session.leave(d.now);
        d.session.begin(osd::openPrintTagMode(pinkRequest(protection), fakeRandom, d.passwords, "Shelf"), d.now);
        d.until([&] { return ended(d); });
        while (d.session.view().state == State::Ask) {
            d.session.answer(true, d.now);
            d.until([&] { return ended(d); });
        }
        QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
    };
    const auto reset = [&](bool yes) {
        d.session.leave(d.now);
        d.session.begin(osd::resetMode(uid, d.passwords), d.now);
        d.until([&] { return ended(d); });
        if (d.session.view().state != State::Ask)
            return;
        QCOMPARE(d.session.view().question.id, "reset");
        d.session.answer(yes, d.now);
        d.until([&] { return ended(d) || d.session.view().state == State::None; });
    };
    const auto isBlank = [&] {
        return std::all_of(tag->blocks.begin(), tag->blocks.end(), [](const fake::Bytes &b) { return b == fake::Bytes(4, 0); });
    };
    // Without a password
    const osd::Card *card = &place();
    QVERIFY(card->canReset);
    write(TagProtection::None);
    card = &place();
    QVERIFY(card->canReset && card->resetBlockers.empty() && !card->needsPassword);
    QVERIFY(card->protection == TagProtection::None);
    reset(true);
    QCOMPARE(d.session.view().state, State::Done);
    QCOMPARE(d.session.view().message.render(), ""); // "Done" says it
    QVERIFY(isBlank());

    // With a saved one
    write(TagProtection::Password);
    card = &place();
    QVERIFY(card->canReset && card->resetBlockers.empty() && !card->needsPassword);
    QVERIFY(card->protection == TagProtection::Password);
    const std::vector<fake::Bytes> blocks = tag->blocks;
    reset(false);
    QCOMPARE(d.session.view().state, State::None);
    QVERIFY(tag->blocks == blocks);
    QVERIFY(!saved.passwords.isOpen());
    reset(true);
    QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
    QVERIFY(isBlank());
    QVERIFY(isFactory(*tag));
    QCOMPARE(tag->conditions, uint8_t(0));
    QCOMPARE(saved.links(uid), std::string());
    QVERIFY(!saved.passwords.isOpen());

    // An unknown password stays: told
    QVERIFY(d.session.view().caution.isEmpty());
    write(TagProtection::None);
    const auto factory = tag->passwords;
    for (auto &[id, password] : tag->passwords)
        password = {1, 2, 3, uint8_t(id)};
    saved.passwords.open();
    saved.passwords.setForUid(uid, "Shelf");
    saved.passwords.close();
    reset(true);
    QCOMPARE(d.session.view().state, State::Done);
    QVERIFY(isBlank());
    QCOMPARE(d.session.view().caution.render(), "The old password of the tag could not be removed.");
    tag->passwords = factory;
    reset(true);
    QCOMPARE(d.session.view().state, State::Done);
    QVERIFY(d.session.view().caution.isEmpty());

    // Not saved, or its card is missing
    write(TagProtection::Password);
    const int writes = tag->writes, others = tag->others;
    const auto refused = [&](const std::string &reason, size_t count) {
        card = &place();
        QVERIFY(!card->canReset && card->needsPassword);
        QCOMPARE(card->resetBlockers.size(), count);
        QCOMPARE(card->resetBlockers.back().render(), reason);
        reset(true);
        QCOMPARE(d.session.view().state, State::Refused);
        QCOMPARE(d.session.view().reasons.size(), count);
        QCOMPARE(d.session.view().reasons.back().render(), reason);
        QVERIFY(d.session.view().resetUid.empty());
        QCOMPARE(tag->writes, writes);
        QCOMPARE(tag->others, others);
        QVERIFY(!saved.passwords.isOpen());
    };
    saved.card.state = osd::Storage::State::NoCard;
    refused("No microSD card found. Insert a card formatted with FAT32.", 2);
    saved.card.state = osd::Storage::State::Ready;
    saved.passwords.open();
    saved.passwords.clearUid(uid);
    saved.passwords.close();
    refused("A password protects the tag, and OmniSpool does not know it.", 1);
    d.passwords = nullptr;
    refused("A password protects the tag, and OmniSpool does not know it.", 1);
    d.passwords = &saved.passwords;

    // The hint fits the tag
    QCOMPARE(d.session.view().keepHint.render(), osc::gate::keepTagHint(false).render());

    // Locked for good
    saved.passwords.open();
    saved.passwords.setForUid(uid, "Shelf");
    saved.passwords.close();
    write(TagProtection::Lock);
    card = &place();
    QVERIFY(card->protection == TagProtection::Lock);
    QVERIFY(!card->canReset && !card->needsPassword);
    QCOMPARE(card->resetBlockers.size(), size_t(1));
    QCOMPARE(card->resetBlockers[0].render(), "The tag is locked for good.");
    QCOMPARE(d.claims, d.releases);
}

// The next write finds the right saved one
void TestDevice::openPrintTagPasswordStopped()
{
    Device d(Pn5180);
    Saved saved(&d);
    const std::shared_ptr<fake::TagV> first = fake::slix2Genuine();
    const std::string uid = osc::toHex(osc::Bytes(first->uid.rbegin(), first->uid.rend()));
    FakeReaderV reader({first});
    d.place(&reader);
    const auto write = [&](const std::string &name) {
        d.session.leave(d.now);
        d.session.begin(osd::openPrintTagMode(pinkRequest(osc::TagProtection::Password), fakeRandom, d.passwords, name),
                        d.now);
        QVERIFY(d.until([&] { return ended(d); }));
        if (d.session.view().state == State::Ask) {
            d.session.answer(true, d.now);
            QVERIFY(d.until([&] { return ended(d); }));
        }
    };
    write("Shelf");
    QCOMPARE(d.session.view().state, State::Done);
    const fake::TagV before = *first;
    const osc::Bytes box = saved.digits("Box").substr(0, 4);
    int stops = 0, mixed = 0;
    // A command's answer is lost, done or not
    for (const bool done : {false, true}) {
        for (int at = 0;; ++at) {
            *first = before;
            saved.passwords.open();
            saved.passwords.setForUid(uid, "Shelf");
            saved.passwords.close();
            int count = 0;
            bool hit = false;
            d.tag = [&](const QJsonObject &o) {
                if (o.value(u"cmd"_s) != u"i15xfer"_s || d.session.view().state != State::Write || count++ != at)
                    return reader.handle(o);
                hit = true;
                if (done)
                    reader.handle(o);
                first->mute = true; // until the field goes off
                return error("tag_lost");
            };
            write("Box");
            d.tag = [&](const QJsonObject &o) { return reader.handle(o); };
            if (!hit)
                break;
            ++stops;
            mixed += passwordOf(*first).empty();
            QVERIFY(!saved.passwords.isOpen());
            first->mute = false;
            write("Box");
            const std::string text = d.session.view().message.render() + " at " + std::to_string(at);
            QVERIFY2(d.session.view().state == State::Done, text.c_str());
            QVERIFY2(passwordOf(*first) == box, text.c_str());
            QCOMPARE(first->conditions, uint8_t(0x02));
            QCOMPARE(saved.links(uid), "Box");
        }
    }
    QVERIFY(stops > 40);
    QVERIFY(mixed > 4);
}

void TestDevice::nfcVReader()
{
    for (const char *chip : {Rc522, Pn532, Pn5180}) {
        Device d(chip);
        QVERIFY(d.until(Tag::None));
        QCOMPARE(d.session.view().nfcV, chip == Pn5180);
        QCOMPARE(d.session.view().fullRaw, chip != Pn5180);
        bool present = true;
        d.session.openPrintTagReasons(pinkRequest(), &present);
        QVERIFY(!present);
    }
}

// Only for what happens on the screens
void TestDevice::tones()
{
    Device d;
    std::vector<int> played;
    // Running sound: 100 on, -100 off
    osd::Sounds sounds([&](int tone, int) { played.push_back(tone); },
                       [&](int sound, int) { played.push_back(sound ? 100 : -100); });
    const auto run = [&](int ms) {
        for (const long long end = d.now + ms; d.now < end;) {
            d.turn();
            sounds.tick(d.session.view(), d.now, 0);
        }
        return std::exchange(played, {});
    };
    using Tones = std::vector<int>;
    FakeNtag a(u"NTAG215"_s), b(u"NTAG215"_s);
    b.uid = u"04AABBCCDDEE80"_s;
    writeOpenSpool(&a);
    writeOpenSpool(&b);
    QCOMPARE(run(3000), Tones());
    d.place(&a);
    QCOMPARE(run(5000), Tones{1});
    QCOMPARE(run(5000), Tones());
    // The PC uses another tag; then the screens
    d.pc = true;
    run(1000);
    const unsigned placed = d.session.view().placed;
    d.place(&b);
    run(1000);
    d.pc = false;
    QCOMPARE(run(5000), Tones());
    QCOMPARE(d.session.view().placed, placed + 1); // wakes the display
    d.place(&a);
    QCOMPARE(run(5000), Tones{1});
    // A process waits for a tag
    d.noTag();
    QCOMPARE(run(5000), Tones());
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QCOMPARE(run(5000), Tones());
    d.place(&a);
    QCOMPARE(run(5000), (Tones{100, 1, -100, 4}));
    d.tag = [&](const QJsonObject &o) { d.now += 300; return a.handle(o); };
    d.session.answer(true, d.now);
    QCOMPARE(run(5000), (Tones{100, -100, 2}));
    d.place(&a);
    d.session.leave(d.now);
    run(5000);
    // It lies there already: only the question
    writeOpenSpool(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QCOMPARE(run(5000), (Tones{100, -100, 4}));
    d.session.leave(d.now);
    run(5000);
    // The same error at once again
    d.pc = true;
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    QCOMPARE(run(100), Tones{3});
    d.session.retry(d.now);
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(run(100), Tones{3});
}

// One tone each time a tag is placed
void TestDevice::placedOnce()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    QVERIFY(d.until(Tag::None));
    const unsigned laid = d.session.view().laid;
    // Left while it checks
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    d.run(3000);
    QCOMPARE(d.session.view().laid, laid);
    writeOpenSpool(&a);
    d.place(&a);
    QVERIFY(d.until(State::Check));
    QCOMPARE(d.session.view().laid, laid + 1);
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    d.run(3000);
    QCOMPARE(d.session.view().laid, laid + 1);
    d.noTag();
    QVERIFY(d.until(Tag::None));
    d.place(&a);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().laid, laid + 2);
    // The one just written once more
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, d.passwords), d.now);
    QVERIFY(d.until(State::Done));
    d.session.retry(d.now);
    d.run(2000);
    d.noTag();
    d.run(2000);
    QCOMPARE(d.session.view().laid, laid + 2);
    d.place(&a);
    d.run(3000);
    QCOMPARE(d.session.view().state, State::Wait);
    QCOMPARE(d.session.view().laid, laid + 3);
}

// Lifted to answer: while the reader waits itself
void TestDevice::returnsAfterQuestion()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.lines.clear();
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(d.lines.first().value(u"cmd"_s).toString(), u"select"_s);
    for (const QJsonObject &o : std::as_const(d.lines)) // the default is as long
        QCOMPARE(o.value(u"timeout"_s).toInt(10000), 10000);
    // Another tag instead: refused
    FakeNtag b(u"NTAG215"_s), c(u"NTAG215"_s);
    c.uid = u"04AABBCCDDEE80"_s;
    b.uid = u"04AABBCCDDEE11"_s;
    d.session.leave(d.now);
    d.place(&b);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock, d.passwords), d.now);
    QVERIFY(d.until(State::Ask));
    d.place(&c);
    d.session.answer(true, d.now);
    QVERIFY(d.until(State::Failed));
    QCOMPARE(d.session.view().code, "tag_mismatch");
}

void TestDevice::slipsWhileWriting_data()
{
    QTest::addColumn<int>("mode");
    QTest::addColumn<bool>("answers"); // half an answer before
    for (const bool answers : {false, true}) {
        const char *how = answers ? "lost" : "away";
        QTest::addRow("reset, %s", how) << 0 << answers;
        QTest::addRow("OpenSpool, Classic, %s", how) << 1 << answers;
        QTest::addRow("OpenSpool, NTAG, %s", how) << 2 << answers;
        QTest::addRow("clone, %s", how) << 3 << answers;
    }
}

// The spool moves in the hand
void TestDevice::slipsWhileWriting()
{
    QFETCH(int, mode);
    QFETCH(bool, answers);
    // Away before one command, for so long
    const auto process = [mode, answers](int slipAt, int awayMs, QString *slipped) {
        Device d;
        FakeClassic a(64);
        FakeNtag b(u"NTAG215"_s);
        a.block0Writable = mode == 3;
        if (mode == 0)
            writeOpenSpool(&a);
        long long back = 0;
        int n = 0;
        d.tag = [&](const QJsonObject &o) {
            if (d.session.view().state == State::Write && n++ == slipAt) {
                back = d.now + awayMs;
                *slipped = o.value(u"cmd"_s).toString();
                if (answers && *slipped != "select"_L1)
                    return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}, {u"block"_s, o.value(u"block"_s)}};
            }
            const int wait = std::min(o.value(u"timeout"_s).toInt(osc::Splitter::TagWaitMs), osd::Reader::SearchMs);
            if (d.now + wait < back) {
                d.now += wait;
                return error("no_tag");
            }
            d.now = std::max(d.now, back);
            return mode == 2 ? b.handle(o) : a.handle(o);
        };
        if (mode == 3) {
            const FakeClassic original = bambuTag("5A2B3C4D");
            d.session.begin(osd::bambuCloneMode({"5A2B3C4D", corebridge::toBytes(original.memory)}, corebridge::hmacSha256,
                                                [&d] { return d.session.readerInfo(); }, nullptr, false, {}), d.now);
        } else {
            d.session.begin(mode == 0 ? osd::resetMode({}, nullptr)
                                      : osd::openSpoolMode(openSpoolData(), osc::TagProtection::None, nullptr), d.now);
        }
        while (d.until([&] { return ended(d); }) && d.session.view().state == State::Ask)
            d.session.answer(true, d.now);
        return std::tuple(d.session.view().state, n, QString::fromStdString(d.session.view().message.render()));
    };
    QString slipped;
    const auto [state, commands, done] = process(-1, 0, &slipped);
    QCOMPARE(state, State::Done);
    QVERIFY(commands > 3);
    bool searches = false;
    for (int k = 0; k < commands; ++k) {
        const auto [end, sent, text] = process(k, 4500, &slipped);
        QVERIFY2(end == State::Done, qPrintable(QString::number(k) + u' ' + slipped + u' ' + text));
        searches = searches || slipped == "select"_L1;
    }
    QCOMPARE(searches, mode != 0);
    // Not for ever
    QCOMPARE(std::get<0>(process(1, 1000000, &slipped)), State::Failed);
}

// Told once each time, never for short gaps
void TestDevice::contactLost()
{
    Device d;
    FakeClassic a(64);
    writeOpenSpool(&a);
    const auto &view = d.session.view();
    QVERIFY(d.until(Tag::None));
    // The reader part tells how long it searches
    const auto lost = [&](int ms) {
        d.session.searches(ms, d.now);
        return view.lost;
    };
    QVERIFY(!lost(5000)); // start screen
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    d.now += 5000;
    QCOMPARE(view.state, State::Wait);
    QVERIFY(!lost(10000)); // no contact yet
    d.place(&a);
    QVERIFY(d.until(State::Check));
    QVERIFY(!lost(10001)); // of the time before
    d.now += 1000;
    QVERIFY(!lost(0));
    unsigned revision = d.session.revision();
    QVERIFY(!lost(499));
    QCOMPARE(d.session.revision(), revision);
    QVERIFY(lost(500));
    QCOMPARE(d.session.revision(), ++revision);
    QVERIFY(lost(9000));
    QCOMPARE(d.session.revision(), revision);
    QVERIFY(!lost(0));
    QCOMPARE(d.session.revision(), ++revision);
    // Away while it reads: still the same process
    d.noTag();
    d.run(20000);
    QCOMPARE(view.state, State::Check);
    QVERIFY(lost(20000));
    d.place(&a);
    QVERIFY(d.until(State::Ask));
    QVERIFY(!lost(0));
    d.now += 5000;
    QVERIFY(!lost(5000)); // may be lifted to answer
    d.session.answer(true, d.now);
    QCOMPARE(view.state, State::Write);
    d.now += 400;
    QVERIFY(!lost(5400));
    d.now += 100;
    QVERIFY(lost(5500));
    QVERIFY(!lost(0));
    QVERIFY(d.until(State::Done));
    d.now += 5000;
    QVERIFY(!lost(5000));
    // Laid down late, then away: a minute again
    d.session.leave(d.now);
    d.noTag();
    writeOpenSpool(&a);
    d.session.begin(osd::resetMode({}, d.passwords), d.now);
    d.run(58000);
    d.place(&a);
    QVERIFY(d.until(State::Check));
    d.noTag();
    d.run(10000);
    QCOMPARE(view.state, State::Check);
    const long long start = d.now;
    QVERIFY(d.until(State::Failed));
    QVERIFY(d.now - start < 62000);
    QCOMPARE(d.claims, d.releases);
}

// The PC gets an answer between two searches
void TestDevice::waitsInParts()
{
    for (const bool writing : {false, true}) {
        for (const int awayMs : {9000, 14000}) {
            Device d;
            FakeClassic a(64);
            writeOpenSpool(&a);
            d.place(&a);
            d.session.begin(osd::resetMode({}, d.passwords), d.now);
            QVERIFY(d.until(State::Ask));
            long long back = 0;
            int searches = 0;
            d.tag = [&](const QJsonObject &o) {
                // Lifted at the question, or after three writes
                const bool lifts = !writing || (o.value(u"cmd"_s) == "mfcwrite"_L1 && a.writes == 3);
                if (!back && lifts)
                    back = d.now + awayMs;
                if (d.now >= back)
                    return a.handle(o);
                ++searches;
                d.now += std::min(o.value(u"timeout"_s).toInt(osc::Splitter::TagWaitMs), osd::Reader::SearchMs);
                return error("no_tag");
            };
            d.session.answer(true, d.now);
            QVERIFY(d.until([&] { return ended(d); }));
            const bool inTime = awayMs < osc::Splitter::TagWaitMs;
            QCOMPARE(d.session.view().state, inTime ? State::Done : State::Failed);
            QVERIFY(searches >= 9);
            QCOMPARE(a.writes > 0, writing || inTime);
            QCOMPARE(d.claims, d.releases);
        }
    }
}

void TestDevice::arbiter()
{
    osd::Arbiter a;
    QVERIFY(!a.isPcActive(0));
    QVERIFY(a.admitScreens(0));
    a.pcDone(100); // nothing was running
    QVERIFY(!a.isPcActive(100));
    // PC first
    QVERIFY(a.admitPc());
    QVERIFY(a.isPcActive(100000)); // a long command
    QVERIFY(!a.admitScreens(100000));
    QVERIFY(!a.claim(100000));
    a.pcDone(100000);
    QVERIFY(!a.claim(100000 + osd::Arbiter::HoldMs - 1));
    QVERIFY(a.claim(100000 + osd::Arbiter::HoldMs));
    // Screens first
    QVERIFY(!a.claim(200000));
    QVERIFY(!a.admitPc());
    a.pcDone(200000); // the refused command
    QVERIFY(!a.isPcActive(200000));
    QVERIFY(a.admitScreens(200000));
    a.release();
    QVERIFY(a.admitPc());
}

QTEST_GUILESS_MAIN(TestDevice)
#include "tst_device.moc"

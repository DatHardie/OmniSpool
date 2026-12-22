#include "fakedevice.h"

#include <OsdArbiter.h>
#include <OsdFilament.h>

#include <memory>

using namespace Qt::StringLiterals;
using namespace fakedevice;

namespace {

using Tag = osd::View::Tag;
using State = osd::View::State;
using Content = osc::taganalysis::Content;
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
    void lyingTagOnlyRead();
    void failedAnalysisNotRepeated();
    void movingTag();
    void shortWaitForReads();
    void pcUsesReader();
    void busyReply();
    void silentReader();
    void resetNtag();
    void resetClassic();
    void resetDeclined();
    void resetRefused();
    void resetOtherTag();
    void refusedTagNotAgain();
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
    void pickColor();
    void pickOwn();
    void sizeAndHint();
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
    QCOMPARE(d.session.view().chip, "MFRC522");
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
    QVERIFY(d.session.view().chip.empty());
    d.run(10000);
    QCOMPARE(d.session.view().tag, Tag::NoReader);
    // Not faster than every three seconds
    QVERIFY2(d.commands.size() <= 6, qPrintable(d.commands.join(u' ')));
    d.chip = Pn532;
    QVERIFY(d.until(Tag::None));
    QCOMPARE(d.session.view().chip, "PN532");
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
    for (const char *reader : {Rc522, Pn532}) {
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
    Device d(R"({"chip":"PN5180","ver":"41","rf":["14a","15693"],"raw":["crc"],"bus":"spi"})");
    const std::shared_ptr<fake::TagV> tag = fake::slix2();
    FakeReaderV reader({tag});
    d.place(&reader);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.uid.size(), size_t(16));
    QCOMPARE(d.session.view().card.content, Content::Empty);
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
    // No answer to it: "select" as before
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
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.uid, "04AABBCCDDEE80");
}

void TestDevice::failedAnalysisNotRepeated()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    int reads = 0;
    d.tag = [&](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == "select"_L1 || o.value(u"cmd"_s) == "raw"_L1)
            return a.handle(o);
        ++reads;
        return error("internal");
    };
    QVERIFY(d.until([&] { return d.session.view().tag == Tag::Failed || d.session.view().tag == Tag::Present; }));
    const int before = reads;
    d.run(5000);
    QCOMPARE(reads, before);
    d.noTag();
    QVERIFY(d.until(Tag::None));
}

void TestDevice::movingTag()
{
    for (const char *code : {"tag_lost", "no_tag", "tag_mismatch"}) {
        Device d;
        FakeNtag a(u"NTAG215"_s);
        int losses = 2;
        const auto moving = [&](const QJsonObject &o) {
            const bool search = o.value(u"cmd"_s) == "select"_L1 || o.value(u"cmd"_s) == "raw"_L1;
            return search || losses-- <= 0 ? a.handle(o) : error(code);
        };
        d.tag = moving;
        QVERIFY(d.until([&] { return d.session.view().tag == Tag::Present || d.session.view().tag == Tag::Failed; }));
        QCOMPARE(d.session.view().tag, Tag::Present);
        QCOMPARE(d.session.view().placed, 1u);
        // Not for ever
        d.noTag();
        QVERIFY(d.until(Tag::None));
        losses = 1000;
        d.tag = moving;
        QVERIFY(d.until(Tag::Failed));
        QCOMPARE(losses, 997);
        d.run(5000);
        QCOMPARE(losses, 997);
        // In a process: wait for it
        losses = 2;
        d.session.begin(osd::resetMode({}), d.now);
        QVERIFY(d.until([&] { return losses == 1; }));
        QVERIFY(d.session.view().state != State::Failed);
        QVERIFY(d.until([&] { return d.session.view().state >= State::Ask; }));
        QCOMPARE(d.session.view().state, State::Ask);
    }
}

void TestDevice::shortWaitForReads()
{
    Device d;
    FakeClassic a(64);
    writeOpenSpool(&a);
    d.place(&a);
    d.session.begin(osd::resetMode({}), d.now);
    QVERIFY(d.until(State::Ask));
    int reads = 0;
    for (const QJsonObject &o : std::as_const(d.lines)) {
        const QString name = o.value(u"cmd"_s).toString();
        if (name == "ping"_L1)
            continue;
        reads += name != "select"_L1;
        const int wait = o.value(u"timeout"_s).toInt(-1);
        QVERIFY2(wait >= 100 && wait <= 1000, qPrintable(name + u' ' + QString::number(wait)));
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
    QCOMPARE(d.session.view().chip, "PN532");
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
    d.session.begin(osd::resetMode(d.session.view().card.uid), d.now);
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
    QCOMPARE(d.session.view().message.render(), "Tag " + a.uid.toStdString() + " reset.");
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
    d.session.begin(osd::resetMode({}), d.now); // before the first answer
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

void TestDevice::resetDeclined()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    writeOpenSpool(&a);
    const QByteArray before = a.data;
    d.place(&a);
    d.session.begin(osd::resetMode({}), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(false, d.now);
    QCOMPARE(d.session.view().state, State::None);
    QVERIFY(d.session.view().question.id.empty());
    QCOMPARE(d.releases, 1);
    QCOMPARE(a.data, before);
    // Leaving the question is a no as well
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode("3A1C6DAE"), d.now);
    QVERIFY(d.until(State::Refused));
    QCOMPARE(d.session.view().code, "tag_mismatch");
    QCOMPARE(d.session.view().resetUid, a.uid.toStdString()); // offer for this tag
    QCOMPARE(a.data, before);
    d.session.retry(d.now); // now any tag
    QVERIFY(d.until(State::Ask));
}

void TestDevice::refusedTagNotAgain()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    a.lock = QByteArray::fromHex("FFFFFF0FBD");
    d.place(&a);
    d.session.begin(osd::resetMode({}), d.now);
    QVERIFY(d.until(State::Refused));
    d.session.retry(d.now);
    d.run(5000);
    QCOMPARE(d.session.view().state, State::Wait);
    QVERIFY(d.session.view().otherTag);
    // Lifted and placed again: checked again
    d.noTag();
    d.run(2000);
    QCOMPARE(d.session.view().state, State::Wait);
    QVERIFY(!d.session.view().otherTag);
    d.place(&a);
    QVERIFY(d.until(State::Refused));
    // Lifted before the tap: no waiting
    d.noTag();
    d.run(3000);
    QCOMPARE(d.session.view().state, State::Refused);
    d.place(&a);
    d.session.retry(d.now);
    QVERIFY(!d.session.view().otherTag);
    QVERIFY(d.until(State::Refused));
    // Never lifted: the refusal again
    d.session.retry(d.now);
    const long long start = d.now;
    QVERIFY(d.until(State::Refused));
    QVERIFY(d.now - start >= 60000 && d.now - start < 62000);
    // Cancelled while it lies there
    d.session.retry(d.now);
    d.run(1000);
    d.session.leave(d.now);
    QVERIFY(!d.session.view().otherTag);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.claims, d.releases);
    // Silent reader meanwhile
    d.session.begin(osd::resetMode({}), d.now);
    QVERIFY(d.until(State::Refused));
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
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
    QCOMPARE(d.session.view().chip, "PN532");
    d.session.leave(d.now);
    // Later: the result screen asked
    d.session.begin(osd::resetMode({}), d.now);
    QVERIFY(d.until(State::Refused));
    d.pc = true;
    d.run(1000);
    d.chip = Rc522;
    d.pc = false;
    d.run(1000);
    QCOMPARE(d.session.view().state, State::Refused);
    QCOMPARE(d.session.view().chip, "MFRC522");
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::resetMode({}), d.now);
    d.session.begin(osd::resetMode({}), d.now); // the first one goes on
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
    d.session.begin(osd::resetMode({}), d.now);
    QVERIFY(d.until(State::Ask));
    d.session.answer(true, d.now);
    QCOMPARE(d.session.view().state, State::Failed);
    QCOMPARE(d.session.view().code, "reset_failed");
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
    d.session.begin(osd::resetMode({}), d.now);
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
    d.session.begin(osd::openSpoolMode(data, osc::TagProtection::None), d.now);
    QCOMPARE(d.session.view().title.render(), "Write");
    QCOMPARE(d.session.view().subtitle.render(), "OpenSpool");
    QCOMPARE(d.session.view().subject.colorHex, "FF00AA");
    QVERIFY(d.until([&] { return d.session.view().state != State::Wait && d.session.view().state != State::Check
                                 && d.session.view().state != State::Write; }));
    QVERIFY2(d.session.view().state == State::Done, d.session.view().message.render().c_str());
    const std::string message = d.session.view().message.render();
    QVERIFY2(message.rfind("OpenSpool data written", 0) == 0, message.c_str());
    QVERIFY(d.session.view().repeats);
    QCOMPARE(d.releases, 1);
    d.session.leave(d.now);
    QVERIFY(d.until(Tag::Present));
    QCOMPARE(d.session.view().card.content, Content::OpenSpool);
    QCOMPARE(d.session.view().card.brand, data.brand);
    QCOMPARE(ntag.data.size(), size);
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
        if (kind == "ntagpwd"_L1)
            ntag.auth0 = 4;
        if (kind == "bambu"_L1 || kind == "classicpwd"_L1)
            d.place(&classic);
        else
            d.place(&ntag);
        d.session.begin(osd::openSpoolMode(openSpoolData(), protection), d.now);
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
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock), d.now);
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
    QVERIFY2(message.find("OpenSpool data written") != std::string::npos, message.c_str());
    QVERIFY2(message.find("\nTag locked permanently.") != std::string::npos, message.c_str());
    // Refused from now on
    d.session.leave(d.now);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None), d.now);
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
            d.session.begin(osd::openSpoolMode(openSpoolData(), protection), d.now);
            QVERIFY(d.until(State::Ask));
            const osc::Question &q = d.session.view().question;
            QCOMPARE(q.id, protection == osc::TagProtection::None ? "ntag-cc" : "lock-permanent");
            QVERIFY(q.text.render().find("one-time programmable") != std::string::npos);
            QVERIFY(!q.checkText.isEmpty());
            d.session.answer(yes, d.now);
            QVERIFY(d.until(yes ? State::Done : State::None));
            QCOMPARE(a.cc == ntag::defaultCc(u"NTAG215"_s), yes);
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
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock), d.now);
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
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None), d.now);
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
        d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::Lock), d.now);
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
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None), d.now);
    QVERIFY(d.until(State::Done));
    const int once = a.writes; // several commands
    d.session.retry(d.now);
    QVERIFY(d.session.view().otherTag);
    d.run(3000);
    QCOMPARE(d.session.view().state, State::Wait);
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
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None), d.now);
    QVERIFY(d.until(State::Done));
    QCOMPARE(b.writes, 2 * once);
}

void TestDevice::writeSameTagOnce()
{
    Device d;
    FakeNtag a(u"NTAG215"_s);
    d.place(&a);
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None), d.now);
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
    d.session.begin(osd::openSpoolMode(openSpoolData(), osc::TagProtection::None), d.now);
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
    d.session.begin(osd::openSpoolMode(data, osc::TagProtection::None), d.now);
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

void TestDevice::pickColor()
{
    namespace fil = osd::filaments;
    const fil::Maker makers[] = {{"Acme", 0, 2}};
    const fil::Material materials[] = {{"PLA+", 0, 2}, {"HTPLA+", 2, 1}};
    const fil::Color colors[] = {{"Pink", 0x00FF00, 0, 6}, {"Klar", 0x3CD8100C, 1, 8}, {"Red", 0xFF0000, 1, 6}};
    const fil::Values values[] = {{200, 215, {1000}, {175}}, {0, 0, {250, 1000}, {175, 285}}};
    const fil::Table t = {"", "", makers, materials, colors, values, 1, 2, 3, 2};

    osd::Filament f;
    f.data.note = "mine";
    f.pickColor(t, 0, 0, 0);
    QCOMPARE(f.color, 0);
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
    f.pickType(t, "PLA");
    QCOMPARE(f.data.type, "PLA");
    QCOMPARE(f.data.minTemp, lo);
    // Out of range: unchanged
    const std::string brand = f.data.brand;
    f.pickColor(t, 1, 0, 0);
    f.pickColor(t, 0, 2, 0);
    f.pickColor(t, 0, 0, 3);
    f.pickColor(t, -1, -1, -1);
    QCOMPARE(f.data.brand, brand);
    QCOMPARE(f.color, 2);
}

void TestDevice::pickOwn()
{
    osd::Filament f;
    f.data.weight = "750";
    f.pickOwn("Own", "PLA-CF", "#12ab34", {});
    QCOMPARE(f.color, -1);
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
    f.pickType({}, "PETG");
    QCOMPARE(f.product(), "PETG");
    QVERIFY(osd::typeHint(f.data).isEmpty());
    // A material with its own name stays
    f.pickOwn("Own", "PLA Silk", "000000", {});
    QCOMPARE(f.data.type, "PLA");
    f.pickType({}, "PETG");
    QCOMPARE(f.data.material, "PLA Silk");
    QVERIFY(!osd::typeHint(f.data).isEmpty());
}

void TestDevice::sizeAndHint()
{
    QCOMPARE(osd::diameterText(175), "1.75");
    QCOMPARE(osd::diameterText(285), "2.85");
    QCOMPARE(osd::diameterText(300), "3");
    QCOMPARE(osd::diameterText(205), "2.05");
    QCOMPARE(osd::diameterText(250), "2.5");
    osc::openspool::Data d = openSpoolData();
    QVERIFY(osd::typeHint(d).isEmpty());
    d.type = "PETG";
    QVERIFY(!osd::typeHint(d).isEmpty());
    d.type.clear();
    QVERIFY(osd::typeHint(d).isEmpty());
    d.type = "PLA";
    const std::string text = osd::sizeText(osc::openspool::toNdefMessage(d)).render();
    QVERIFY2(text.find("NTAG215, NTAG216, MIFARE Classic 1K, MIFARE Classic 4K") != std::string::npos, text.c_str());
    QVERIFY(text.find("NTAG213") == std::string::npos);
    d.note = std::string(4000, 'x');
    const std::string large = osd::sizeText(osc::openspool::toNdefMessage(d)).render();
    QVERIFY2(large.find("too large") != std::string::npos, large.c_str());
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

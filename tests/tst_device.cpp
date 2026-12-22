#include "fakedevice.h"

#include <OsdArbiter.h>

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
    void arbiter();
};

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

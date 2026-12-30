#include "fakedevice.h"
#include "fakehttp.h"
#include "fakewifi.h"

#include <OscJsonList.h>
#include <OsdSecrets.h>
#include <OsdSpoolman.h>

#include <QTest>

#include <string>
#include <vector>

using namespace Qt::StringLiterals;
using fakedevice::FakeCard;
using fakehttp::FakeServer;
using fakewifi::FakeVault;
using osc::spoolman::Response;
using osd::Secrets;
using osd::Spoolman;
using osd::SpoolmanView;
using State = SpoolmanView::State;
using Action = SpoolmanView::Action;
using Secret = Secrets::State;

namespace {

const std::string Address = "http://spoolman.local:7912";
const std::string Password = "correct horse"; // made up
const std::string Uid = "04A1B2C3D4E5F6";

std::string pla(const std::string &name = "Jade White")
{
    return R"("name":")" + name + R"(","material":"PLA","color_hex":"FFFFFF","vendor":{"name":"Bambu Lab"})";
}

// Device after its start
struct Setup
{
    FakeCard card;
    FakeVault vault;
    FakeServer server;
    Spoolman spoolman{server.http(), Secrets(card.storage(), vault.hooks()), card.storage()};
    bool online = true;
    long long nowMs = 0;

    Setup()
    {
        server.spools = {{42, pla(), false, {}, "\"remaining_weight\":812.4"},
                         {17, pla("Bambu Green"), false, {"04AAAAAAAAAAAA"}, {}},
                         {9, R"("name":"Black","material":"PETG")", true, {"04BBBBBBBBBBBB"}, {}}};
        server.filaments = {{7, R"("name":"Silk","vendor":{"name":"Vendor A"})", false, {"04CCCCCCCCCCCC"}, {}}};
    }
    // Until nothing more happens
    void run()
    {
        for (int i = 0; i < 20; ++i)
            spoolman.tick(online, nowMs);
    }
    const SpoolmanView &view() const { return spoolman.view(); }
    std::string text() const { return view().message.render(); }
    Secrets secrets() { return Secrets(card.storage(), vault.hooks()); }

    void setUp(const std::string &user = {}, const std::string &password = {})
    {
        run();
        spoolman.setUp(Address, user, password);
        if (view().state == State::Ask)
            spoolman.answer(true); // plain-http
        run();
        if (view().askKey)
            spoolman.answerKey(true);
        QCOMPARE(view().state, State::Done);
        QVERIFY(view().stored);
    }
    void listed()
    {
        setUp();
        spoolman.load(false);
        run();
        QCOMPARE(view().spools.size(), std::size_t(2));
        server.calls();
    }
};

} // namespace

class TestDeviceSpoolman : public QObject
{
    Q_OBJECT

private slots:
    void jsonList_data();
    void jsonList();
    void setUpAndRestart();
    void setUpWithoutCard();
    void setUpFails();
    void checkAgain();
    void badAddress_data();
    void badAddress();
    void keyQuestion();
    void plainHttp();
    void https();
    void passwordPerAction();
    void keepPassword();
    void otherServerDropsPassword();
    void pathKeepsPassword();
    void swappedRecord();
    void cardGone();
    void damagedRecord_data();
    void damagedRecord();
    void forget();
    void list();
    void archived();
    void badList_data();
    void badList();
    void offline();
    void noConnection_data();
    void noConnection();
    void owner();
    void ownerNotInList();
    void ownerChangesWhileAsking();
    void ownerAfterRefresh();
    void ownerErrorOfOtherTag();
    void ownerAbandonedDropsPassword();
    void refreshFailsWithNewTag();
    void oldServer();
    void link();
    void linkMoves();
    void linkMoveDeclined();
    void linkMoveFails();
    void linkMoveKeepsAuthority();
    void linkWritesUndisturbed();
    void unlink();
    void unlinkFails();
    void unlinkMovedTag();
    void weigh_data();
    void weigh();
    void weighFails();
    void retire();
    void retireFails();
    void cancel();
    void search_data();
    void search();
    void longList();
};

void TestDeviceSpoolman::jsonList_data()
{
    QTest::addColumn<QByteArray>("text");
    QTest::addColumn<QByteArrayList>("elements");
    QTest::addColumn<bool>("good");
    QTest::newRow("empty") << "[]"_ba << QByteArrayList{} << true;
    QTest::newRow("spaces") << " \n[ ]\r\n"_ba << QByteArrayList{} << true;
    QTest::newRow("one") << "[{}]"_ba << QByteArrayList{"{}"} << true;
    QTest::newRow("two") << R"([ {"a":[1,2]} , {"b":{"c":"]"}}])"_ba
                         << QByteArrayList{R"({"a":[1,2]} )", R"({"b":{"c":"]"}})"} << true;
    QTest::newRow("quotes") << R"([{"a":"x\"],[\\"},{"b":"\\\\"}])"_ba
                            << QByteArrayList{R"({"a":"x\"],[\\"})", R"({"b":"\\\\"})"} << true;
    QTest::newRow("scalars") << "[1,\"a,b\",null]"_ba << QByteArrayList{"1", "\"a,b\"", "null"} << true;
    QTest::newRow("longest") << "[12345678901234567890123456789012]"_ba
                             << QByteArrayList{"12345678901234567890123456789012"} << true;
    QTest::newRow("too long") << "[123456789012345678901234567890123]"_ba << QByteArrayList{} << false;
    QTest::newRow("refused") << "[1,bad,3]"_ba << QByteArrayList{"1"} << false;
    QTest::newRow("nothing") << ""_ba << QByteArrayList{} << false;
    QTest::newRow("cut") << "[{\"a\":1},{\"b\""_ba << QByteArrayList{"{\"a\":1}"} << false;
    QTest::newRow("not closed") << "[1"_ba << QByteArrayList{} << false;
    QTest::newRow("object") << "{\"a\":[]}"_ba << QByteArrayList{} << false;
    QTest::newRow("html") << "<html>[]</html>"_ba << QByteArrayList{} << false;
    QTest::newRow("comma first") << "[,1]"_ba << QByteArrayList{} << false;
    const QByteArray longest = '"' + QByteArray(30, 'x') + '"', tooLong = '"' + QByteArray(31, 'x') + '"';
    QTest::newRow("longest text") << '[' + longest + ']' << QByteArrayList{longest} << true;
    QTest::newRow("text too long") << '[' + tooLong + ']' << QByteArrayList{} << false;
    QTest::newRow("comma last") << "[1,]"_ba << QByteArrayList{"1"} << false;
    QTest::newRow("two commas") << "[1,,2]"_ba << QByteArrayList{"1"} << false;
    QTest::newRow("closed twice") << "[1}]"_ba << QByteArrayList{} << false;
    QTest::newRow("more behind") << "[1] 2"_ba << QByteArrayList{"1"} << false;
}

void TestDeviceSpoolman::jsonList()
{
    QFETCH(QByteArray, text);
    QFETCH(QByteArrayList, elements);
    QFETCH(bool, good);
    // The same in pieces of any size
    for (int piece = 1; piece <= int(text.size()) + 1; ++piece) {
        QByteArrayList got;
        osc::JsonList list(32, [&got](const std::string &json) {
            if (json == "bad")
                return false;
            got.append(QByteArray::fromStdString(json));
            return true;
        });
        bool fed = true;
        for (int i = 0; i < text.size() && fed; i += piece)
            fed = list.feed(text.constData() + i, std::size_t(qMin(piece, int(text.size()) - i)));
        QCOMPARE(fed && list.isComplete(), good);
        QCOMPARE(got, elements);
        if (!fed)
            QVERIFY(!list.feed("]", 1));
    }
}

void TestDeviceSpoolman::setUpAndRestart()
{
    Setup s;
    s.spoolman.begin();
    QCOMPARE(s.view().state, State::Idle);
    QVERIFY(s.view().server.empty() && !s.view().stored);
    s.run();
    s.spoolman.setUp(" HTTP://Spoolman.local:7912/ ", {}, "unused");
    QCOMPARE(s.view().state, State::Working);
    QCOMPARE(s.view().action, Action::Check);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.text(), "Connected to Spoolman 0.27.1.");
    QCOMPARE(s.view().server, Address);
    QVERIFY(!s.view().hasPassword); // no user name
    QVERIFY(s.server.password.empty());
    QVERIFY(s.view().askKey);
    s.spoolman.answerKey(true);
    QVERIFY(s.view().stored && !s.view().askKey);
    QCOMPARE(s.server.calls(), "GET /api/v1/info");

    Spoolman again(s.server.http(), s.secrets(), s.card.storage());
    again.begin();
    QCOMPARE(again.view().server, Address);
    QVERIFY(again.view().stored);
    QCOMPARE(again.view().state, State::Idle);
}

void TestDeviceSpoolman::setUpWithoutCard()
{
    Setup s;
    s.card.state = osd::Storage::State::NoCard;
    s.run();
    s.spoolman.setUp(Address, "me", Password);
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(!s.view().stored && !s.view().askKey);
    QCOMPARE(s.view().secret, Secret::NoCard);
    // Works until the next start
    for (int i = 0; i < 2; ++i) {
        s.spoolman.load(false);
        s.run();
        QCOMPARE(s.view().state, State::Done);
        QCOMPARE(s.server.password, Password);
    }
    // Card inserted now
    s.card.state = osd::Storage::State::Ready;
    s.spoolman.store();
    QVERIFY(s.view().askKey);
    s.spoolman.answerKey(true);
    QVERIFY(s.view().stored);
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.server.password, Password);
}

void TestDeviceSpoolman::setUpFails()
{
    Setup s;
    s.setUp("me", Password);
    // Nothing stored until the check succeeds
    s.server.kind = Response::Kind::Unreachable;
    s.spoolman.setUp("http://other:7912", "you", "wrong password");
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "network");
    QVERIFY(s.spoolman.entered() && !s.view().stored);
    // Again
    s.server.kind = Response::Kind::Answer;
    s.server.needsPassword = "other";
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().code, "http");
    QVERIFY(s.view().message.render().find("HTTP 401") != std::string::npos);
    QVERIFY(s.spoolman.entered());
    // Back to the stored one
    s.spoolman.cancel();
    QCOMPARE(s.view().server, Address);
    QCOMPARE(s.view().user, "me");
    QVERIFY(s.view().stored && !s.spoolman.entered());
    s.server.needsPassword = Password;
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().state, State::Done);
}

// The same server again: nothing new to lose
void TestDeviceSpoolman::checkAgain()
{
    for (const bool stored : {false, true}) {
        Setup s;
        s.card.state = stored ? osd::Storage::State::Ready : osd::Storage::State::NoCard;
        s.server.needsPassword = Password;
        s.run();
        s.spoolman.setUp(Address, "me", Password);
        s.spoolman.answer(true);
        s.run();
        s.spoolman.answerKey(true);
        QCOMPARE(s.view().state, State::Done);
        QCOMPARE(s.view().stored, stored);
        s.server.kind = Response::Kind::Unreachable;
        s.spoolman.setUp(Address, "me", std::nullopt);
        s.run();
        QCOMPARE(s.view().state, State::Failed);
        s.spoolman.cancel();
        QCOMPARE(s.view().server, Address);
        QVERIFY(s.view().hasPassword);
        QCOMPARE(s.view().stored, stored);
        s.server.kind = Response::Kind::Answer;
        s.spoolman.load(false);
        s.run();
        QCOMPARE(s.view().state, State::Done);
        // Stored as soon as the card is there
        s.card.state = osd::Storage::State::Ready;
        s.spoolman.setUp(Address, "me", std::nullopt);
        s.run();
        s.spoolman.answerKey(true);
        QCOMPARE(s.view().state, State::Done);
        QVERIFY(s.view().stored && s.spoolman.hasRecord());
    }
}

void TestDeviceSpoolman::badAddress_data()
{
    QTest::addColumn<QByteArray>("address");
    QTest::newRow("empty") << ""_ba;
    QTest::newRow("no scheme") << "spoolman.local:7912"_ba;
    QTest::newRow("password inside") << "http://me:pw@host"_ba;
    QTest::newRow("this device") << "http://localhost:7912"_ba;
    QTest::newRow("this device, address") << "http://127.0.0.1:7912"_ba;
    QTest::newRow("too long") << "http://host/" + QByteArray(200, 'x');
}

void TestDeviceSpoolman::badAddress()
{
    QFETCH(QByteArray, address);
    Setup s;
    s.run();
    s.spoolman.setUp(address.toStdString(), {}, {});
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "invalid_argument");
    QVERIFY(!s.text().empty());
    // As when the PC sends it
    QCOMPARE(s.text(), osc::spoolman::deviceProblem(address.toStdString(), {}, {}).render());
    QVERIFY(s.server.calls().empty());
    QVERIFY(s.vault.records.empty());
}

void TestDeviceSpoolman::keyQuestion()
{
    Setup s;
    s.run();
    s.spoolman.setUp(Address, {}, {});
    s.run();
    s.spoolman.answerKey(false);
    QVERIFY(!s.view().askKey && !s.view().stored);
    QVERIFY(s.card.files.empty() && s.vault.records.empty());
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().state, State::Done);
}

void TestDeviceSpoolman::plainHttp()
{
    Setup s;
    s.run();
    s.spoolman.setUp(Address, "me", Password);
    QCOMPARE(s.view().state, State::Ask);
    QCOMPARE(s.view().question.id, "plain-http");
    s.run();
    QVERIFY(s.server.calls().empty());
    s.spoolman.answer(false);
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "declined");
    QVERIFY(!s.text().empty());
    s.run();
    QVERIFY(s.server.calls().empty());
    // Nobody answers: a "no" after two minutes
    s.spoolman.retry();
    s.nowMs = 5000;
    s.run();
    s.nowMs += 119999;
    s.run();
    QCOMPARE(s.view().state, State::Ask);
    s.nowMs += 1;
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "declined");
    QVERIFY(s.server.calls().empty());
    // Asked again, then never for this server
    s.spoolman.retry();
    QCOMPARE(s.view().state, State::Ask);
    s.run(); // the wait starts anew
    QCOMPARE(s.view().state, State::Ask);
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    s.spoolman.answerKey(true);
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    // After a restart once more
    Spoolman again(s.server.http(), s.secrets(), s.card.storage());
    again.begin();
    again.tick(true, 0);
    again.load(false);
    QCOMPARE(again.view().state, State::Ask);
    // Without user name there is nothing to protect
    s.spoolman.setUp("http://other", {}, {});
    QCOMPARE(s.view().state, State::Working);
}

// The login needs no question here
void TestDeviceSpoolman::https()
{
    Setup s;
    s.run();
    s.spoolman.setUp("https://spoolman.local", "me", Password);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.server, "https://spoolman.local");
    QCOMPARE(s.server.password, Password);
    QVERIFY(s.server.ca.empty());
    s.spoolman.answerKey(true);
    QVERIFY(s.view().stored);
    // After a restart, with the authority read again
    s.card.files[Spoolman::CaPath] = "made up";
    {
        Spoolman again(s.server.http(), s.secrets(), s.card.storage());
        again.begin();
        again.tick(true, 0);
        again.load(false);
        for (int i = 0; i < 20; ++i)
            again.tick(true, 0);
        QCOMPARE(again.view().state, State::Done);
        QCOMPARE(s.server.server, "https://spoolman.local");
        QCOMPARE(s.server.password, Password);
        QCOMPARE(s.server.ca, "made up");
    }
    // Without encryption it asks again
    s.spoolman.setUp("http://spoolman.local", "me", Password);
    QCOMPARE(s.view().state, State::Ask);
    s.spoolman.answer(false);
    // Not readable: no request without it
    s.spoolman.setUp("https://spoolman.local", {}, {});
    s.run();
    s.server.calls();
    s.card.readFaults = 1;
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().code, "ca");
    QCOMPARE(s.text(), "The certificate file /OmniSpool/ca.pem cannot be read. It may have up to 8 KB.");
    QVERIFY(s.server.calls().empty());
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Done);
    // Without the card only the known ones
    s.card.state = osd::Storage::State::NoCard;
    s.spoolman.setUp("https://spoolman.local", {}, {});
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(s.server.ca.empty());
    // Not read for http://
    s.card.state = osd::Storage::State::Ready;
    s.spoolman.setUp(Address, {}, {});
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(s.server.ca.empty());
}

void TestDeviceSpoolman::passwordPerAction()
{
    Setup s;
    s.setUp("me", Password);
    s.server.needsPassword = Password;
    s.vault.loads = 0;
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.user, "me");
    QCOMPARE(s.vault.loads, 1);
    s.spoolman.setTag(Uid);
    s.run();
    s.vault.loads = 0;
    s.server.calls();
    // One link: two requests, read once
    s.spoolman.link(42);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.calls(), "GET /api/v1/info, POST /api/v1/spool/42/tag");
    QCOMPARE(s.vault.loads, 1);
}

void TestDeviceSpoolman::keepPassword()
{
    Setup s;
    s.setUp("me", Password);
    s.server.needsPassword = Password;
    s.spoolman.setUp(Address, "me", std::nullopt);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(s.view().stored && s.view().hasPassword);
    // A new password
    s.server.needsPassword = "new one";
    s.spoolman.setUp(Address, "me", "new one");
    s.run();
    QCOMPARE(s.view().state, State::Done);
    // Not without the card
    s.card.state = osd::Storage::State::NoCard;
    s.spoolman.setUp(Address, "me", std::nullopt);
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "secret");
    QVERIFY(s.view().stored);
}

void TestDeviceSpoolman::otherServerDropsPassword()
{
    Setup s;
    s.setUp("me", Password);
    s.server.calls();
    s.spoolman.setUp("http://other:7912", "me", std::nullopt);
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.server.server, "http://other:7912");
    QVERIFY(s.server.password.empty());
    QVERIFY(!s.view().hasPassword);
    s.spoolman.setUp("http://other:7912", "you", std::nullopt);
    s.run();
    QVERIFY(s.server.password.empty());
}

// Only the path or the usual port differs
void TestDeviceSpoolman::pathKeepsPassword()
{
    Setup s;
    s.setUp("me", Password);
    const std::string base = Address + std::string("/base");
    s.server.calls();
    s.spoolman.setUp(base, "me", std::nullopt);
    QCOMPARE(s.view().question.id, "plain-http"); // another address
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.server.server, base);
    QCOMPARE(s.server.password, Password);
    QVERIFY(s.view().stored && s.view().hasPassword);
    s.spoolman.begin(); // as after a restart
    QCOMPARE(s.view().server, base);
    s.spoolman.setUp("http://spoolman.local", "me", "short");
    s.spoolman.answer(true);
    s.run();
    s.spoolman.setUp("http://spoolman.local:80", "me", std::nullopt);
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.server.password, "short");
    // Not reached: the stored server comes back
    s.server.kind = osc::spoolman::Response::Kind::Unreachable;
    s.spoolman.setUp("http://spoolman.local:80/x", "me", std::nullopt);
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    s.spoolman.cancel();
    QCOMPARE(s.view().server, "http://spoolman.local:80");
    QVERIFY(s.view().stored && s.view().hasPassword);
    s.server.kind = osc::spoolman::Response::Kind::Answer;
    // Needs the card
    s.card.state = osd::Storage::State::NoCard;
    s.spoolman.setUp("http://spoolman.local/x", "me", std::nullopt);
    QCOMPARE(s.view().code, "secret");
    s.card.state = osd::Storage::State::Ready;
    // Another port, scheme or user: never
    const std::pair<const char *, const char *> others[] = {{"http://spoolman.local:81", "me"},
                                                            {"https://spoolman.local", "me"},
                                                            {"http://spoolman.local", "you"}};
    for (const auto &[server, user] : others) {
        s.spoolman.begin();
        s.server.password = "?";
        s.spoolman.setUp(server, user, std::nullopt);
        if (s.view().state == State::Ask)
            s.spoolman.answer(true);
        s.run();
        QVERIFY2(s.server.password.empty(), server);
        s.setUp("me", Password);
        s.spoolman.setUp("http://spoolman.local", "me", "short");
        s.spoolman.answer(true);
        s.run();
    }
}

// Another record of the same key in flash
void TestDeviceSpoolman::swappedRecord()
{
    Setup s;
    s.setUp("me", Password);
    const osc::Bytes first = s.vault.records["spoolman"];
    s.spoolman.setUp("http://other:7912", "me", "second");
    s.spoolman.answer(true);
    s.run();
    QVERIFY(s.view().stored);
    s.vault.records["spoolman"] = first;
    s.server.calls();
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().code, "secret");
    QCOMPARE(s.view().secret, Secret::Damaged);
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::cardGone()
{
    Setup s;
    s.setUp("me", Password);
    s.server.calls();
    s.card.state = osd::Storage::State::NoCard;
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "secret");
    QCOMPARE(s.text(), "The saved server needs the microSD card with its key. Insert the card and try again.");
    QVERIFY(s.server.calls().empty());
    s.card.state = osd::Storage::State::Ready;
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(s.view().listed);

    // Without the card at the start
    s.card.state = osd::Storage::State::NoCard;
    Spoolman again(s.server.http(), s.secrets(), s.card.storage());
    again.begin();
    QCOMPARE(again.view().code, "secret");
    QVERIFY(again.view().stored && again.view().server.empty());
    again.tick(true, 0);
    again.load(false);
    QCOMPARE(again.view().code, "secret");
    s.card.state = osd::Storage::State::Ready;
    again.begin();
    QCOMPARE(again.view().state, State::Idle);
    QCOMPARE(again.view().server, Address);
}

void TestDeviceSpoolman::damagedRecord_data()
{
    QTest::addColumn<QByteArray>("server");
    QTest::newRow("no server") << ""_ba;
    QTest::newRow("no address") << "nonsense"_ba;
}

void TestDeviceSpoolman::damagedRecord()
{
    QFETCH(QByteArray, server);
    Setup s;
    QCOMPARE(s.secrets().write("spoolman", {{1, server.toStdString()}}, true), Secret::Ok);
    s.spoolman.begin();
    QCOMPARE(s.view().secret, Secret::Damaged);
    QCOMPARE(s.view().state, State::Failed);
    QVERIFY(s.view().server.empty());
}

void TestDeviceSpoolman::forget()
{
    Setup s;
    s.listed();
    s.spoolman.forget();
    QVERIFY(s.vault.records.empty());
    QVERIFY(s.view().server.empty() && !s.view().stored && !s.view().listed && s.view().spools.empty());
    QCOMPARE(s.view().state, State::Idle);
    // Another record is not touched
    QCOMPARE(s.card.files.size(), std::size_t(1));
}

void TestDeviceSpoolman::list()
{
    Setup s;
    s.server.spools[0].filament = R"("name":"X","settings_extruder_temp":215,"settings_bed_temp":60,"weight":750.0,)"
                                  R"("diameter":1.75)";
    s.server.spools[0].filament += R"(,"density":1.27,"spool_weight":190)";
    s.server.spools[0].rest = R"("remaining_weight":812.4,"initial_weight":900,"spool_weight":187.5)";
    s.server.spools[1].filament = R"("name":"Y","settings_extruder_temp":"hot","weight":-1,"diameter":null,)"
                                  R"("settings_bed_temp":-3,"density":"heavy","spool_weight":190)";
    s.server.spools[1].rest = R"("initial_weight":0,"spool_weight":null)";
    s.setUp();
    s.spoolman.load(false);
    QVERIFY(!s.view().listed);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(s.view().listed && !s.view().archived);
    QCOMPARE(s.view().spools.size(), std::size_t(2));
    const osc::spoolman::Spool &spool = s.view().spools[0];
    QCOMPARE(spool.id, 42);
    QCOMPARE(spool.values.extruderTemp, 215);
    QCOMPARE(spool.values.weight, 750.0);
    QCOMPARE(spool.values.diameter, 1.75);
    QCOMPARE(spool.remainingWeight.value_or(0), 812.4);
    QCOMPARE(spool.values.bedTemp, 60);
    QCOMPARE(spool.values.density, 1.27);
    // Its own before those of the filament
    QCOMPARE(spool.fullWeight, 900.0);
    QCOMPARE(spool.values.emptySpool.value_or(-1), 187.5);
    QCOMPARE(s.view().spools[1].values.emptySpool.value_or(-1), 190.0);
    QCOMPARE(s.view().spools[1].fullWeight, 0.0);
    QCOMPARE(s.view().spools[1].values.bedTemp, 0);
    QCOMPARE(s.view().spools[1].values.density, 0.0);
    // Unusable values do not refuse the list
    QCOMPARE(s.view().spools[1].values.extruderTemp, 0);
    QCOMPARE(s.view().spools[1].values.weight, 0.0);
    QCOMPARE(s.view().spools[1].values.diameter, 0.0);
}

void TestDeviceSpoolman::archived()
{
    Setup s;
    s.setUp();
    s.server.calls();
    s.spoolman.load(true);
    s.run();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool?allow_archived=true");
    QCOMPARE(s.view().spools.size(), std::size_t(3));
    QVERIFY(s.view().archived && s.view().spools[2].archived);
}

void TestDeviceSpoolman::badList_data()
{
    QTest::addColumn<QByteArray>("list");
    QTest::newRow("html") << "<html></html>"_ba;
    QTest::newRow("cut") << R"([{"id":1},{"id":2)"_ba;
    QTest::newRow("no id") << R"([{"id":1},{}])"_ba;
    QTest::newRow("too large") << "[{\"id\":1,\"x\":\"" + QByteArray(65536, 'x') + "\"}]";
}

void TestDeviceSpoolman::badList()
{
    QFETCH(QByteArray, list);
    Setup s;
    s.setUp();
    s.server.badList = list.toStdString();
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "bad_reply");
    QVERIFY(!s.view().listed && s.view().spools.empty());
}

void TestDeviceSpoolman::offline()
{
    Setup s;
    s.setUp();
    s.server.calls();
    s.online = false;
    s.run();
    s.spoolman.load(false);
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "offline");
    QVERIFY(s.server.calls().empty());
    s.online = true;
    s.run();
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Done);
}

void TestDeviceSpoolman::noConnection_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<QByteArray>("code");
    QTest::newRow("timeout") << int(Response::Kind::Timeout) << "timeout"_ba;
    QTest::newRow("unreachable") << int(Response::Kind::Unreachable) << "network"_ba;
}

void TestDeviceSpoolman::noConnection()
{
    QFETCH(int, kind);
    QFETCH(QByteArray, code);
    Setup s;
    s.setUp();
    s.server.kind = Response::Kind(kind);
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, code.toStdString());
    QVERIFY(!s.text().empty());
}

void TestDeviceSpoolman::owner()
{
    Setup s;
    s.listed();
    QVERIFY(!s.view().ownerKnown);
    // From the list, no request
    s.spoolman.setTag("04:aa:aa:aa:aa:aa:aa");
    s.run();
    QVERIFY(s.view().ownerKnown && s.view().spool);
    QCOMPARE(s.view().spool->id, 17);
    QVERIFY(s.server.calls().empty());
    s.spoolman.setTag({});
    s.run();
    QVERIFY(!s.view().ownerKnown && !s.view().spool);
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::ownerNotInList()
{
    Setup s;
    s.listed();
    s.spoolman.setTag("04BBBBBBBBBBBB");
    s.run();
    QCOMPARE(s.view().action, Action::Find);
    QVERIFY(s.view().spool && s.view().spool->archived);
    s.server.calls();
    s.spoolman.setTag("04CCCCCCCCCCCC");
    s.run();
    QVERIFY(!s.view().spool && s.view().filament);
    QCOMPARE(s.view().filament->id, 7);
    s.server.calls();
    s.spoolman.setTag(Uid);
    s.run();
    QVERIFY(s.view().ownerKnown && !s.view().spool && !s.view().filament);
    QVERIFY(!s.server.calls().empty());
    s.run(); // once per tag
    QVERIFY(s.server.calls().empty());
    QVERIFY(s.view().listed);
    QCOMPARE(s.view().spools.size(), std::size_t(2));
}

void TestDeviceSpoolman::ownerChangesWhileAsking()
{
    Setup s;
    s.listed();
    s.server.silent = true;
    s.spoolman.setTag(Uid);
    s.run();
    QCOMPARE(s.view().state, State::Working);
    s.spoolman.setTag("04CCCCCCCCCCCC");
    QCOMPARE(s.server.abandoned, 1);
    s.server.silent = false;
    s.run();
    QCOMPARE(s.view().uid, "04CCCCCCCCCCCC");
    QVERIFY(s.view().filament);
}

void TestDeviceSpoolman::ownerAfterRefresh()
{
    Setup s;
    s.listed();
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    QCOMPARE(s.view().spool->id, 17);
    // Unlinked elsewhere
    s.server.spools[1].tags.clear();
    s.spoolman.load(false);
    s.run();
    QVERIFY(s.view().ownerKnown && !s.view().spool);
    // Moved to a filament
    s.server.spools[1].tags = {"04AAAAAAAAAAAA"};
    s.spoolman.load(false);
    s.run();
    QVERIFY(s.view().spool);
    s.server.spools[1].tags.clear();
    s.server.filaments[0].tags = {"04AAAAAAAAAAAA"};
    s.spoolman.load(false);
    s.run();
    QVERIFY(!s.view().spool && s.view().filament);
}

void TestDeviceSpoolman::ownerErrorOfOtherTag()
{
    Setup s;
    s.listed();
    s.server.kind = Response::Kind::Timeout;
    s.spoolman.setTag(Uid);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    QVERIFY(s.view().ownerKnown);
    QCOMPARE(s.view().state, State::Idle);
}

void TestDeviceSpoolman::ownerAbandonedDropsPassword()
{
    Setup s;
    s.setUp("me", Password);
    s.spoolman.load(false);
    s.run();
    s.server.silent = true;
    s.spoolman.setTag(Uid);
    s.run();
    s.spoolman.setTag({});
    s.card.state = osd::Storage::State::NoCard;
    s.server.silent = false;
    s.server.calls();
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().code, "secret");
    QVERIFY(s.server.calls().empty());
}

// The error stays until it is seen
void TestDeviceSpoolman::refreshFailsWithNewTag()
{
    Setup s;
    s.listed();
    s.server.silent = true;
    s.spoolman.load(true);
    s.run();
    s.spoolman.setTag(Uid);
    s.server.kind = Response::Kind::Timeout;
    s.server.silent = false;
    s.run();
    QCOMPARE(s.view().action, Action::List);
    QCOMPARE(s.view().state, State::Failed);
    s.server.kind = Response::Kind::Answer;
    s.server.calls();
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().spools.size(), std::size_t(3));
    QVERIFY(s.view().ownerKnown);
}

void TestDeviceSpoolman::oldServer()
{
    Setup s;
    s.server.version = "0.26.1";
    s.setUp();
    QCOMPARE(s.text(), "Connected to Spoolman 0.26.1. Linking tags needs Spoolman 0.27.0 or newer.");
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    s.spoolman.setTag(Uid);
    s.run();
    QCOMPARE(s.view().code, "too_old");
    QCOMPARE(s.view().action, Action::Find);
    QVERIFY(!s.view().ownerKnown && s.view().listed);
}

void TestDeviceSpoolman::link()
{
    Setup s;
    s.listed();
    s.spoolman.link(42); // no tag
    QVERIFY(s.server.calls().empty());
    s.spoolman.setTag(Uid);
    s.run();
    s.server.calls();
    s.spoolman.link(42);
    QVERIFY(s.spoolman.isWriting());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.view().action, Action::Link);
    QCOMPARE(s.text(), "Tag 04A1B2C3D4E5F6 linked to spool 42.");
    QCOMPARE(s.view().spool->id, 42);
    QVERIFY(osd::hasTag(s.view().spools[0], Uid));
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
    QCOMPARE(s.server.calls(), "GET /api/v1/info, POST /api/v1/spool/42/tag");
    // Known already: no further search
    s.run();
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::linkMoves()
{
    Setup s;
    s.listed();
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    s.spoolman.link(42);
    s.run();
    QCOMPARE(s.view().state, State::Ask);
    QCOMPARE(s.view().question.id, "spoolman-move");
    const std::string question = s.view().question.text.render();
    for (const osc::spoolman::Spool &spool : s.view().spools) // both by name
        QVERIFY2(question.find(osc::spoolman::productName(spool.vendor, spool.material, spool.filament))
                     != std::string::npos, question.c_str());
    s.spoolman.answer(true);
    QVERIFY(s.spoolman.isWriting());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.view().spool->id, 42);
    QVERIFY(osd::hasTag(s.view().spools[0], "04AAAAAAAAAAAA") && s.view().spools[1].tags.empty());
    QVERIFY(s.server.spools[1].tags.empty());
    // From a filament
    s.spoolman.setTag("04CCCCCCCCCCCC");
    s.run();
    s.spoolman.link(17);
    s.run();
    QCOMPARE(s.view().question.id, "spoolman-move");
    s.spoolman.answer(true);
    s.run();
    QVERIFY(s.server.filaments[0].tags.empty());
    QCOMPARE(s.view().spool->id, 17);
    QVERIFY(!s.view().filament);
}

void TestDeviceSpoolman::linkMoveDeclined()
{
    Setup s;
    s.listed();
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    s.spoolman.link(42);
    s.run();
    s.server.calls();
    s.spoolman.answer(false);
    s.run();
    QCOMPARE(s.view().state, State::Idle);
    QVERIFY(s.server.calls().empty());
    QCOMPARE(s.view().spool->id, 17);
    QVERIFY(s.view().listed);
    // The way back does the same
    s.spoolman.link(42);
    s.run();
    s.spoolman.cancel();
    QCOMPARE(s.view().state, State::Idle);
    s.spoolman.answer(true); // too late
    s.run();
    QCOMPARE(s.server.spools[1].tags.size(), std::size_t(1));
}

void TestDeviceSpoolman::linkMoveFails()
{
    Setup s;
    s.listed();
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    s.spoolman.link(42);
    s.run();
    s.server.failAt = 3; // the POST after the DELETE
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QVERIFY(s.text().find("now not linked to anything") != std::string::npos);
    QVERIFY(!s.view().ownerKnown && !s.view().listed);
    // Again, now without a question
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.spools[0].tags.size(), std::size_t(1));
}

// The authority is read once, before step one
void TestDeviceSpoolman::linkMoveKeepsAuthority()
{
    Setup s;
    s.listed();
    s.card.files[Spoolman::CaPath] = "made up";
    s.spoolman.setUp("https://spoolman.local", {}, {});
    s.run();
    s.spoolman.load(false);
    s.run();
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    s.spoolman.link(42);
    s.run();
    QCOMPARE(s.view().state, State::Ask);
    s.card.readFaults = 1;
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.ca, "made up");
    QCOMPARE(s.card.readFaults, 1); // not even tried
    QCOMPARE(s.server.spools[0].tags.size(), std::size_t(1));
}

void TestDeviceSpoolman::linkWritesUndisturbed()
{
    Setup s;
    s.listed();
    s.spoolman.setTag(Uid);
    s.run();
    s.server.silent = true;
    s.spoolman.link(42);
    s.run();
    s.spoolman.cancel();
    s.spoolman.setTag("04CCCCCCCCCCCC");
    s.spoolman.link(17);
    s.spoolman.unlink();
    s.spoolman.retry();
    QVERIFY(s.spoolman.isWriting());
    QCOMPARE(s.view().uid, Uid);
    QCOMPARE(s.server.abandoned, 0);
    s.server.silent = false;
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
}

void TestDeviceSpoolman::unlink()
{
    Setup s;
    s.listed();
    s.spoolman.unlink(); // no tag
    QVERIFY(s.server.calls().empty());
    s.server.spools[1].tags.push_back("04DDDDDDDDDDDD");
    s.spoolman.load(false);
    s.run();
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    s.online = false;
    s.run();
    s.spoolman.unlink();
    QCOMPARE(s.view().code, "offline"); // before the question
    s.online = true;
    s.run();
    s.server.calls();
    s.spoolman.unlink();
    QCOMPARE(s.view().question.id, "spoolman-unlink");
    QVERIFY(!s.spoolman.isWriting());
    s.spoolman.answer(false);
    QCOMPARE(s.view().state, State::Idle);
    QVERIFY(s.view().spool && s.view().spool->id == 17 && s.view().listed);
    QVERIFY(s.server.calls().empty());
    s.spoolman.unlink();
    s.spoolman.answer(true);
    QVERIFY(s.spoolman.isWriting());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.text(), "Tag 04AAAAAAAAAAAA unlinked from spool 17.");
    // Only this tag
    QCOMPARE(s.server.spools[1].tags, std::vector<std::string>{"04DDDDDDDDDDDD"});
    QCOMPARE(s.view().spools[1].tags.size(), std::size_t(1));
    QVERIFY(s.view().ownerKnown && !s.view().spool);
    // The next tag stays in the list
    s.spoolman.setTag("04DDDDDDDDDDDD");
    s.run();
    QCOMPARE(s.view().spool->id, 17);
    QCOMPARE(s.view().spools[1].tags.size(), std::size_t(1));
}

void TestDeviceSpoolman::unlinkFails()
{
    Setup s;
    s.listed();
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    s.server.failAt = 2;
    s.spoolman.unlink();
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "http");
    QVERIFY(s.view().message.render().find("HTTP 500") != std::string::npos);
    QVERIFY(!s.view().ownerKnown && !s.view().listed);
    QCOMPARE(s.server.spools[1].tags.size(), std::size_t(1));
    s.spoolman.retry(); // asks again
    QCOMPARE(s.view().question.id, "spoolman-unlink");
}

// Its new owner is not known yet
void TestDeviceSpoolman::unlinkMovedTag()
{
    Setup s;
    s.listed();
    s.spoolman.setTag("04AAAAAAAAAAAA");
    s.run();
    s.server.spools[1].tags.clear();
    s.server.spools[0].tags = {"04AAAAAAAAAAAA"};
    s.spoolman.unlink();
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(!s.view().ownerKnown && !s.view().listed);
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().spool->id, 42);
}

void TestDeviceSpoolman::weigh_data()
{
    QTest::addColumn<QString>("known"); // JSON of the spool
    QTest::addColumn<double>("scale");
    QTest::addColumn<double>("empty");
    QTest::addColumn<QString>("sent");
    const QString full = u"\"remaining_weight\":640,\"initial_weight\":1000"_s;
    const QString measure = u"{\"weight\":%1}"_s;
    QTest::newRow("all known") << full + u",\"spool_weight\":193"_s << 408. << 193. << measure.arg(408);
    QTest::newRow("other spool") << full + u",\"spool_weight\":250"_s << 408. << 193.
                                 << u"{\"spool_weight\":193} "_s + measure.arg(408);
    QTest::newRow("empty spool new") << full << 408. << 193. << u"{\"spool_weight\":193} "_s + measure.arg(408);
    QTest::newRow("no full weight") << QString() << 408. << 193.
                                    << u"{\"initial_weight\":215,\"spool_weight\":193} "_s + measure.arg(408);
    QTest::newRow("nothing left") << full + u",\"spool_weight\":193"_s << 193. << 193. << measure.arg(193);
}

void TestDeviceSpoolman::weigh()
{
    QFETCH(QString, known);
    QFETCH(double, scale);
    QFETCH(double, empty);
    QFETCH(QString, sent);
    Setup s;
    s.server.spools[0].rest = known.toStdString();
    s.listed();
    s.server.measured = scale - empty;
    s.spoolman.weigh(s.view().spools[0], scale, empty);
    QVERIFY(s.spoolman.isWriting());
    s.spoolman.cancel(); // too late
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.view().action, Action::Weigh);
    QCOMPARE(s.text(), "Spool 42: " + osc::numberText(scale - empty) + " g left.");
    QString bodies;
    for (const std::string &body : s.server.bodies)
        bodies += (bodies.isEmpty() ? u""_s : u" "_s) + QString::fromStdString(body);
    QCOMPARE(bodies, sent);
    const std::string calls = s.server.calls();
    QVERIFY2(calls.find("PUT /api/v1/spool/42/measure") != std::string::npos, calls.c_str());
    // The list knows it without loading again
    const osc::spoolman::Spool &spool = s.view().spools[0];
    QCOMPARE(*spool.remainingWeight, scale - empty);
    QCOMPARE(*spool.values.emptySpool, empty);
    QVERIFY(spool.fullWeight >= scale - empty && s.view().listed);
    QVERIFY(!s.view().spools[1].remainingWeight);
    s.run();
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::weighFails()
{
    Setup s;
    s.listed();
    const double before = *s.view().spools[0].remainingWeight;
    s.online = false;
    s.run();
    s.spoolman.weigh(s.view().spools[0], 408, 193);
    s.run();
    QCOMPARE(s.view().code, "offline");
    s.online = true;
    s.run();
    s.server.failAt = 2; // the weighing itself
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().action, Action::Weigh);
    QCOMPARE(*s.view().spools[0].remainingWeight, before);
    // Again with the same numbers
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(*s.view().spools[0].remainingWeight, 215.);
}

void TestDeviceSpoolman::retire()
{
    Setup s;
    s.listed();
    s.spoolman.retire(s.view().spools[1]);
    QCOMPARE(s.view().state, State::Ask);
    QCOMPARE(s.view().question.id, "spoolman-empty");
    QVERIFY(s.view().question.text.render().find("spool 17 (Bambu Lab PLA Bambu Green)") != std::string::npos);
    s.run();
    QVERIFY(s.server.calls().empty()); // nothing before the answer
    s.spoolman.answer(false);
    s.run();
    QCOMPARE(s.view().state, State::Idle);
    QVERIFY(s.server.calls().empty() && s.view().listed);
    s.spoolman.retire(s.view().spools[1]);
    s.spoolman.answer(true);
    QVERIFY(s.spoolman.isWriting());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.text(), "Spool 17 is in the archive.");
    QCOMPARE(s.server.calls(), "DELETE /api/v1/spool/17/tag/04AAAAAAAAAAAA, PATCH /api/v1/spool/17");
    QVERIFY(s.server.spools[1].archived && s.server.spools[1].tags.empty());
    QVERIFY(!s.view().listed);
    s.spoolman.reload();
    s.run();
    QCOMPARE(s.view().spools.size(), std::size_t(1));
}

void TestDeviceSpoolman::retireFails()
{
    Setup s;
    s.listed();
    s.server.failAt = 1; // the tag stays linked
    s.spoolman.retire(s.view().spools[1]);
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QVERIFY(!s.server.spools[1].archived);
    QCOMPARE(s.server.spools[1].tags.size(), std::size_t(1));
    QVERIFY(!s.view().listed); // maybe done in part
    s.spoolman.retry();
    s.spoolman.answer(true);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(s.server.spools[1].archived);
    // Nobody answers: nothing happens
    s.spoolman.reload();
    s.run();
    s.server.calls();
    s.spoolman.retire(s.view().spools[0]);
    s.run();
    s.nowMs += 1000000;
    s.run();
    QCOMPARE(s.view().state, State::Idle);
    QVERIFY(s.server.calls().empty() && !s.server.spools[0].archived);
}

void TestDeviceSpoolman::cancel()
{
    Setup s;
    s.setUp();
    s.server.silent = true;
    s.spoolman.load(false);
    s.run();
    s.spoolman.cancel();
    QCOMPARE(s.view().state, State::Idle);
    QCOMPARE(s.server.abandoned, 1);
    s.server.silent = false;
    s.run();
    QVERIFY(!s.view().listed);
    // An owner search stays cancelled
    s.spoolman.load(false);
    s.run();
    s.server.silent = true;
    s.spoolman.setTag(Uid);
    s.run();
    s.spoolman.cancel();
    s.server.silent = false;
    s.server.calls();
    s.run();
    QCOMPARE(s.view().state, State::Idle);
    QVERIFY(s.server.calls().empty() && !s.view().ownerKnown);
}

void TestDeviceSpoolman::search_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QList<int>>("found");
    QTest::newRow("all") << u""_s << QList<int>{0, 1, 2};
    QTest::newRow("spaces") << u"  "_s << QList<int>{0, 1, 2};
    QTest::newRow("number") << u"42"_s << QList<int>{0};
    QTest::newRow("hash") << u"#9"_s << QList<int>{2};
    QTest::newRow("maker") << u"bambu"_s << QList<int>{0, 1};
    QTest::newRow("material") << u"petg"_s << QList<int>{2};
    QTest::newRow("words") << u"pla green"_s << QList<int>{1};
    QTest::newRow("any order") << u"WHITE  lab"_s << QList<int>{0};
    QTest::newRow("accents") << u"grün"_s << QList<int>{2};
    QTest::newRow("none") << u"bambu petg"_s << QList<int>{};
}

void TestDeviceSpoolman::search()
{
    QFETCH(QString, text);
    QFETCH(QList<int>, found);
    std::vector<osc::spoolman::Spool> spools(3);
    spools[0].id = 42;
    spools[0].vendor = "Bambu Lab";
    spools[0].material = "PLA";
    spools[0].filament = "Jade White";
    spools[1] = spools[0];
    spools[1].id = 17;
    spools[1].filament = "Bambu Green";
    spools[2].id = 9;
    spools[2].material = "PETG";
    spools[2].filament = "Dunkelgrün";
    const std::vector<int> rows = osd::searchSpools(spools, text.toStdString());
    QCOMPARE(QList<int>(rows.begin(), rows.end()), found);
}

void TestDeviceSpoolman::longList()
{
    Setup s;
    s.server.spools.clear();
    for (int i = 1; i <= 3000; ++i)
        s.server.spools.push_back({i, pla("Color " + std::to_string(i)), false, {}, {}});
    s.setUp();
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().spools.size(), std::size_t(3000));
    QCOMPARE(osd::searchSpools(s.view().spools, "color 2999").size(), std::size_t(1));
}

QTEST_GUILESS_MAIN(TestDeviceSpoolman)

#include "tst_devicespoolman.moc"

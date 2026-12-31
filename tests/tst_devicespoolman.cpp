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
using osc::spoolman::Choice;

namespace {

const std::string Address = "http://spoolman.local:7912";
const std::string Password = "correct horse"; // made up
const std::string Uid = "04A1B2C3D4E5F6";

std::string pla(const std::string &name = "Jade White")
{
    return R"("name":")" + name + R"(","material":"PLA","color_hex":"FFFFFF","vendor":{"name":"Bambu Lab"})";
}

// Read from a tag: fits the spool 42
osc::filamenttag::TagValues whiteTag()
{
    osc::filamenttag::TagValues tag;
    tag.brand = "Bambu Lab";
    tag.material = "PLA";
    tag.color = "Jade White";
    tag.hex = "FFFFFF";
    tag.weight = "1000";
    tag.diameter = "1.75";
    return tag;
}

const char WhiteCatalog[] = R"({"id":"white","manufacturer":"Bambu Lab","name":"Jade White","material":"PLA",)"
                            R"("density":1.24,"weight":1000,"diameter":1.75,"color_hex":"FFFFFF"})";
const std::string Searched =
    "GET /api/v1/external/filament/search?query=Bambu%20Lab%20PLA&limit=100&offset=0";

// Device after its start
struct Setup
{
    FakeCard card;
    FakeVault vault;
    FakeServer server;
    Spoolman spoolman{server.http(), Secrets(card.storage(), vault.hooks()), card.storage(), "omnispool-0a0b0c"};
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
    const osc::spoolman::Spool &spool(int id) const // listed
    {
        static const osc::spoolman::Spool none;
        const auto &all = view().spools;
        const auto found = std::find_if(all.begin(), all.end(), [id](const auto &one) { return one.id == id; });
        return found == all.end() ? none : *found;
    }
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
    // Filament in Spoolman, else in SpoolmanDB
    void offered(bool known)
    {
        if (known)
            server.filaments.push_back({142, pla(), false, {}, {}});
        else
            server.catalog = {WhiteCatalog};
        listed();
        spoolman.offer(Uid, whiteTag());
        run();
        QCOMPARE(view().state, State::Done);
        QCOMPARE(view().offer.chosen, 0);
        server.calls();
    }
    // As the start screen does: again and again
    void lookAt(const std::string &uid)
    {
        for (int i = 0; i < 20; ++i) {
            spoolman.lookAt(uid);
            spoolman.tick(online, nowMs);
        }
    }
};

const std::string Linked = "04AAAAAAAAAAAA"; // to spool 17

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
    void lookAt_data();
    void lookAt();
    void lookAtUnasked_data();
    void lookAtUnasked();
    void lookAtLater();
    void lookAtOldList();
    void lookAtWaits();
    void lookAtAnswerLate();
    void lookAtFails_data();
    void lookAtFails();
    void lookAtPause();
    void lookAtPauseEnds_data();
    void lookAtPauseEnds();
    void link();
    void linkNotInList();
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
    void weighOwner();
    void places();
    void placesFail_data();
    void placesFail();
    void placesWait();
    void relocate_data();
    void relocate();
    void relocateFails_data();
    void relocateFails();
    void retire();
    void retireFails();
    void cancel();
    void offer();
    void offerOwner_data();
    void offerOwner();
    void offerFails_data();
    void offerFails();
    void offerCancelled();
    void offerCardInserted();
    void createSpool();
    void createFilament();
    void createLinks();
    void createUndisturbed();
    void createTriedAgain_data();
    void createTriedAgain();
    void createMoveDeclined();
    void createTakenMeanwhile();
    void createOtherServer();
    void search_data();
    void search();
    void withoutTag_data();
    void withoutTag();
    void sorted();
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
    const osc::spoolman::Spool &spool = s.spool(42);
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
    QCOMPARE(s.spool(17).values.emptySpool.value_or(-1), 190.0);
    QCOMPARE(s.spool(17).fullWeight, 0.0);
    QCOMPARE(s.spool(17).values.bedTemp, 0);
    QCOMPARE(s.spool(17).values.density, 0.0);
    // Unusable values do not refuse the list
    QCOMPARE(s.spool(17).values.extruderTemp, 0);
    QCOMPARE(s.spool(17).values.weight, 0.0);
    QCOMPARE(s.spool(17).values.diameter, 0.0);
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
    QVERIFY(s.view().archived && s.spool(9).archived);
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

void TestDeviceSpoolman::lookAt_data()
{
    QTest::addColumn<QByteArray>("uid");
    QTest::addColumn<int>("spool");
    QTest::addColumn<int>("filament");
    QTest::newRow("spool") << "04:aa:aa:aa:aa:aa:aa"_ba << 17 << 0;
    QTest::newRow("archived") << "04BBBBBBBBBBBB"_ba << 9 << 0;
    QTest::newRow("filament") << "04CCCCCCCCCCCC"_ba << 0 << 7;
    QTest::newRow("not linked") << QByteArray::fromStdString(Uid) << 0 << 0;
}

// One request per tag, without the list
void TestDeviceSpoolman::lookAt()
{
    QFETCH(QByteArray, uid);
    QFETCH(int, spool);
    QFETCH(int, filament);
    Setup s;
    s.setUp();
    s.server.calls();
    s.lookAt(uid.toStdString());
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
    const std::string sent = osc::spoolman::normalizeUid(uid.toStdString());
    QCOMPARE(s.server.scanned, R"({"reader_id":"omnispool-0a0b0c","uid":")" + sent + "\"}");
    QCOMPARE(s.view().action, Action::Find);
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(s.view().ownerKnown && s.view().message.isEmpty());
    QCOMPARE(s.view().uid, sent);
    QCOMPARE(s.view().spool ? s.view().spool->id : 0, spool);
    QCOMPARE(s.view().filament ? s.view().filament->id : 0, filament);
    // Placed again: one more
    s.lookAt({});
    QVERIFY(s.server.calls().empty() && !s.view().ownerKnown && s.view().uid.empty());
    s.lookAt(uid.toStdString());
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
}

void TestDeviceSpoolman::lookAtUnasked_data()
{
    QTest::addColumn<QByteArray>("uid");
    QTest::addColumn<bool>("server");
    QTest::addColumn<bool>("online");
    const QByteArray uid = QByteArray::fromStdString(Linked);
    QTest::newRow("no server") << uid << false << true;
    QTest::newRow("no Wi-Fi") << uid << true << false;
    QTest::newRow("no tag") << QByteArray() << true << true;
    QTest::newRow("no UID") << "xyz"_ba << true << true;
}

void TestDeviceSpoolman::lookAtUnasked()
{
    QFETCH(QByteArray, uid);
    QFETCH(bool, server);
    QFETCH(bool, online);
    Setup s;
    if (server)
        s.setUp();
    s.server.calls();
    s.online = online;
    s.run();
    s.lookAt(uid.toStdString());
    QVERIFY(s.server.calls().empty());
    QVERIFY(!s.view().ownerKnown);
    QVERIFY(s.view().state != State::Failed && s.view().state != State::Working);
}

// Nothing is lost by waiting
void TestDeviceSpoolman::lookAtLater()
{
    Setup s;
    s.setUp();
    s.online = false;
    s.run();
    s.server.calls();
    s.lookAt(Linked);
    s.online = true;
    s.lookAt(Linked);
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
    QCOMPARE(s.view().spool->id, 17);

    // http:// with a login: not before the question
    Setup login;
    login.setUp("me", Password);
    Spoolman again(login.server.http(), login.secrets(), login.card.storage());
    again.begin();
    login.server.calls();
    const auto look = [&again] {
        for (int i = 0; i < 20; ++i) {
            again.lookAt(Linked);
            again.tick(true, 0);
        }
    };
    look();
    QCOMPARE(again.view().state, State::Idle);
    QVERIFY(login.server.calls().empty());
    again.load(false);
    QCOMPARE(again.view().state, State::Ask);
    look(); // the question stays
    QCOMPARE(again.view().state, State::Ask);
    again.answer(true);
    look();
    QCOMPARE(login.server.calls(), "GET /api/v1/spool"); // knows the tag, too
    QCOMPARE(again.view().spool->id, 17);
    again.lookAt(Uid);
    again.tick(true, 0);
    QCOMPARE(login.server.calls(), "POST /api/v1/tag/scan");
}

// Linked elsewhere since the list was loaded
void TestDeviceSpoolman::lookAtOldList()
{
    Setup s;
    s.server.spools[1].rest = "\"remaining_weight\":300";
    s.listed();
    s.server.spools[1].rest = "\"remaining_weight\":215";
    s.lookAt(Linked);
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
    QCOMPARE(*s.view().spool->remainingWeight, 215.);
    // The list takes the newer values
    QCOMPARE(*s.spool(17).remainingWeight, 215.);
    QCOMPARE(s.view().spools[0].id, 17); // by number
    QVERIFY(s.view().listed);
    s.server.spools[1].tags.clear();
    s.server.spools[0].tags = {Linked};
    s.lookAt({});
    s.lookAt(Linked);
    QCOMPARE(s.view().spool->id, 42);
}

// Another action first
void TestDeviceSpoolman::lookAtWaits()
{
    Setup s;
    s.setUp();
    s.server.calls();
    s.server.silent = true;
    s.spoolman.load(false);
    s.lookAt(Linked);
    QCOMPARE(s.view().action, Action::List);
    QCOMPARE(s.server.abandoned, 0);
    s.server.silent = false;
    s.lookAt(Linked);
    QCOMPARE(s.server.calls(), "GET /api/v1/spool"); // just loaded: enough
    QCOMPARE(s.view().spool->id, 17);
    // Not in it
    s.server.silent = true;
    s.spoolman.load(false);
    s.lookAt(Uid);
    s.server.silent = false;
    s.lookAt(Uid);
    QCOMPARE(s.server.calls(), "GET /api/v1/spool, POST /api/v1/tag/scan");
    QVERIFY(s.view().listed && s.view().ownerKnown && !s.view().spool);
}

void TestDeviceSpoolman::lookAtAnswerLate()
{
    Setup s;
    s.setUp();
    s.server.silent = true;
    s.lookAt(Linked);
    QCOMPARE(s.view().state, State::Working);
    s.lookAt(Uid); // another tag meanwhile
    QCOMPARE(s.server.abandoned, 1);
    QVERIFY(!s.view().ownerKnown);
    s.lookAt({});
    QCOMPARE(s.view().state, State::Idle);
    s.server.silent = false;
    s.lookAt({});
    QVERIFY(!s.view().ownerKnown && !s.view().spool);
}

void TestDeviceSpoolman::lookAtFails_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<int>("status"); // 0: none
    QTest::addColumn<QByteArray>("version");
    QTest::addColumn<QByteArray>("code");
    const int answer = int(Response::Kind::Answer);
    QTest::newRow("timeout") << int(Response::Kind::Timeout) << 0 << "0.27.1"_ba << "timeout"_ba;
    QTest::newRow("unreachable") << int(Response::Kind::Unreachable) << 0 << "0.27.1"_ba << "network"_ba;
    QTest::newRow("refused") << answer << 401 << "0.27.1"_ba << "http"_ba;
    QTest::newRow("server error") << answer << 500 << "0.27.1"_ba << "http"_ba;
    QTest::newRow("too old") << answer << 0 << "0.26.1"_ba << "too_old"_ba;
}

// Never again for the tag that lies there
void TestDeviceSpoolman::lookAtFails()
{
    QFETCH(int, kind);
    QFETCH(int, status);
    QFETCH(QByteArray, version);
    QFETCH(QByteArray, code);
    Setup s;
    s.server.version = version.toStdString();
    s.setUp();
    s.server.calls();
    s.server.kind = Response::Kind(kind);
    s.server.failAt = status ? 1 : 0;
    s.server.failStatus = status;
    s.nowMs = 1000;
    s.lookAt(Linked);
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, code.toStdString());
    QVERIFY(!s.view().ownerKnown);
    QVERIFY(!s.server.calls().empty());
    s.server.kind = Response::Kind::Answer;
    s.server.version = "0.27.1";
    s.lookAt(Linked);
    s.nowMs += 10 * 60000;
    s.lookAt(Linked);
    QVERIFY(s.server.calls().empty());
    // The next one after the pause
    s.lookAt({});
    s.lookAt(Linked);
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
    QCOMPARE(s.view().spool->id, 17);
}

void TestDeviceSpoolman::lookAtPause()
{
    Setup s;
    s.setUp();
    s.nowMs = 1000;
    s.server.kind = Response::Kind::Unreachable;
    s.lookAt(Uid);
    QCOMPARE(s.view().code, "network");
    s.server.kind = Response::Kind::Answer;
    s.server.calls();
    // Placed within the pause: never asked
    s.nowMs = 60999;
    s.run();
    s.lookAt(Linked);
    QVERIFY(s.server.calls().empty());
    QCOMPARE(s.view().state, State::Idle); // no error of this tag
    s.nowMs = 200000;
    s.lookAt(Linked);
    QVERIFY(s.server.calls().empty());
    s.lookAt(Uid);
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
    // The first moment after it
    s.server.kind = Response::Kind::Unreachable;
    s.lookAt(Linked);
    QCOMPARE(s.view().code, "network");
    s.server.kind = Response::Kind::Answer;
    s.server.calls();
    s.nowMs += 60000;
    s.run();
    s.lookAt(Uid);
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
    // So does a list that fails
    s.server.kind = Response::Kind::Timeout;
    s.spoolman.load(false);
    s.run();
    s.server.kind = Response::Kind::Answer;
    s.server.calls();
    s.lookAt(Linked);
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::lookAtPauseEnds_data()
{
    QTest::addColumn<int>("by");
    QTest::newRow("Wi-Fi back") << 0;
    QTest::newRow("new server") << 1;
    QTest::newRow("list loaded") << 2;
    QTest::newRow("restart") << 3;
}

void TestDeviceSpoolman::lookAtPauseEnds()
{
    QFETCH(int, by);
    Setup s;
    s.setUp();
    s.nowMs = 1000;
    s.server.kind = Response::Kind::Unreachable;
    s.lookAt(Uid);
    s.server.kind = Response::Kind::Answer;
    s.server.calls();
    if (by == 0) {
        s.online = false;
        s.lookAt(Uid);
        s.online = true;
        s.lookAt(Uid); // still not the lying one
        QVERIFY(s.server.calls().empty());
    } else if (by == 1) {
        s.spoolman.setUp("http://other:7912", {}, {});
        s.run();
    } else if (by == 2) {
        s.spoolman.load(false);
        s.run();
    } else {
        s.spoolman.begin();
    }
    s.server.calls();
    s.lookAt(Linked); // still within the 60 s
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
    QCOMPARE(s.view().spool->id, 17);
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
    QVERIFY(osd::hasTag(s.spool(42), Uid));
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
    QCOMPARE(s.server.calls(), "GET /api/v1/info, POST /api/v1/spool/42/tag");
    // Known already: no further search
    s.run();
    QVERIFY(s.server.calls().empty());
}

// Picked before the list was loaded
void TestDeviceSpoolman::linkNotInList()
{
    Setup s;
    s.setUp();
    s.spoolman.setTag(Uid);
    s.spoolman.link(42);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QVERIFY(!s.view().ownerKnown && !s.view().listed); // not "not linked"
    s.spoolman.load(false);
    s.run();
    QCOMPARE(s.view().spool->id, 42);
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
    QVERIFY(osd::hasTag(s.spool(42), "04AAAAAAAAAAAA") && s.spool(17).tags.empty());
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
    QCOMPARE(s.spool(17).tags.size(), std::size_t(1));
    QVERIFY(s.view().ownerKnown && !s.view().spool);
    // The next tag stays in the list
    s.spoolman.setTag("04DDDDDDDDDDDD");
    s.run();
    QCOMPARE(s.view().spool->id, 17);
    QCOMPARE(s.spool(17).tags.size(), std::size_t(1));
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
    s.spoolman.weigh(s.spool(42), scale, empty);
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
    const osc::spoolman::Spool &spool = s.spool(42);
    QCOMPARE(*spool.remainingWeight, scale - empty);
    QCOMPARE(*spool.values.emptySpool, empty);
    QVERIFY(spool.fullWeight >= scale - empty && s.view().listed);
    QVERIFY(!s.spool(17).remainingWeight);
    s.run();
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::weighFails()
{
    Setup s;
    s.listed();
    const double before = *s.spool(42).remainingWeight;
    s.online = false;
    s.run();
    s.spoolman.weigh(s.spool(42), 408, 193);
    s.run();
    QCOMPARE(s.view().code, "offline");
    s.online = true;
    s.run();
    s.server.failAt = 2; // the weighing itself
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().action, Action::Weigh);
    QCOMPARE(*s.spool(42).remainingWeight, before);
    // Again with the same numbers
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(*s.spool(42).remainingWeight, 215.);
}

// The tag's owner has the new weight, too
void TestDeviceSpoolman::weighOwner()
{
    Setup s;
    s.setUp();
    s.lookAt(Linked);
    s.server.measured = 215;
    s.spoolman.weigh(*s.view().spool, 408, 193);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(*s.view().spool->remainingWeight, 215.);
    QCOMPARE(*s.view().spool->values.emptySpool, 193.);
    QCOMPARE(s.spoolman.saved().id, 17);
    QCOMPARE(*s.spoolman.saved().remainingWeight, 215.);
    QVERIFY(s.view().spools.empty() && s.view().ownerKnown);
}

void TestDeviceSpoolman::places()
{
    Setup s;
    s.listed();
    s.server.locations = {"Shelf 2", "Shelf 1"};
    s.spoolman.places();
    s.run();
    QCOMPARE(s.server.calls(), "GET /api/v1/setting/locations");
    QCOMPARE(s.view().state, State::Idle);
    QCOMPARE(s.view().locations, (std::vector<std::string>{"Shelf 2", "Shelf 1"}));
    QVERIFY(s.view().listed);
    s.run(); // once
    QVERIFY(s.server.calls().empty());
    s.server.locations.clear();
    s.spoolman.places();
    s.run();
    QVERIFY(s.view().locations.empty());
    // Another server has others
    s.server.locations = {"Shelf 2"};
    s.spoolman.places();
    s.run();
    QCOMPARE(s.view().locations.size(), std::size_t(1));
    s.spoolman.setUp("http://other:7912", {}, {});
    s.run();
    QVERIFY(s.view().locations.empty());
}

void TestDeviceSpoolman::placesFail_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<int>("status"); // 0: none
    QTest::newRow("timeout") << int(Response::Kind::Timeout) << 0;
    QTest::newRow("unreachable") << int(Response::Kind::Unreachable) << 0;
    QTest::newRow("not known") << int(Response::Kind::Answer) << 404;
    QTest::newRow("no Wi-Fi") << -1 << 0;
}

// Not worth a message
void TestDeviceSpoolman::placesFail()
{
    QFETCH(int, kind);
    QFETCH(int, status);
    Setup s;
    s.listed();
    if (kind < 0)
        s.online = false;
    else
        s.server.kind = Response::Kind(kind);
    s.server.failAt = status ? 1 : 0;
    s.server.failStatus = status;
    s.spoolman.places();
    s.run();
    QCOMPARE(s.view().state, State::Idle);
    QVERIFY(s.view().locations.empty() && s.view().listed);
    s.server.calls();
    s.run(); // not again
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::placesWait()
{
    Setup s;
    s.setUp();
    s.server.calls();
    s.server.locations = {"Shelf 1"};
    s.server.silent = true;
    s.spoolman.load(false);
    s.run();
    s.spoolman.places();
    s.run();
    QCOMPARE(s.view().action, Action::List);
    s.server.silent = false;
    s.run();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool, GET /api/v1/setting/locations");
    QCOMPARE(s.view().locations.size(), std::size_t(1));
    // A failed list is still to be seen
    s.server.silent = true;
    s.spoolman.load(false);
    s.run();
    s.spoolman.places();
    s.server.silent = false;
    s.server.kind = Response::Kind::Timeout;
    s.run();
    s.server.kind = Response::Kind::Answer;
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().action, Action::List);
    QCOMPARE(s.server.calls(), "GET /api/v1/spool");
    // Not needed after the next action, or left
    s.spoolman.places();
    s.spoolman.relocate(s.spool(42), "Shelf 1");
    s.run();
    QCOMPARE(s.server.calls(), "PATCH /api/v1/spool/42");
    QCOMPARE(s.view().action, Action::Relocate);
    s.spoolman.places();
    s.spoolman.cancel();
    s.run();
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::relocate_data()
{
    QTest::addColumn<QByteArray>("location");
    QTest::addColumn<QByteArray>("saved");
    QTest::addColumn<QByteArray>("text");
    QTest::newRow("new") << "Shelf 2"_ba << "Shelf 2"_ba << "Location of spool 17: Shelf 2"_ba;
    QTest::newRow("spaces") << "  Shelf 2 "_ba << "Shelf 2"_ba << "Location of spool 17: Shelf 2"_ba;
    QTest::newRow("quote") << "Box \"A\""_ba << "Box \"A\""_ba << "Location of spool 17: Box \"A\""_ba;
    QTest::newRow("umlaut") << "Büro"_ba << "Büro"_ba << "Location of spool 17: Büro"_ba;
    QTest::newRow("none") << ""_ba << ""_ba << "Spool 17 has no location now."_ba;
}

void TestDeviceSpoolman::relocate()
{
    QFETCH(QByteArray, location);
    QFETCH(QByteArray, saved);
    QFETCH(QByteArray, text);
    Setup s;
    s.server.spools[1].location = "Shelf 1";
    s.listed();
    s.lookAt(Linked);
    s.server.calls();
    s.spoolman.relocate(s.spool(17), location.toStdString());
    QVERIFY(s.spoolman.isWriting());
    s.spoolman.cancel(); // too late
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.text(), text.toStdString());
    QCOMPARE(s.server.calls(), "PATCH /api/v1/spool/17");
    QCOMPARE(s.server.spools[1].location, saved.toStdString());
    // Known everywhere without loading again
    QCOMPARE(s.spool(17).location, saved.toStdString());
    QCOMPARE(s.view().spool->location, saved.toStdString());
    QCOMPARE(s.spoolman.saved().location, saved.toStdString());
    QVERIFY(s.spool(42).location.empty() && s.view().listed);
    s.run();
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::relocateFails_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("code");
    QTest::newRow("timeout") << int(Response::Kind::Timeout) << 0 << "timeout"_ba;
    QTest::newRow("unreachable") << int(Response::Kind::Unreachable) << 0 << "network"_ba;
    QTest::newRow("refused") << int(Response::Kind::Answer) << 422 << "http"_ba;
    QTest::newRow("deleted") << int(Response::Kind::Answer) << 404 << "http"_ba;
}

void TestDeviceSpoolman::relocateFails()
{
    QFETCH(int, kind);
    QFETCH(int, status);
    QFETCH(QByteArray, code);
    Setup s;
    s.listed();
    s.server.kind = Response::Kind(kind);
    s.server.failAt = status ? 1 : 0;
    s.server.failStatus = status;
    s.spoolman.relocate(s.spool(42), "Shelf 2");
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().action, Action::Relocate);
    QCOMPARE(s.view().code, code.toStdString());
    QVERIFY(!s.text().empty());
    QVERIFY(s.spool(42).location.empty() && !s.view().listed);
    // Again with the same place
    s.server.kind = Response::Kind::Answer;
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.spools[0].location, "Shelf 2");
    QCOMPARE(s.spool(42).location, "Shelf 2");
    // Without Wi-Fi nothing is sent
    s.online = false;
    s.run();
    s.server.calls();
    s.spoolman.relocate(s.spool(42), {});
    QCOMPARE(s.view().code, "offline");
    QVERIFY(s.server.calls().empty());
}

void TestDeviceSpoolman::retire()
{
    Setup s;
    s.listed();
    s.spoolman.retire(s.spool(17));
    QCOMPARE(s.view().state, State::Ask);
    QCOMPARE(s.view().question.id, "spoolman-empty");
    QVERIFY(s.view().question.text.render().find("spool 17 (Bambu Lab PLA Bambu Green)") != std::string::npos);
    s.run();
    QVERIFY(s.server.calls().empty()); // nothing before the answer
    s.spoolman.answer(false);
    s.run();
    QCOMPARE(s.view().state, State::Idle);
    QVERIFY(s.server.calls().empty() && s.view().listed);
    s.spoolman.retire(s.spool(17));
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
    s.spoolman.retire(s.spool(17));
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
    s.spoolman.retire(s.spool(42));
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

// Only reads
void TestDeviceSpoolman::offer()
{
    Setup s;
    s.server.filaments.push_back({142, pla(), false, {}, {}});
    s.listed();
    s.spoolman.offer("04:a1:b2:c3:d4:e5:f6", whiteTag());
    QCOMPARE(s.view().state, State::Working);
    QCOMPARE(s.view().action, Action::Offer);
    QVERIFY(!s.spoolman.isWriting() && s.view().offer.uid.empty());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.calls(),
             "GET /api/v1/info, GET /api/v1/spool?allow_archived=true, GET /api/v1/filament, " + Searched);
    QVERIFY(s.view().ownerKnown && !s.view().spool && !s.view().filament && s.text().empty());
    const osc::spoolman::Offer &offer = s.view().offer;
    QCOMPARE(offer.uid, Uid);
    QCOMPARE(offer.tag.color, "Jade White");
    QCOMPARE(offer.choices.size(), std::size_t(2));
    QVERIFY(offer.choices[0].kind == Choice::Kind::Filament && offer.choices[0].filament.id == 142);
    QVERIFY(offer.choices[1].kind == Choice::Kind::Spool && offer.choices[1].spool.id == 42);
    QCOMPARE(offer.chosen, 0);
    QCOMPARE(offer.filaments.size(), std::size_t(2));
    // No search for its owner behind it
    s.run();
    QVERIFY(s.server.calls().empty() && s.view().listed);
    QCOMPARE(s.view().spools.size(), std::size_t(2));
    // Not in Spoolman: read element by element, too
    s.server.filaments.pop_back();
    s.server.catalog = {WhiteCatalog, R"({"id":"other","manufacturer":"Acme","name":"Red","material":"PLA"})"};
    s.spoolman.offer(Uid, whiteTag());
    QVERIFY(s.view().offer.choices.empty()); // the old one is gone
    s.run();
    QCOMPARE(s.view().offer.choices.size(), std::size_t(1));
    QVERIFY(s.view().offer.choices[0].kind == Choice::Kind::New);
    QCOMPARE(s.view().offer.choices[0].filament.externalId, "white");
    QCOMPARE(s.view().offer.chosen, 0);
    // Broken catalog: as none
    s.server.catalog = {"\"Bambu Lab PLA\""}; // no entry
    s.server.materials = R"([{"material":"PLA","density":1.24}])";
    s.spoolman.offer(Uid, whiteTag());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.view().offer.choices.size(), std::size_t(1));
    QVERIFY(s.view().offer.choices[0].filament.externalId.empty());
}

void TestDeviceSpoolman::offerOwner_data()
{
    QTest::addColumn<QByteArray>("uid");
    QTest::addColumn<int>("spool");
    QTest::addColumn<int>("filament");
    QTest::addColumn<QByteArray>("text");
    QTest::newRow("spool") << "04AAAAAAAAAAAA"_ba << 17 << 0 << "Tag 04AAAAAAAAAAAA belongs to spool 17."_ba;
    QTest::newRow("archived") << "04BBBBBBBBBBBB"_ba << 9 << 0 << "Tag 04BBBBBBBBBBBB belongs to spool 9."_ba;
    QTest::newRow("filament") << "04CCCCCCCCCCCC"_ba << 0 << 7
                              << "Tag 04CCCCCCCCCCCC belongs to filament 7 (Vendor A - Silk)."_ba;
}

void TestDeviceSpoolman::offerOwner()
{
    QFETCH(QByteArray, uid);
    QFETCH(int, spool);
    QFETCH(int, filament);
    QFETCH(QByteArray, text);
    Setup s;
    s.listed();
    s.spoolman.offer(uid.toStdString(), whiteTag());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.text(), text.toStdString());
    QCOMPARE(s.view().spool ? s.view().spool->id : 0, spool);
    QCOMPARE(s.view().filament ? s.view().filament->id : 0, filament);
    QVERIFY(s.view().ownerKnown && s.view().offer.uid.empty());
    s.server.calls();
    // Nothing to create then
    s.spoolman.create({}, 1000);
    s.run();
    QCOMPARE(s.view().action, Action::Offer);
    QVERIFY(s.server.calls().empty() && s.server.posted.empty());
}

void TestDeviceSpoolman::offerFails_data()
{
    QTest::addColumn<int>("kind"); // -1: no Wi-Fi, -2: too old
    QTest::addColumn<int>("at");   // failing request, 0: none
    QTest::addColumn<QByteArray>("code");
    const int answer = int(Response::Kind::Answer);
    QTest::newRow("no Wi-Fi") << -1 << 0 << "offline"_ba;
    QTest::newRow("too old") << -2 << 0 << "too_old"_ba;
    QTest::newRow("unreachable") << int(Response::Kind::Unreachable) << 0 << "network"_ba;
    QTest::newRow("timeout") << int(Response::Kind::Timeout) << 0 << "timeout"_ba;
    QTest::newRow("version") << answer << 1 << "http"_ba;
    QTest::newRow("spools") << answer << 2 << "http"_ba;
    QTest::newRow("filaments") << answer << 3 << "http"_ba;
}

void TestDeviceSpoolman::offerFails()
{
    QFETCH(int, kind);
    QFETCH(int, at);
    QFETCH(QByteArray, code);
    Setup s;
    s.server.filaments.push_back({142, pla(), false, {}, {}});
    s.listed();
    if (kind == -1)
        s.online = false;
    else if (kind == -2)
        s.server.version = "0.26.1";
    else
        s.server.kind = Response::Kind(kind);
    s.run();
    s.server.calls();
    s.server.failAt = at;
    s.spoolman.offer(Uid, whiteTag());
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().action, Action::Offer);
    QCOMPARE(s.view().code, code.toStdString());
    QVERIFY(!s.text().empty() && s.view().offer.uid.empty() && !s.view().ownerKnown);
    QVERIFY(s.view().listed); // nothing was changed
    s.run(); // not again by itself
    QCOMPARE(int(s.server.lines.size()), kind == -1 ? 0 : at ? at : 1);
    // The same tag and values once more
    s.online = true;
    s.server.kind = Response::Kind::Answer;
    s.server.version = "0.27.1";
    s.run();
    s.spoolman.retry();
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.view().offer.uid, Uid);
    QCOMPARE(s.view().offer.choices.size(), std::size_t(2));
    QVERIFY(s.server.posted.empty());
}

void TestDeviceSpoolman::offerCancelled()
{
    Setup s;
    s.listed();
    s.server.silent = true;
    s.spoolman.offer(Uid, whiteTag());
    s.run();
    s.spoolman.cancel();
    QCOMPARE(s.view().state, State::Idle);
    QCOMPARE(s.server.abandoned, 1);
    s.server.silent = false;
    s.server.calls();
    s.run();
    QVERIFY(s.server.calls().empty() && s.view().offer.uid.empty() && !s.view().ownerKnown);
    // Left later: it only takes memory
    s.spoolman.offer(Uid, whiteTag());
    s.run();
    QVERIFY(!s.view().offer.filaments.empty());
    s.spoolman.cancel();
    QVERIFY(s.view().offer.uid.empty() && s.view().offer.filaments.empty());
    // A tag without filament data
    s.server.calls();
    s.spoolman.offer(Uid, {});
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.text(), "There is no filament data on this tag.");
    QVERIFY(s.server.calls().empty());
}

// The start was without it
void TestDeviceSpoolman::offerCardInserted()
{
    Setup s;
    s.setUp();
    s.card.state = osd::Storage::State::NoCard;
    Spoolman again(s.server.http(), s.secrets(), s.card.storage());
    again.begin();
    again.tick(true, 0);
    again.offer(Uid, whiteTag());
    QCOMPARE(again.view().state, State::Failed);
    QCOMPARE(again.view().code, "secret");
    s.card.state = osd::Storage::State::Ready;
    again.retry();
    for (int i = 0; i < 20; ++i)
        again.tick(true, 0);
    QCOMPARE(again.view().state, State::Done);
    QCOMPARE(again.view().offer.uid, Uid);
}

void TestDeviceSpoolman::createSpool()
{
    Setup s;
    s.offered(true);
    s.spoolman.create(s.view().offer.choices[0], 750);
    QVERIFY(s.spoolman.isWriting());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.view().action, Action::Create);
    QCOMPARE(s.text(), "Spool #43 created and linked to the tag.");
    QCOMPARE(s.server.calls(),
             "GET /api/v1/spool?allow_archived=true, POST /api/v1/spool, POST /api/v1/spool/43/tag");
    QCOMPARE(s.server.posted.size(), std::size_t(1));
    osc::JsonObject body;
    QVERIFY(corebridge::parseJsonObject(s.server.posted[0], &body));
    QCOMPARE(osc::intAt(body, "filament_id"), 142);
    QCOMPARE(osc::intAt(body, "initial_weight"), 750);
    // Known before the list is loaded
    const osc::spoolman::Spool saved = s.spoolman.saved();
    QCOMPARE(saved.id, 43);
    QCOMPARE(saved.filamentId, 142);
    QCOMPARE(saved.filament, "Jade White");
    QCOMPARE(saved.vendor, "Bambu Lab");
    QVERIFY(saved.fullWeight == 750 && !saved.weightOfFilament);
    QCOMPARE(saved.tags, std::vector<std::string>{Uid});
    QCOMPARE(s.view().spool->id, 43);
    QVERIFY(s.view().ownerKnown && !s.view().listed && s.view().offer.uid.empty());
    s.spoolman.reload();
    s.run();
    QCOMPARE(s.view().spool->id, 43);
    QVERIFY(osd::hasTag(s.spool(43), Uid) && s.spool(43).remainingWeight == 750.0);
}

// With maker and filament
void TestDeviceSpoolman::createFilament()
{
    Setup s;
    s.offered(false);
    QVERIFY(s.view().offer.choices[0].kind == Choice::Kind::New);
    s.spoolman.create(s.view().offer.choices[0], 1000);
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.calls(), "GET /api/v1/filament, GET /api/v1/spool?allow_archived=true, GET /api/v1/vendor, "
                               "POST /api/v1/vendor, POST /api/v1/filament, POST /api/v1/spool, "
                               "POST /api/v1/spool/43/tag");
    QCOMPARE(s.server.vendors, std::vector<std::string>{"Bambu Lab"});
    QCOMPARE(s.server.filaments.back().id, 8);
    QCOMPARE(s.spoolman.saved().id, 43);
    QCOMPARE(s.spoolman.saved().filament, "Jade White");
    s.spoolman.reload();
    s.run();
    QCOMPARE(s.view().spool->id, 43);
    QCOMPARE(s.view().spool->filamentId, 8);
}

// Only the tag is added
void TestDeviceSpoolman::createLinks()
{
    Setup s;
    s.offered(true);
    s.spoolman.create(s.view().offer.choices[1], 1000);
    QVERIFY(s.spoolman.isWriting());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.text(), "Tag 04A1B2C3D4E5F6 linked to spool 42.");
    QCOMPARE(s.server.calls(), "GET /api/v1/info, POST /api/v1/spool/42/tag");
    QVERIFY(s.server.posted.empty());
    QCOMPARE(s.server.spools.size(), std::size_t(3));
    QCOMPARE(s.spoolman.saved().id, 42);
    QCOMPARE(s.spoolman.saved().remainingWeight.value_or(0), 812.4);
    QCOMPARE(s.spoolman.saved().tags, std::vector<std::string>{Uid});
    QCOMPARE(s.view().spool->id, 42);
    QVERIFY(!s.view().listed);
}

void TestDeviceSpoolman::createUndisturbed()
{
    Setup s;
    s.offered(true);
    s.server.silent = true;
    s.spoolman.create(s.view().offer.choices[0], 1000);
    s.run();
    s.spoolman.cancel();
    s.spoolman.setTag("04CCCCCCCCCCCC");
    s.spoolman.offer("04CCCCCCCCCCCC", whiteTag());
    s.spoolman.create(s.view().offer.choices[1], 1000);
    s.spoolman.retry();
    QVERIFY(s.spoolman.isWriting());
    QCOMPARE(s.view().uid, Uid);
    QCOMPARE(s.server.abandoned, 0);
    s.server.silent = false;
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.server.spools.back().id, 43);
    QCOMPARE(s.server.spools.back().tags, std::vector<std::string>{Uid});
}

void TestDeviceSpoolman::createTriedAgain_data()
{
    QTest::addColumn<bool>("known"); // its filament
    QTest::addColumn<int>("at");     // failing request
    QTest::addColumn<bool>("lost");  // done, but no answer
    for (const bool known : {true, false}) {
        for (int at = 1; at <= (known ? 3 : 7); ++at) {
            for (const bool lost : {false, true})
                QTest::addRow("%s, request %d, %s", known ? "known" : "new", at, lost ? "lost" : "refused")
                    << known << at << lost;
        }
    }
}

// Nothing comes twice
void TestDeviceSpoolman::createTriedAgain()
{
    QFETCH(bool, known);
    QFETCH(int, at);
    QFETCH(bool, lost);
    Setup s;
    s.offered(known);
    s.server.failAt = at;
    s.server.isLost = lost;
    s.spoolman.create(s.view().offer.choices[0], 1000);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().action, Action::Create);
    QCOMPARE(s.view().code, lost ? "timeout" : "http");
    QCOMPARE(int(s.server.lines.size()), at);
    QCOMPARE(s.view().offer.uid, Uid); // for the next try
    // The last one links it
    const bool isMade = at == (known ? 3 : 7);
    QCOMPARE(s.spoolman.saved().id, isMade ? 43 : 0);
    QVERIFY(s.spoolman.saved().tags.empty());
    QCOMPARE(s.text().rfind("Spool #43 was created, but the tag is not linked: ", 0) == 0, isMade);
    // Without an answer to a GET nothing changed
    QCOMPARE(s.view().listed, lost && at <= (known ? 1 : 3));
    s.spoolman.retry();
    QVERIFY(s.spoolman.isWriting());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.text(), "Spool #43 created and linked to the tag.");
    QCOMPARE(s.spoolman.saved().id, 43);
    QCOMPARE(s.server.spools.size(), std::size_t(4));
    QCOMPARE(s.server.filaments.size(), std::size_t(2));
    QCOMPARE(s.server.vendors.size(), std::size_t(known ? 0 : 1));
    QCOMPARE(s.server.spools.back().tags, std::vector<std::string>{Uid});
    QVERIFY(s.view().offer.uid.empty() && !s.view().listed);
}

// Linked elsewhere since the offer
void TestDeviceSpoolman::createMoveDeclined()
{
    Setup s;
    s.offered(true);
    s.server.spools[1].tags = {Uid};
    s.spoolman.create(s.view().offer.choices[1], 1000);
    s.run();
    QCOMPARE(s.view().state, State::Ask);
    QCOMPARE(s.view().question.id, "spoolman-move");
    s.spoolman.answer(false);
    s.run();
    QCOMPARE(s.view().state, State::Idle);
    QCOMPARE(s.view().action, Action::Create);
    QCOMPARE(s.spoolman.saved().id, 0);
    QCOMPARE(s.view().offer.choices.size(), std::size_t(2)); // still to be chosen
    s.spoolman.create(s.view().offer.choices[1], 1000);
    s.run();
    s.spoolman.answer(true);
    QVERIFY(s.spoolman.isWriting());
    s.run();
    QCOMPARE(s.view().state, State::Done);
    QCOMPARE(s.spoolman.saved().id, 42);
    QVERIFY(s.server.spools[1].tags.empty());
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
}

void TestDeviceSpoolman::createTakenMeanwhile()
{
    Setup s;
    s.offered(true);
    s.server.spools[1].tags = {Uid};
    s.spoolman.create(s.view().offer.choices[0], 1000);
    s.run();
    QCOMPARE(s.view().state, State::Failed);
    QCOMPARE(s.view().code, "conflict");
    QCOMPARE(s.text(), "Tag 04A1B2C3D4E5F6 is already linked to spool 17.");
    QVERIFY(s.server.posted.empty() && s.spoolman.saved().id == 0);
    QVERIFY(!s.view().ownerKnown && !s.view().listed);
}

// Its numbers mean nothing there
void TestDeviceSpoolman::createOtherServer()
{
    for (const bool fromPc : {false, true}) {
        Setup s;
        s.offered(true);
        const Choice choice = s.view().offer.choices[0];
        if (fromPc)
            QCOMPARE(s.spoolman.take("http://other:7912", {}, {}, true), Secret::Ok);
        else
            s.spoolman.setUp("http://other:7912", {}, {});
        s.run();
        QVERIFY(s.view().offer.uid.empty() && s.view().offer.filaments.empty());
        s.server.calls();
        s.spoolman.create(choice, 1000);
        s.run();
        QVERIFY(s.view().action != Action::Create);
        QVERIFY(s.server.calls().empty() && s.server.posted.empty());
    }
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
    QTest::newRow("location") << u"SHELF 2"_s << QList<int>{0};
    QTest::newRow("location and maker") << u"bambu shelf"_s << QList<int>{0, 1};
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
    spools[0].location = "Shelf 2";
    spools[1].location = "Shelf 1";
    spools[2].id = 9;
    spools[2].material = "PETG";
    spools[2].filament = "Dunkelgrün";
    const std::vector<int> rows = osc::spoolman::searchSpools(spools, text.toStdString());
    QCOMPARE(QList<int>(rows.begin(), rows.end()), found);
}

void TestDeviceSpoolman::withoutTag_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QList<int>>("found");
    QTest::newRow("all") << u""_s << QList<int>{0, 2};
    QTest::newRow("text") << u"pla"_s << QList<int>{0};
    QTest::newRow("only with a tag") << u"green"_s << QList<int>{};
}

void TestDeviceSpoolman::withoutTag()
{
    QFETCH(QString, text);
    QFETCH(QList<int>, found);
    std::vector<osc::spoolman::Spool> spools(3);
    spools[0].material = "PLA";
    spools[1].material = "PLA";
    spools[1].filament = "Green";
    spools[1].tags = {Uid};
    spools[2].material = "PETG";
    const std::vector<int> rows = osc::spoolman::searchSpools(spools, text.toStdString(), true);
    QCOMPARE(QList<int>(rows.begin(), rows.end()), found);
}

void TestDeviceSpoolman::sorted()
{
    using osc::spoolman::Order;
    const auto ids = [](const Setup &s) {
        QList<int> all;
        for (const osc::spoolman::Spool &spool : s.view().spools)
            all.append(spool.id);
        return all;
    };
    Setup s;
    QCOMPARE(s.spoolman.order(), Order::Number);
    s.spoolman.sortBy(Order::Newest); // before the first list
    s.listed();
    QCOMPARE(ids(s), (QList<int>{42, 17}));
    s.server.calls();
    const unsigned before = s.spoolman.revision();
    s.spoolman.sortBy(Order::Number);
    QCOMPARE(ids(s), (QList<int>{17, 42}));
    QVERIFY(s.spoolman.revision() != before);
    QCOMPARE(s.spoolman.order(), Order::Number);
    s.run();
    QVERIFY(s.server.calls().empty()); // nothing to load
    s.spoolman.load(true);
    s.run();
    QCOMPARE(ids(s), (QList<int>{9, 17, 42}));
    // Also of the next server
    s.spoolman.sortBy(Order::Brand);
    s.spoolman.setUp("http://other:7912", {}, {});
    s.run();
    s.spoolman.load(true);
    s.run();
    QCOMPARE(s.spoolman.order(), Order::Brand);
    QCOMPARE(ids(s), (QList<int>{17, 42, 9})); // no maker: last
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
    QCOMPARE(osc::spoolman::searchSpools(s.view().spools, "color 2999").size(), std::size_t(1));
    s.spoolman.sortBy(osc::spoolman::Order::Newest);
    QCOMPARE(s.view().spools.front().id, 3000);
    QCOMPARE(s.view().spools.back().id, 1);
}

QTEST_GUILESS_MAIN(TestDeviceSpoolman)

#include "tst_devicespoolman.moc"

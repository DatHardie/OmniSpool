#include "fakeupdate.h"

#include <QTest>

using namespace Qt::StringLiterals;
using fakeupdate::FakeUpdate;
using osd::Update;
using osd::UpdatePort;
using State = osd::UpdateView::State;

Q_DECLARE_METATYPE(osd::UpdateView::State)

namespace {

struct Setup : FakeUpdate
{
    Update update{port(), fakeupdate::Board, 1015};

    State state() const { return update.view().state; }
    std::string message() const { return update.view().message.render(); }
    void found()
    {
        update.look(true);
        offers(text(1016));
        update.tick(0);
        QCOMPARE(state(), State::Found);
    }
};

} // namespace

class TestDeviceUpdate : public QObject
{
    Q_OBJECT
private slots:
    void installs();
    void description_data();
    void description();
    void signature_data();
    void signature();
    void replies_data();
    void replies();
    void gaveUp();
    void ownError();
    void forgets();
    void readerFirst();
    void offline();
    void redirects_data();
    void redirects();
};

void TestDeviceUpdate::installs()
{
    Setup s;
    QCOMPARE(s.state(), State::Idle);
    s.update.install(); // nothing found yet
    s.update.tick(0);
    QVERIFY(s.asked.empty());
    s.update.look(true);
    QCOMPARE(s.state(), State::Looking);
    QCOMPARE(s.asked, std::vector<std::string>{"https://github.com/DatHardie/OmniSpool/releases/latest/download/"
                                               "OmniSpool-esp32s3_lcdwiki_es3c40p.ota"});
    s.update.tick(0);
    QCOMPARE(s.state(), State::Looking);
    s.offers(s.text(1016));
    s.update.tick(0);
    QCOMPARE(s.state(), State::Found);
    QCOMPARE(s.update.view().version, 1016);
    QCOMPARE(s.update.view().size, 3040352u);
    s.update.install();
    QCOMPARE(s.state(), State::Loading);
    QCOMPARE(s.asked.back(), std::string("https://github.com/DatHardie/OmniSpool/releases/latest/download/"
                                         "OmniSpool-esp32s3_lcdwiki_es3c40p.ota.bin"));
    QCOMPARE(s.size, 3040352u);
    QCOMPARE(s.sha256, osc::Bytes(32, '\xAA'));
    QCOMPARE(s.version, 1016);
    const unsigned revision = s.update.revision();
    s.loaded = 1000000;
    s.update.tick(0);
    QCOMPARE(s.update.view().loaded, 1000000u);
    QCOMPARE(s.update.revision(), revision); // no new screen for it
    s.update.look(true); // not now
    s.update.install();
    QCOMPARE(s.asked.size(), size_t(2));
    s.reply = UpdatePort::Reply{200, {}, {}, {}};
    s.update.tick(5000);
    QCOMPARE(s.state(), State::Done);
    s.update.cancel();
    s.update.look(true);
    QCOMPARE(s.state(), State::Done);
    s.update.tick(5010);
    s.update.tick(5010 + Update::RestartMs - 1);
    QCOMPARE(s.restarts, 0);
    s.update.tick(5010 + Update::RestartMs);
    QCOMPARE(s.restarts, 1);
}

void TestDeviceUpdate::description_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<State>("state");
    QTest::addColumn<QString>("message");
    const QString other = u"The update is not for this device."_s;
    const auto row = [](const char *name, const std::string &text, State state, const QString &message = {}) {
        QTest::newRow(name) << QString::fromStdString(text) << state << message;
    };
    const std::string hash(64, 'a');
    row("newer", FakeUpdate::text(1016), State::Found);
    row("much newer", FakeUpdate::text(2147483647), State::Found);
    row("same", FakeUpdate::text(1015), State::Current);
    row("older", FakeUpdate::text(1014), State::Current);
    row("no version", FakeUpdate::text(0), State::Failed, other);
    row("negative version", FakeUpdate::text(-1), State::Failed, other);
    row("other board", FakeUpdate::text(1016, "3040352", "esp32s3"), State::Failed, other);
    row("no board", FakeUpdate::text(1016, "3040352", ""), State::Failed, other);
    row("fills the slot", FakeUpdate::text(1016, "6553600"), State::Found);
    row("too large", FakeUpdate::text(1016, "6553601"), State::Failed, u"The update is too large for this device."_s);
    row("empty", FakeUpdate::text(1016, "0"), State::Failed, other);
    row("negative size", FakeUpdate::text(1016, "-5"), State::Failed, other);
    row("size as text", FakeUpdate::text(1016, "\"3040352\""), State::Failed, other);
    row("size over 32 bit", FakeUpdate::text(1016, "4298007648"), State::Failed, other);
    row("short hash", FakeUpdate::text(1016, "3040352", fakeupdate::Board, hash.substr(2)), State::Failed, other);
    row("long hash", FakeUpdate::text(1016, "3040352", fakeupdate::Board, hash + "aa"), State::Failed, other);
    row("hash not hex", FakeUpdate::text(1016, "3040352", fakeupdate::Board, std::string(64, 'x')), State::Failed, other);
    const QString format = u"This firmware cannot read the update. Flash the new one from the PC."_s;
    row("later format", FakeUpdate::text(1016, "3040352", fakeupdate::Board, hash, "omnispool-update/2"), State::Failed, format);
    row("longer format", FakeUpdate::text(1016, "3040352", fakeupdate::Board, hash, "omnispool-update/10"), State::Failed, format);
    row("other text", "omnispool\n", State::Failed, format);
    const std::string good = FakeUpdate::text(1016);
    row("later key", good + "note=\xC3\xA4 = 5\n", State::Found);
    row("key twice", good + "size=5\n", State::Failed, other);
    row("key without value", good + "fw\n", State::Found);
    row("no keys", "omnispool-update/1\n", State::Failed, other);
    row("size with sign", FakeUpdate::text(1016, "+3040352"), State::Failed, other);
    row("size with blank", FakeUpdate::text(1016, " 3040352"), State::Failed, other);
    row("size in hex", FakeUpdate::text(1016, "0x2E6460"), State::Failed, other);
    row("text with CR", FakeUpdate::text(1016, "3040352\r"), State::Failed, other);
}

void TestDeviceUpdate::description()
{
    QFETCH(QString, text);
    QFETCH(State, state);
    QFETCH(QString, message);
    Setup s;
    s.update.look(true);
    s.offers(text.toStdString());
    s.update.tick(0);
    QCOMPARE(QString::fromStdString(s.message()), message);
    QCOMPARE(s.state(), state);
    s.update.install();
    QCOMPARE(s.asked.size(), size_t(state == State::Found ? 2 : 1));
}

void TestDeviceUpdate::signature_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<bool>("good");
    const QString text = QString::fromStdString(FakeUpdate::text(1016)), signature = QString::fromStdString(FakeUpdate::signature());
    QTest::newRow("good") << text + signature + u'\n' << true;
    QTest::newRow("no line end") << text + signature << true;
    QTest::newRow("CR LF at the end") << text + signature + u"\r\n"_s << false;
    QTest::newRow("changed text") << QString::fromStdString(FakeUpdate::text(1017)) + signature << false;
    QTest::newRow("text with CR") << text.chopped(1) + u"\r\n"_s + signature << false;
    QTest::newRow("no signature") << text << false;
    QTest::newRow("empty signature") << text + u"signature=\n"_s << false;
    QTest::newRow("short signature") << text + signature.chopped(2) << false;
    QTest::newRow("long signature") << text + signature + u"53"_s << false;
    QTest::newRow("not hex") << text + signature.chopped(1) + u'x' << false;
    QTest::newRow("other signature") << text + signature.chopped(1) + u'4' << false;
    QTest::newRow("only a signature") << signature << false;
    QTest::newRow("text after it") << text + signature + u"\nfw=2000\n"_s << false;
    QTest::newRow("signed twice") << text + signature + u'\n' + signature << false;
    QTest::newRow("line before") << u'\n' + text + signature << false;
    QTest::newRow("nothing") << QString() << false;
    QTest::newRow("web page") << u"<!DOCTYPE html>\n<html></html>\n"_s << false;
}

void TestDeviceUpdate::signature()
{
    QFETCH(QString, file);
    QFETCH(bool, good);
    Setup s;
    s.genuine = FakeUpdate::text(1016);
    s.update.look(true);
    s.reply = UpdatePort::Reply{200, file.toStdString(), {}, {}};
    s.update.tick(0);
    QCOMPARE(s.state(), good ? State::Found : State::Failed);
    QCOMPARE(s.message(), good ? std::string() : std::string("The signature of the update is not valid. Nothing was changed."));
}

void TestDeviceUpdate::replies_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QString>("error");
    QTest::addColumn<QString>("message");
    QTest::newRow("not found") << 404 << QString() << u"The latest release has no update for this device."_s;
    QTest::newRow("server error") << 503 << QString() << u"The server answered with code 503."_s;
    QTest::newRow("no answer") << 0 << u"host not found"_s << u"The releases on GitHub cannot be reached: host not found."_s;
    QTest::newRow("cut off") << 200 << u"connection lost"_s << u"The releases on GitHub cannot be reached: connection lost."_s;
}

void TestDeviceUpdate::replies()
{
    QFETCH(int, status);
    QFETCH(QString, error);
    QFETCH(QString, message);
    for (const bool loading : {false, true}) {
        Setup s;
        s.update.look(true);
        if (loading) {
            s.offers(s.text(1016));
            s.update.tick(0);
            s.update.install();
        }
        s.reply = UpdatePort::Reply{status, {}, {}, error.isEmpty() ? osc::Text() : osc::Text("", "%1").arg(error.toStdString())};
        s.update.tick(0);
        QCOMPARE(s.state(), State::Failed);
        QCOMPARE(QString::fromStdString(s.message()), loading && !error.isEmpty()
                     ? u"The download failed: %1. The firmware did not change."_s.arg(error) : message);
        QCOMPARE(s.claims, int(loading));
        s.update.tick(100000);
        QCOMPARE(s.claims, 0);
        QCOMPARE(s.restarts, 0);
        s.found(); // and once more
        QVERIFY(s.message().empty());
    }
}

void TestDeviceUpdate::gaveUp()
{
    Setup s;
    s.update.cancel(); // nothing to give up
    QCOMPARE(s.abandoned, 0);
    s.update.look(true);
    s.update.cancel();
    QCOMPARE(s.abandoned, 1);
    QCOMPARE(s.state(), State::Idle);
    s.found();
    s.update.install();
    s.update.cancel();
    QCOMPARE(s.abandoned, 2);
    QCOMPARE(s.state(), State::Idle);
    s.found();
    s.update.install();
    s.tooLate = true; // it is the next start already
    s.update.cancel();
    QCOMPARE(s.state(), State::Loading);
    s.reply = UpdatePort::Reply{200, {}, {}, {}};
    s.update.tick(0);
    QCOMPARE(s.state(), State::Done);
}

// Of the flash memory, says it all
void TestDeviceUpdate::ownError()
{
    Setup s;
    s.found();
    s.update.install();
    s.reply = UpdatePort::Reply{200, {}, osc::onlineText(osc::Online::Damaged), {}};
    s.update.tick(0);
    QCOMPARE(s.message(), std::string("The download is damaged. The firmware did not change."));
}

// An old result is no answer later
void TestDeviceUpdate::forgets()
{
    Setup s;
    s.found();
    s.update.cancel();
    QCOMPARE(s.state(), State::Idle);
    QCOMPARE(s.update.view().version, 0);
    s.update.install();
    QCOMPARE(s.asked.size(), size_t(1));
    s.update.look(true);
    s.offers(FakeUpdate::text(1015));
    s.update.tick(0);
    QCOMPARE(s.state(), State::Current);
    s.update.cancel();
    QCOMPARE(s.state(), State::Idle);
    s.update.look(false);
    s.update.cancel();
    QCOMPARE(s.state(), State::Idle);
    QVERIFY(s.message().empty());
    QCOMPARE(s.abandoned, 0); // nothing was under way
}

// Not while the PC writes a tag, and the other way round
void TestDeviceUpdate::readerFirst()
{
    Setup s;
    s.pcReads = true;
    s.found();
    s.update.install();
    QCOMPARE(s.state(), State::Failed);
    QCOMPARE(s.message(), std::string("The PC is using the reader. Try again when it is done."));
    QCOMPARE(s.asked.size(), size_t(1));
    s.update.tick(0);
    QCOMPARE(s.claims, 0);
    s.pcReads = false;
    s.found();
    QCOMPARE(s.claims, 0);
    s.update.install();
    QCOMPARE(s.claims, 1);
    // Held until the flash memory is quiet
    s.ends = true;
    s.update.cancel();
    s.update.tick(1);
    QCOMPARE(s.claims, 1);
    s.found();
    s.update.install(); // still the same claim
    QCOMPARE(s.claims, 1);
    s.update.cancel();
    s.ends = false;
    s.update.tick(2);
    s.update.tick(3);
    QCOMPARE(s.claims, 0);
    // And until the restart
    s.found();
    s.update.install();
    s.reply = UpdatePort::Reply{200, {}, {}, {}};
    s.update.tick(4);
    s.update.tick(5);
    s.update.tick(5 + Update::RestartMs);
    QCOMPARE(s.restarts, 1);
    QCOMPARE(s.claims, 1);
}

void TestDeviceUpdate::offline()
{
    Setup s;
    s.update.look(false);
    QCOMPARE(s.state(), State::Failed);
    QCOMPARE(s.message(), std::string("No Wi-Fi connection."));
    QVERIFY(s.asked.empty());
}

void TestDeviceUpdate::redirects_data()
{
    QTest::addColumn<QString>("url");
    QTest::addColumn<bool>("follow");
    QTest::newRow("same host") << u"https://github.com/DatHardie/OmniSpool/releases/download/v1/a.ota"_s << true;
    QTest::newRow("downloads") << u"https://release-assets.githubusercontent.com/a?sig=b%2Bc&x=1"_s << true;
    QTest::newRow("older downloads") << u"https://objects.githubusercontent.com/a"_s << true;
    QTest::newRow("capital letters") << u"https://Objects.GitHubUserContent.com/a"_s << true;
    QTest::newRow("not encrypted") << u"http://github.com/a"_s << false;
    QTest::newRow("other host") << u"https://example.com/a"_s << false;
    QTest::newRow("host as user") << u"https://github.com@example.com/a"_s << false;
    QTest::newRow("host in the path") << u"https://example.com/.githubusercontent.com"_s << false;
    QTest::newRow("longer name") << u"https://github.com.example.com/a"_s << false;
    QTest::newRow("no dot before") << u"https://evilgithubusercontent.com/a"_s << false;
    QTest::newRow("only the domain") << u"https://.githubusercontent.com/a"_s << false;
    QTest::newRow("other port") << u"https://github.com:8443/a"_s << false;
    QTest::newRow("back slash") << u"https://example.com\\.githubusercontent.com/a"_s << false;
    QTest::newRow("line break") << u"https://github.com/a\r\nHost: b"_s << false;
    QTest::newRow("space") << u"https://github.com/a b"_s << false;
    QTest::newRow("no scheme") << u"//github.com/a"_s << false;
    QTest::newRow("path only") << u"/a"_s << false;
    QTest::newRow("no host") << u"https:///a"_s << false;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("too long") << u"https://github.com/"_s + QString(2000, u'a') << false;
}

void TestDeviceUpdate::redirects()
{
    QFETCH(QString, url);
    QFETCH(bool, follow);
    QCOMPARE(osc::release::mayFollow(osc::release::Releases, url.toStdString()), follow);
}

QTEST_GUILESS_MAIN(TestDeviceUpdate)
#include "tst_deviceupdate.moc"

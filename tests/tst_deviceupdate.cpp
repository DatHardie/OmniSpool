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
    Update update{port(), fakeupdate::Board};

    State state() const { return update.view().state; }
    std::string message() const { return update.view().message.render(); }
    void found()
    {
        update.look(true);
        offers(1016);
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
    void untold();
    void replies_data();
    void replies();
    void gaveUp();
    void ownError();
    void forgets();
    void readerFirst();
    void sameClaimAgain();
    void fromPc();
    void offline();
    void looksAfterTheLast();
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
                                               "OmniSpool-esp32s3_lcdwiki_es3c40p.bin"});
    s.update.tick(0);
    QCOMPARE(s.state(), State::Looking);
    s.offers(1016);
    s.update.tick(0);
    QCOMPARE(s.state(), State::Found);
    QCOMPARE(s.update.view().version, 1016);
    QCOMPARE(s.update.view().size, 3040352u);
    s.update.install();
    QCOMPARE(s.state(), State::Loading);
    QCOMPARE(s.asked.back(), s.asked.front());
    QCOMPARE(s.taken.size, 3040352u);
    QCOMPARE(s.taken.sha256, osc::Bytes(32, '\xAA'));
    QCOMPARE(s.taken.version, 1016);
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

// File only, or older: the user decides
void TestDeviceUpdate::untold()
{
    for (const int version : {0, 1, 1015}) {
        Setup s;
        s.update.look(true);
        s.reply = UpdatePort::Reply{200, {version, 0, {}}, {}, {}};
        s.update.tick(0);
        QCOMPARE(s.state(), State::Found);
        QCOMPARE(s.update.view().version, version);
        s.update.install();
        QCOMPARE(s.state(), State::Loading);
        QCOMPARE(s.update.view().size, 0u);
        s.all = 3222096;
        s.loaded = 2048;
        s.update.tick(0);
        QCOMPARE(s.update.view().size, 3222096u);
        QCOMPARE(s.update.view().loaded, 2048u);
    }
}

void TestDeviceUpdate::replies_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QString>("error");
    QTest::addColumn<QString>("message");
    QTest::newRow("not found") << 404 << QString() << u"There is no firmware at this address."_s;
    QTest::newRow("server error") << 503 << QString() << u"The server answered with code 503."_s;
    QTest::newRow("no answer") << 0 << u"host not found"_s << u"The address cannot be reached: host not found."_s;
    QTest::newRow("cut off") << 200 << u"connection lost"_s << u"The address cannot be reached: connection lost."_s;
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
            s.offers(1016);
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
    s.offers(1015);
    s.update.tick(0);
    QCOMPARE(s.state(), State::Found);
    s.update.cancel();
    QCOMPARE(s.state(), State::Idle);
    s.update.look(false);
    s.update.cancel();
    QCOMPARE(s.state(), State::Idle);
    QVERIFY(s.message().empty());
    QCOMPARE(s.abandoned, 0); // nothing was under way
}

// Not while the PC writes, nor the reverse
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
    s.update.look(true); // a search does not end it
    s.update.tick(2);
    QCOMPARE(s.claims, 1);
    s.ends = false;
    s.update.tick(3);
    QCOMPARE(s.claims, 0);
    s.update.cancel();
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

// Found before the last claim is given back
void TestDeviceUpdate::sameClaimAgain()
{
    Setup s;
    s.found();
    s.update.install();
    s.reply = UpdatePort::Reply{404, {}, {}, {}};
    s.update.tick(1);
    QCOMPARE(s.state(), State::Failed);
    s.update.look(true);
    s.ends = true; // the search itself
    s.offers(1016);
    s.update.tick(2);
    QCOMPARE(s.state(), State::Found);
    QCOMPARE(s.claims, 1);
    s.update.install();
    QCOMPARE(s.state(), State::Loading);
    QCOMPARE(s.claims, 1);
}

// Over Wi-Fi the PC sends; the screen shows
void TestDeviceUpdate::fromPc()
{
    Setup s;
    s.update.fromPc(0, 0); // nothing runs
    QCOMPARE(s.state(), State::Idle);
    s.update.fromPc(2048, 3000000);
    QCOMPARE(s.state(), State::FromPc);
    QCOMPARE(s.update.view().loaded, 2048u);
    QCOMPARE(s.update.view().size, 3000000u);
    s.update.cancel(); // the PC decides
    s.update.look(true);
    s.update.install();
    s.update.tick(0);
    QCOMPARE(s.state(), State::FromPc);
    QVERIFY(s.asked.empty());
    QCOMPARE(s.claims, 0);
    const unsigned revision = s.update.revision();
    s.update.fromPc(4096, 3000000);
    QCOMPARE(s.update.view().loaded, 4096u);
    QCOMPARE(s.update.revision(), revision); // only the bar moves
    s.update.fromPc(0, 0);
    QCOMPARE(s.state(), State::Failed);
    QCOMPARE(s.message(), std::string("The update from the PC was broken off. The firmware did not change."));
    // Takes the place of a search
    s.update.look(true);
    QCOMPARE(s.state(), State::Looking);
    s.update.fromPc(0, 3000000);
    QCOMPARE(s.state(), State::FromPc);
    QCOMPARE(s.abandoned, 1);
    s.offers(1016); // its late reply
    s.update.tick(1);
    QCOMPARE(s.state(), State::FromPc);
}

void TestDeviceUpdate::offline()
{
    Setup s;
    s.update.look(false);
    QCOMPARE(s.state(), State::Failed);
    QCOMPARE(s.message(), std::string("No Wi-Fi connection."));
    QVERIFY(s.asked.empty());
}

// Page left and opened again: no error
void TestDeviceUpdate::looksAfterTheLast()
{
    Setup s;
    s.update.look(true);
    s.update.cancel();
    s.ends = true;
    s.update.look(true);
    s.update.tick(0);
    QCOMPARE(s.state(), State::Looking);
    QCOMPARE(s.asked.size(), size_t(1));
    s.ends = false;
    s.update.tick(1);
    s.update.tick(2); // only once
    QCOMPARE(s.asked.size(), size_t(2));
    s.offers(1016);
    s.update.tick(3);
    QCOMPARE(s.state(), State::Found);
    // Given up while it waits, or without Wi-Fi
    for (const int how : {0, 1, 2}) {
        s.ends = true;
        s.update.look(true);
        if (how == 0)
            s.update.cancel();
        else if (how == 1)
            s.update.look(false);
        else
            s.update.fromPc(0, 3000000);
        s.ends = false;
        s.update.tick(4);
        QCOMPARE(s.asked.size(), size_t(2));
        QCOMPARE(s.state(), how == 0 ? State::Idle : how == 1 ? State::Failed : State::FromPc);
    }
}

QTEST_GUILESS_MAIN(TestDeviceUpdate)
#include "tst_deviceupdate.moc"

#include "OsdSounds.h"

#include <QTest>

#include <cmath>
#include <utility>
#include <vector>

using namespace Qt::StringLiterals;
using osd::Running;
using osd::SoundSettings;
using osd::Sounds;
using osd::Synth;
using osd::View;

namespace {

std::vector<std::int16_t> samples(int tone, int volume, std::size_t block = 256)
{
    Synth synth(tone, volume);
    std::vector<std::int16_t> all, part(block);
    for (std::size_t n = block; n == block;) {
        n = synth.fill(part.data(), block);
        all.insert(all.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(n));
    }
    return all;
}

int peak(const std::vector<std::int16_t> &all)
{
    int most = 0;
    for (const std::int16_t s : all)
        most = std::max(most, std::abs(int(s)));
    return most;
}

// Part of the energy at this frequency
double share(const std::vector<std::int16_t> &all, std::size_t from, std::size_t count, double hertz)
{
    double re = 0, im = 0, energy = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const double s = all.at(from + i), at = 2 * M_PI * hertz * double(i) / Synth::Rate;
        re += s * std::cos(at);
        im += s * std::sin(at);
        energy += s * s;
    }
    return 2 * (re * re + im * im) / (double(count) * energy);
}

} // namespace

class TestDeviceSounds : public QObject
{
    Q_OBJECT
private slots:
    void events_data();
    void events();
    void onlyChanges();
    void offAndOwnTone();
    void stored_data();
    void stored();
    void storedBefore();
    void names();
    void tones_data();
    void tones();
    void volumes();
    void invalidTone();
    void runs();
    void runsWithTag();
    void contactLost();
    void runningSound_data();
    void runningSound();
    void invalidRunning();
};

void TestDeviceSounds::events_data()
{
    QTest::addColumn<int>("state");
    QTest::addColumn<bool>("placed");
    QTest::addColumn<int>("tone"); // 0: none
    QTest::newRow("tag placed") << int(View::State::None) << true << 1;
    QTest::newRow("nothing") << int(View::State::None) << false << 0;
    QTest::newRow("waits") << int(View::State::Wait) << false << 0;
    QTest::newRow("checks the tag") << int(View::State::Check) << true << 1;
    QTest::newRow("writes") << int(View::State::Write) << false << 0;
    QTest::newRow("asks") << int(View::State::Ask) << false << 4;
    QTest::newRow("asks about a new tag") << int(View::State::Ask) << true << 4;
    QTest::newRow("done") << int(View::State::Done) << false << 2;
    QTest::newRow("refused") << int(View::State::Refused) << false << 3;
    QTest::newRow("failed") << int(View::State::Failed) << false << 3;
}

void TestDeviceSounds::events()
{
    QFETCH(int, state);
    QFETCH(bool, placed);
    QFETCH(int, tone);
    std::vector<std::pair<int, int>> played;
    Sounds sounds([&](int t, int volume) { played.push_back({t, volume}); }, [](int, int) {});
    View view;
    sounds.tick(view, 0, 0);
    view.state = View::State(state);
    view.shown += view.state != View::State::None;
    view.laid += placed;
    sounds.tick(view, 0, 0);
    sounds.tick(view, 0, 0); // no second time
    const std::vector<std::pair<int, int>> expected = tone ? std::vector<std::pair<int, int>>{{tone, 3}} : std::vector<std::pair<int, int>>{};
    QCOMPARE(played, expected);
}

// The same result twice, also at once
void TestDeviceSounds::onlyChanges()
{
    std::vector<int> played;
    Sounds sounds([&](int t, int) { played.push_back(t); }, [](int, int) {});
    View view;
    for (const View::State s : {View::State::Write, View::State::Done, View::State::None, View::State::Write, View::State::Done,
                                View::State::Failed, View::State::Failed, View::State::Ask, View::State::Ask}) {
        view.state = s;
        view.shown += s != View::State::None;
        sounds.tick(view, 0, 0);
        sounds.tick(view, 0, 0); // nothing new
    }
    QCOMPARE(played, (std::vector<int>{2, 2, 3, 3, 4, 4}));
}

void TestDeviceSounds::offAndOwnTone()
{
    std::vector<std::pair<int, int>> played;
    Sounds sounds([&](int t, int volume) { played.push_back({t, volume}); }, [](int, int) {});
    SoundSettings settings;
    settings.tones = {0, 6, 0, 7, 0};
    settings.volume = 5;
    QVERIFY(!settings.isSilent());
    sounds.set(settings);
    View view;
    ++view.laid;
    sounds.tick(view, 0, 0);
    for (const View::State s : {View::State::Failed, View::State::Ask, View::State::Done}) {
        view.state = s;
        ++view.shown;
        sounds.tick(view, 0, 0);
    }
    QCOMPARE(played, (std::vector<std::pair<int, int>>{{7, 5}, {6, 5}}));
    settings.tones = {};
    QVERIFY(!settings.isSilent());
    settings.running = 0;
    QVERIFY(settings.isSilent());
    // Volume 0: all off, whatever is chosen
    settings = {};
    settings.volume = 0;
    QVERIFY(settings.isSilent());
    played.clear();
    std::vector<int> ran;
    Sounds off([&](int t, int volume) { played.push_back({t, volume}); }, [&](int sound, int) { ran.push_back(sound); });
    off.set(settings);
    for (const View::State s : {View::State::Check, View::State::Ask, View::State::Done}) {
        view.state = s;
        ++view.shown;
        ++view.laid;
        off.tick(view, 0, 0);
    }
    QVERIFY(played.empty() && ran.empty());
}

void TestDeviceSounds::stored_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<bool>("valid");
    QTest::newRow("valid") << "05000107020604"_ba << true;
    QTest::newRow("all off") << "01000000000000"_ba << true;
    QTest::newRow("empty") << ""_ba << false;
    QTest::newRow("too short") << "05000107"_ba << false;
    QTest::newRow("too long") << "0500010702000000"_ba << false;
    QTest::newRow("volume off") << "00000107020601"_ba << true;
    QTest::newRow("volume 6") << "06000107020601"_ba << false;
    QTest::newRow("unknown tone") << "05000108020601"_ba << false;
    QTest::newRow("unknown tone for a lost contact") << "05000107020801"_ba << false;
    QTest::newRow("unknown running sound") << "05000107020605"_ba << false;
    QTest::newRow("without the running sound") << "0500010702"_ba << false;
}

void TestDeviceSounds::stored()
{
    QFETCH(QByteArray, bytes);
    QFETCH(bool, valid);
    const QByteArray raw = QByteArray::fromHex(bytes);
    const std::vector<std::uint8_t> stored(raw.begin(), raw.end());
    SoundSettings settings;
    const std::vector<std::uint8_t> before = settings.save();
    QCOMPARE(settings.load(stored), valid);
    QCOMPARE(settings.save(), valid ? stored : before);
}

// Without the lost contact: its usual tone
void TestDeviceSounds::storedBefore()
{
    SoundSettings settings;
    settings.tones = {};
    QVERIFY(settings.load({5, 0, 1, 7, 2, 4}));
    QCOMPARE(settings.save(), (std::vector<std::uint8_t>{5, 0, 1, 7, 2, 7, 4}));
    const std::vector<std::uint8_t> before = settings.save();
    for (const std::vector<std::uint8_t> &bad : {std::vector<std::uint8_t>{6, 0, 1, 7, 2, 4}, {5, 0, 1, 8, 2, 4}, {5, 0, 1, 7, 2, 5}}) {
        QVERIFY(!settings.load(bad));
        QCOMPARE(settings.save(), before);
    }
}

void TestDeviceSounds::names()
{
    QCOMPARE(osd::toneName(0).render(), std::string("Off"));
    QCOMPARE(osd::toneName(-1).render(), std::string("Off"));
    QCOMPARE(osd::toneName(int(osd::tones().size()) + 1).render(), std::string("Off"));
    QCOMPARE(osd::toneName(1).render(), std::string("Click"));
    const SoundSettings settings;
    for (const std::uint8_t tone : settings.tones)
        QVERIFY(tone >= 1 && tone <= osd::tones().size());
    QCOMPARE(osd::runningName(0).render(), std::string("Off"));
    QCOMPARE(osd::runningName(-1).render(), std::string("Off"));
    QCOMPARE(osd::runningName(int(osd::runningSounds().size()) + 1).render(), std::string("Off"));
    // The number is stored
    const std::vector<std::string> running = {"Electric arc", "Humming", "Ticking", "Crackling"};
    QCOMPARE(osd::runningSounds().size(), running.size());
    for (std::size_t i = 0; i < running.size(); ++i)
        QCOMPARE(osd::runningName(int(i) + 1).render(), running[i]);
    QCOMPARE(settings.running, 1);
}

void TestDeviceSounds::tones_data()
{
    QTest::addColumn<int>("tone");
    for (int i = 1; i <= int(osd::tones().size()); ++i)
        QTest::addRow("%d", i) << i;
}

void TestDeviceSounds::tones()
{
    QFETCH(int, tone);
    const std::vector<std::int16_t> all = samples(tone, 5);
    QCOMPARE(samples(tone, 5, 7), all); // blocks do not matter
    std::size_t from = 0;
    for (const osd::Note &note : osd::tones().at(std::size_t(tone - 1)).notes) {
        const std::size_t count = std::size_t(note.ms) * Synth::Rate / 1000;
        QVERIFY(from + count <= all.size());
        // No step at the borders
        QCOMPARE(int(all[from]), 0);
        QCOMPARE(int(all[from + count - 1]), 0);
        if (note.hertz > 0)
            QVERIFY2(share(all, from, count, note.hertz) > 0.6, // 0.76 with this decay alone
                     qPrintable(QString::number(share(all, from, count, note.hertz))));
        else
            QCOMPARE(peak({all.begin() + std::ptrdiff_t(from), all.begin() + std::ptrdiff_t(from + count)}), 0);
        from += count;
    }
    QCOMPARE(all.size(), from);
    QVERIFY(all.size() <= std::size_t(Synth::Rate) / 2); // short ones only
}

void TestDeviceSounds::volumes()
{
    int before = 0;
    for (int volume = 1; volume <= SoundSettings::MaxVolume; ++volume) {
        const int now = peak(samples(4, volume));
        QVERIFY2(now > before * 1.9, qPrintable(QString::number(now)));
        QVERIFY(now <= 32767 * 0.7 + 1);
        before = now;
    }
    QCOMPARE(samples(4, 9), samples(4, 5));
    QCOMPARE(samples(4, 0), samples(4, 1));
}

void TestDeviceSounds::invalidTone()
{
    for (const int tone : {-1, 0, int(osd::tones().size()) + 1})
        QVERIFY(samples(tone, 5).empty());
}

// Only while the tag has to stay
void TestDeviceSounds::runs()
{
    std::vector<std::pair<int, int>> calls;
    Sounds sounds([](int, int) {}, [&](int sound, int volume) { calls.push_back({sound, volume}); });
    using Calls = std::vector<std::pair<int, int>>;
    View view;
    long long now = 0;
    const auto go = [&](View::State state) {
        view.state = state;
        ++view.shown;
        for (int i = 0; i < 100; ++i, now += 5)
            sounds.tick(view, now, 0);
        return std::exchange(calls, {});
    };
    QCOMPARE(go(View::State::None), Calls());
    QCOMPARE(go(View::State::Wait), Calls());
    QCOMPARE(go(View::State::Check), (Calls{{1, 3}}));
    QCOMPARE(go(View::State::Write), Calls()); // no gap
    for (const View::State end : {View::State::Done, View::State::Refused, View::State::Failed, View::State::Ask,
                                  View::State::Wait, View::State::None}) {
        QCOMPARE(go(end), (Calls{{0, 3}}));
        QCOMPARE(go(View::State::Write), (Calls{{1, 3}}));
    }
    go(View::State::None);
    SoundSettings settings;
    settings.running = 4;
    settings.volume = 1;
    sounds.set(settings);
    QCOMPARE(go(View::State::Check), (Calls{{4, 1}}));
    QCOMPARE(go(View::State::Done), (Calls{{0, 1}}));
    settings.running = 0;
    sounds.set(settings);
    QCOMPARE(go(View::State::Check), Calls());
    QCOMPARE(go(View::State::Done), Calls());
}

// Not while the reader looks for the tag
void TestDeviceSounds::runsWithTag()
{
    std::vector<int> calls;
    Sounds sounds([](int, int) {}, [&](int sound, int) { calls.push_back(sound); });
    View view;
    long long now = 1000;
    const auto run = [&](int ms, bool waits) {
        for (int waited = waits ? 1 : 0; ms > 0; ms -= 5, now += 5, waited += waits ? 5 : 0)
            sounds.tick(view, now, waited);
        return std::exchange(calls, {});
    };
    using Calls = std::vector<int>;
    view.state = View::State::Check;
    QCOMPARE(run(5, false), Calls{1}); // found already
    view.state = View::State::Ask;
    QCOMPARE(run(3000, false), Calls{0});
    // Answered without the tag: silent until back
    view.state = View::State::Write;
    QCOMPARE(run(100, false), Calls());
    QCOMPARE(run(4000, true), Calls());
    QCOMPARE(run(5, false), Calls{1});
    // Short gaps are nothing, longer ones are heard
    QCOMPARE(run(190, true), Calls());
    QCOMPARE(run(500, false), Calls());
    QCOMPARE(run(1000, true), Calls{0});
    QCOMPARE(run(1000, false), Calls{1});
    view.state = View::State::Done;
    QCOMPARE(run(1000, false), Calls{0});
    // Answered with the tag
    view.state = View::State::Ask;
    run(1000, false);
    view.state = View::State::Write;
    QCOMPARE(run(245, false), Calls());
    QCOMPARE(run(100, false), Calls{1});
}

// Once each time, then the sound goes on
void TestDeviceSounds::contactLost()
{
    std::vector<int> calls; // running sound: 100 on, -100 off
    Sounds sounds([&](int tone, int) { calls.push_back(tone); }, [&](int sound, int) { calls.push_back(sound ? 100 : -100); });
    View view;
    long long now = 1000;
    using Calls = std::vector<int>;
    for (const View::State state : {View::State::Check, View::State::Write}) {
        view.state = state;
        view.lost = false;
        const auto run = [&](int ms, bool lost) {
            view.lost = lost;
            for (int waited = lost ? 500 : 0; ms > 0; ms -= 5, now += 5, waited += lost ? 5 : 0)
                sounds.tick(view, now, waited);
            return std::exchange(calls, {});
        };
        run(1000, false);
        QCOMPARE(run(3000, true), (Calls{-100, 7}));
        QCOMPARE(run(3000, false), Calls{100});
        QCOMPARE(run(3000, true), (Calls{-100, 7}));
        QCOMPARE(run(3000, false), Calls{100});
    }
    // Turned off
    SoundSettings settings;
    settings.tones[SoundSettings::Lost] = 0;
    sounds.set(settings);
    view.lost = true;
    sounds.tick(view, now, 500);
    QCOMPARE(calls, Calls{-100});
}

void TestDeviceSounds::runningSound_data()
{
    QTest::addColumn<int>("sound");
    for (int i = 1; i <= int(osd::runningSounds().size()); ++i)
        QTest::addRow("%d", i) << i;
}

void TestDeviceSounds::runningSound()
{
    QFETCH(int, sound);
    constexpr std::size_t Second = Synth::Rate;
    const auto make = [&](int volume, std::size_t count, std::size_t block) {
        Running running(sound, volume);
        std::vector<std::int16_t> all(count);
        for (std::size_t at = 0; at < count; at += block)
            running.fill(all.data() + at, std::min(block, count - at));
        return all;
    };
    const std::vector<std::int16_t> all = make(5, 60 * Second, 256);
    QCOMPARE(make(5, 60 * Second, 7), all); // blocks do not matter
    QCOMPARE(int(all.front()), 0);
    // Starts softly, the ticks have soft edges
    QVERIFY(peak({all.begin(), all.begin() + (sound > 2 ? 2 : 16)}) < 2600);
    const auto part = [&](std::size_t from, std::size_t count) {
        return std::vector<std::int16_t>(all.begin() + std::ptrdiff_t(from), all.begin() + std::ptrdiff_t(from + count));
    };
    if (sound > 2) // the first one counts
        QCOMPARE(peak(part(0, Second / 4)), peak(part(Second / 4, Second / 4)));
    // What the name says
    QCOMPARE(share(all, Second, Second, 200) > 0.4, sound == 2);
    QCOMPARE(share(part(Second, 320), 0, 320, 2637) > 0.2, sound == 3);
    QCOMPARE(peak(part(Second + 400, Second / 4 - 400)) == 0, sound > 2);
    QVERIFY2(peak(all) < 32767 * 0.95, qPrintable(QString::number(peak(all))));
    // Never silent for long, also after a minute
    for (std::size_t at = 400; at + Second / 4 <= all.size(); at += Second / 4)
        QVERIFY(peak({all.begin() + std::ptrdiff_t(at), all.begin() + std::ptrdiff_t(at + Second / 4)}) > 2000);
    // 6 dB per step
    for (int volume = 1; volume < 5; ++volume)
        QVERIFY(std::abs(peak(make(volume + 1, Second, 256)) - 2 * peak(make(volume, Second, 256))) <= 2);
    // Fades out within the last block
    for (std::size_t before = 0; before < 4000; before += 37) {
        Running running(sound, 5);
        std::vector<std::int16_t> part(before + 256);
        running.fill(part.data(), before);
        running.fill(part.data() + before, 256, true);
        QCOMPARE(int(part.back()), 0);
        QVERIFY(peak({part.end() - 8, part.end()}) < 1200);
    }
    Running(sound, 5).fill(nullptr, 0, true); // nothing to do
}

void TestDeviceSounds::invalidRunning()
{
    for (const int sound : {-1, 0, int(osd::runningSounds().size()) + 1}) {
        std::vector<std::int16_t> part(512, 7);
        Running(sound, 5).fill(part.data(), part.size());
        QCOMPARE(peak(part), 0);
    }
}

QTEST_APPLESS_MAIN(TestDeviceSounds)
#include "tst_devicesounds.moc"

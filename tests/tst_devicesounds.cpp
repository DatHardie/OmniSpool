#include "OsdSounds.h"

#include <QTest>

#include <cmath>
#include <vector>

using namespace Qt::StringLiterals;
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
    void names();
    void tones_data();
    void tones();
    void volumes();
    void invalidTone();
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
    Sounds sounds([&](int t, int volume) { played.push_back({t, volume}); });
    View view;
    sounds.tick(view);
    view.state = View::State(state);
    view.shown += view.state != View::State::None;
    view.laid += placed;
    sounds.tick(view);
    sounds.tick(view); // no second time
    const std::vector<std::pair<int, int>> expected = tone ? std::vector<std::pair<int, int>>{{tone, 3}} : std::vector<std::pair<int, int>>{};
    QCOMPARE(played, expected);
}

// The same result twice, also at once
void TestDeviceSounds::onlyChanges()
{
    std::vector<int> played;
    Sounds sounds([&](int t, int) { played.push_back(t); });
    View view;
    for (const View::State s : {View::State::Write, View::State::Done, View::State::None, View::State::Write, View::State::Done,
                                View::State::Failed, View::State::Failed, View::State::Ask, View::State::Ask}) {
        view.state = s;
        view.shown += s != View::State::None;
        sounds.tick(view);
        sounds.tick(view); // nothing new
    }
    QCOMPARE(played, (std::vector<int>{2, 2, 3, 3, 4, 4}));
}

void TestDeviceSounds::offAndOwnTone()
{
    std::vector<std::pair<int, int>> played;
    Sounds sounds([&](int t, int volume) { played.push_back({t, volume}); });
    SoundSettings settings;
    settings.tones = {0, 6, 0, 7};
    settings.volume = 5;
    QVERIFY(!settings.isSilent());
    sounds.set(settings);
    View view;
    ++view.laid;
    sounds.tick(view);
    for (const View::State s : {View::State::Failed, View::State::Ask, View::State::Done}) {
        view.state = s;
        ++view.shown;
        sounds.tick(view);
    }
    QCOMPARE(played, (std::vector<std::pair<int, int>>{{7, 5}, {6, 5}}));
    settings.tones = {};
    QVERIFY(settings.isSilent());
}

void TestDeviceSounds::stored_data()
{
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<bool>("valid");
    QTest::newRow("valid") << "0500010702"_ba << true;
    QTest::newRow("all off") << "0100000000"_ba << true;
    QTest::newRow("empty") << ""_ba << false;
    QTest::newRow("too short") << "05000107"_ba << false;
    QTest::newRow("too long") << "050001070200"_ba << false;
    QTest::newRow("volume 0") << "0000010702"_ba << false;
    QTest::newRow("volume 6") << "0600010702"_ba << false;
    QTest::newRow("unknown tone") << "0500010802"_ba << false;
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

void TestDeviceSounds::names()
{
    QCOMPARE(osd::toneName(0).render(), std::string("Off"));
    QCOMPARE(osd::toneName(-1).render(), std::string("Off"));
    QCOMPARE(osd::toneName(int(osd::tones().size()) + 1).render(), std::string("Off"));
    QCOMPARE(osd::toneName(1).render(), std::string("Click"));
    const SoundSettings settings;
    for (const std::uint8_t tone : settings.tones)
        QVERIFY(tone >= 1 && tone <= osd::tones().size());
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

QTEST_APPLESS_MAIN(TestDeviceSounds)
#include "tst_devicesounds.moc"

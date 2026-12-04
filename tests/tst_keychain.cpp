#include "core/secretbackend.h"

#include <QRandomGenerator>
#include <QTest>

using namespace Qt::StringLiterals;

// Echter System-Passwortspeicher, nur mit OMNISPOOL_TEST_KEYCHAIN=1
class TestKeychain : public QObject
{
    Q_OBJECT

private slots:
    void writeReadRemove();
};

void TestKeychain::writeReadRemove()
{
    if (qEnvironmentVariableIntValue("OMNISPOOL_TEST_KEYCHAIN") != 1)
        QSKIP("OMNISPOOL_TEST_KEYCHAIN=1 not set");
    qunsetenv("OMNISPOOL_NO_KEYCHAIN");
    const std::unique_ptr<SecretBackend> backend = SecretBackend::createSystemBackend();
    if (!backend->isPersistent())
        QSKIP("Build without QtKeychain");

    const QString key = u"omnispool-selftest/%1"_s.arg(QRandomGenerator::global()->generate());
    const QByteArray data = QByteArray::fromHex("0011223344FF");
    struct Step { bool done = false; bool ok = false; QByteArray data; QString error; };
    const auto run = [](auto call) {
        Step s;
        call([&s](bool ok, const QByteArray &d, const QString &e) { s = {true, ok, d, e}; });
        if (!QTest::qWaitFor([&s] { return s.done; }, 10000))
            s.error = u"timeout"_s;
        return s;
    };
    Step s = run([&](SecretBackend::Done d) { backend->write(key, data, d); });
    QVERIFY2(s.ok, qPrintable(s.error));
    s = run([&](SecretBackend::Done d) { backend->read(key, d); });
    QVERIFY2(s.ok, qPrintable(s.error));
    QCOMPARE(s.data, data);
    s = run([&](SecretBackend::Done d) { backend->remove(key, d); });
    QVERIFY2(s.ok, qPrintable(s.error));
    s = run([&](SecretBackend::Done d) { backend->read(key, d); });
    QVERIFY(s.done && !s.ok);
    // Loeschen eines fehlenden Eintrags gilt als Erfolg
    s = run([&](SecretBackend::Done d) { backend->remove(key, d); });
    QVERIFY2(s.ok, qPrintable(s.error));
}

QTEST_GUILESS_MAIN(TestKeychain)
#include "tst_keychain.moc"

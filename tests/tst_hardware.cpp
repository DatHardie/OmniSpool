#include "core/bambudumpstore.h"
#include "core/hardware.h"
#include "core/ndef.h"
#include "core/ntag.h"
#include "core/openspool.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/tagidentity.h"
#include "mainwindow.h"
#include "qtcore.h"
#include "ui/ntagprotectionbox.h"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

using namespace Qt::StringLiterals;

// Real reader with an NTAG213/215/216; content restored
// Only with OMNISPOOL_TEST_PORT, e.g. /dev/ttyUSB0
// OMNISPOOL_TEST_UID: only on this tag
// Permanent locking is not tested
// MIFARE Classic stays NDEF formatted, key B FFFFFFFFFFFF
class TestHardware : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void appWriteProtectReadUnprotect();
    void appMfcWriteProtectRead();
    void firmwareNtagCommands();
    void firmwareRejectsInvalidInput();
    void firmwareEnvelope();
    void firmwareTagAccess();
    void firmwareScan();
    void firmwareWrongType();
    void firmwareReaderSetting();
    void firmwareIso15693();

private:
    bool open(ReaderConnection &conn);
    QJsonObject call(ReaderConnection &conn, const QJsonObject &cmd, int waitMs = 20000);
    QJsonObject rawCall(ReaderConnection &conn, const QByteArray &line);
    // 8-bit AVR boards ignore "end" and would write
    static bool knowsEnd(const ReaderInfo &info) { return info.supports(proto::str(SP_CMD_CFG_SET)); }
    static QString error(const QJsonObject &r) { return r.value(u"message").toString(); }
    static QString status(const QJsonObject &r) { return r.value(u"status").toString(); }
    static QString code(const QJsonObject &r) { return r.value(u"code").toString(); }
    static QString compact(const QJsonObject &o)
    {
        return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
    }

    void write(MainWindow &window);

    QString m_port;
    QString m_only; // OMNISPOOL_TEST_UID
    QTemporaryDir m_settings;
    ntag::TagInfo m_original;
    QString m_ntagSkip; // why the NTAG tests are skipped
    QString m_mfcSkip;  // why the MIFARE Classic test is skipped
};

namespace {
const auto TestPwd = "11223344"_L1;
const auto TestPack = "AABB"_L1;
const auto SecondPwd = "55667788"_L1; // release_round.py knows both
const auto SecondPack = "CCDD"_L1;

// Firmware of the sketch; board images count apart
int currentFirmware(const QString &board)
{
    QFile ino(QStringLiteral(OMNISPOOL_FIRMWARE_INO));
    if (!ino.open(QIODevice::ReadOnly))
        return -1;
    const QString source = QString::fromUtf8(ino.readAll());
    const QRegularExpression own(u"^#define FW_VERSION_%1 +(\\d+)"_s.arg(board.toUpper()),
                                 QRegularExpression::MultilineOption);
    static const QRegularExpression general(u"FW_VERSION = (\\d+)"_s);
    const QRegularExpressionMatch m = own.match(source);
    return (m.hasMatch() ? m : general.match(source)).captured(1).toInt();
}
}

// Clicks "Write tag" as soon as OmniSpool asks
void acceptQuestion()
{
    auto *timer = new QTimer(qApp);
    timer->setInterval(50);
    QObject::connect(timer, &QTimer::timeout, timer, [timer] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        for (QAbstractButton *b : box->buttons()) {
            if (b->text() == u"Write tag"_s) {
                timer->deleteLater();
                return b->click();
            }
        }
    });
    timer->start();
}

bool TestHardware::open(ReaderConnection &conn)
{
    QSignalSpy ready(&conn, &ReaderConnection::readerReady);
    QSignalSpy sent(&conn, &ReaderConnection::lineSent);
    QSignalSpy received(&conn, &ReaderConnection::lineReceived);
    QSignalSpy log(&conn, &ReaderConnection::logMessage);
    QString err;
    if (!conn.open(m_port, &err)) {
        qWarning("Port %s: %s", qPrintable(m_port), qPrintable(err));
        return false;
    }
    // App's greeting: "ready" line or automatic ping
    if (!ready.wait(ReaderConnection::GreetingDelayMs + ReaderConnection::GreetingTimeoutMs + 2000)) {
        // Show what happened on the line
        for (const QList<QVariant> &s : sent)
            qWarning() << "Sent:" << s.at(0).toByteArray();
        for (const QList<QVariant> &r : received)
            qWarning() << "Received:" << r.at(0).toByteArray(); // escapes control bytes
        for (const QList<QVariant> &l : log)
            qWarning("Log: %s", qPrintable(l.at(0).toString()));
        return false;
    }
    const QString via = ready.at(0).at(0).toJsonObject().value(u"status").toString();
    qInfo("Reader answered with \"%s\"", qPrintable(via));
    if (!QTest::qWaitFor([&conn] { return !conn.isBusy(); }, 1000))
        return false;
    conn.setTimeout(30000);
    return true;
}

QJsonObject TestHardware::call(ReaderConnection &conn, const QJsonObject &cmd, int waitMs)
{
    QSignalSpy finished(&conn, &ReaderConnection::actionFinished);
    if (!conn.startAction(u"hw"_s, u"Hardware test"_s, cmd))
        return {};
    if (!finished.wait(waitMs))
        return {};
    return finished.at(0).at(1).toJsonObject();
}

// Line without action; waits for the next reply
QJsonObject TestHardware::rawCall(ReaderConnection &conn, const QByteArray &line)
{
    QSignalSpy messages(&conn, &ReaderConnection::messageReceived);
    if (!conn.sendRaw(line) || !messages.wait(5000))
        return {};
    return messages.at(0).at(0).toJsonObject();
}

void TestHardware::initTestCase()
{
    m_port = qEnvironmentVariable("OMNISPOOL_TEST_PORT");
    if (m_port.isEmpty())
        QSKIP("OMNISPOOL_TEST_PORT not set");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolHardwareTest"_s);

    ReaderConnection conn;
    QVERIFY2(open(conn), "Reader not ready");
    const QJsonObject ping = call(conn, {{u"cmd"_s, u"ping"_s}});
    QCOMPARE(ping.value(u"fw").toInt(), currentFirmware(ping.value(u"board").toString()));
    QCOMPARE(ping.value(u"proto").toInt(), SP_PROTOCOL_VERSION);
    const QJsonObject sel = call(conn, {{u"cmd"_s, u"select"_s}, {u"timeout"_s, 2000}});
    m_only = qEnvironmentVariable("OMNISPOOL_TEST_UID");
    if (!m_only.isEmpty())
        QCOMPARE(sel.value(u"uid").toString(), m_only);
    const tagid::Identity id = tagid::fromResponse(sel);
    const int blocks = tagid::toCore(id).classicBlocks();
    if (blocks != 64 && blocks != 256)
        m_mfcSkip = u"No MIFARE Classic 1K/4K on the reader: use a blank one"_s;
    // Remove what a stopped run left
    for (const auto pwd : {TestPwd, SecondPwd})
        call(conn, {{u"cmd"_s, u"ntagunprotect"_s}, {u"uid"_s, id.uid}, {u"pwd"_s, pwd}});
    const QJsonObject r = call(conn, {{u"cmd"_s, u"ntagread"_s}});
    if (code(r) == proto::str(SP_ERR_NO_TAG) || code(r) == proto::str(SP_ERR_WRONG_TAG)) {
        m_ntagSkip = u"No NTAG on the reader: use a free NTAG213/215/216"_s;
        return;
    }
    const ntag::TagInfo tag = ntag::fromResponse(r);
    QVERIFY2(tag.isValid(), qPrintable(QString::fromUtf8(QJsonDocument(r).toJson())));
    qInfo("%s", qPrintable(ntag::describe(tag)));
    if (tag.isReadOnly() || tag.isPasswordProtected())
        m_ntagSkip = u"Tag is locked or protected by another password: use a free NTAG213/215/216"_s;
    if (!m_ntagSkip.isEmpty())
        return;
    QVERIFY(tag.isFormatted());
    m_original = tag; // cleanupTestCase restores only this
}

void TestHardware::cleanupTestCase()
{
    if (!m_original.isValid())
        return;
    ReaderConnection conn;
    QVERIFY(open(conn));
    for (const auto pwd : {TestPwd, SecondPwd})
        call(conn, {{u"cmd"_s, u"ntagunprotect"_s}, {u"uid"_s, m_original.uid}, {u"pwd"_s, pwd}});
    const QJsonObject w = call(conn, {{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, m_original.uid}, {u"page"_s, 4},
                                      {u"data"_s, QString::fromLatin1(m_original.data.toHex())}});
    QVERIFY2(status(w) == "ok"_L1, qPrintable(error(w)));
    const ntag::TagInfo back = ntag::fromResponse(call(conn, {{u"cmd"_s, u"ntagread"_s}}));
    QCOMPARE(back.data, m_original.data);
    QCOMPARE(back.auth0, 255);
    qInfo("Original tag content restored.");
}

// Clicks "Write tag", only for the tag named
void TestHardware::write(MainWindow &window)
{
    window.connection()->setExpectedUid(m_only);
    window.findChild<QPushButton *>(u"openSpoolWrite"_s)->click();
}

void TestHardware::appWriteProtectReadUnprotect()
{
    if (!m_ntagSkip.isEmpty())
        QSKIP(qPrintable(m_ntagSkip));
    MainWindow window;
    QVERIFY(open(*window.connection()));
    auto *log = window.findChild<QPlainTextEdit *>(u"log"_s);
    const auto waitLog = [log](const QString &text) {
        return QTest::qWaitFor([&] { return log->toPlainText().contains(text); }, 30000);
    };
    window.findChild<QComboBox *>(u"brandCombo"_s)->setEditText(u"OmniSpool Test"_s);
    window.findChild<QComboBox *>(u"typeCombo"_s)->setEditText(u"PETG"_s);
    window.findChild<QLineEdit *>(u"colorHex"_s)->setText(u"12AB34"_s);
    window.findChild<QLineEdit *>(u"noteEdit"_s)->setText(u"Hardware test"_s);
    if (m_original.type == "NTAG213"_L1) {
        // The app adds the material: never 144 bytes
        write(window);
        QVERIFY2(waitLog(u"nothing written. The data does not fit on the NTAG213"_s), qPrintable(log->toPlainText()));
        QVERIFY(log->toPlainText().contains(u"144 available"_s));
        const ntag::TagInfo t = ntag::fromResponse(call(*window.connection(), {{u"cmd"_s, u"ntagread"_s}}));
        QCOMPARE(t.data, m_original.data);
        QCOMPARE(t.auth0, 255);
        return;
    }
    auto *box = window.findChild<NtagProtectionBox *>(u"protectionBox"_s);
    box->addSessionPassword({u"HW"_s, QByteArray::fromHex(TestPwd.data()),
                             QByteArray::fromHex(TestPack.data())});
    window.findChild<QRadioButton *>(u"protectPassword"_s)->setChecked(true);

    write(window);
    QVERIFY2(waitLog(u"Tag protected with password \"HW\""_s), qPrintable(log->toPlainText()));

    // Clear the form, read the tag
    window.findChild<QLineEdit *>(u"colorHex"_s)->clear();
    window.findChild<QLineEdit *>(u"noteEdit"_s)->clear();
    window.findChild<QComboBox *>(u"brandCombo"_s)->clearEditText();
    window.findChild<QComboBox *>(u"typeCombo"_s)->clearEditText();
    window.findChild<QPushButton *>(u"openSpoolRead"_s)->click();
    QVERIFY2(waitLog(u"OpenSpool data read."_s), qPrintable(log->toPlainText()));
    QVERIFY(log->toPlainText().contains(u"Protected with a password."_s));
    QCOMPARE(window.findChild<QComboBox *>(u"brandCombo"_s)->currentText(), u"OmniSpool Test"_s);
    QCOMPARE(window.findChild<QComboBox *>(u"typeCombo"_s)->currentText(), u"PETG"_s);
    QCOMPARE(window.findChild<QLineEdit *>(u"colorHex"_s)->text(), u"12AB34"_s);
    QCOMPARE(window.findChild<QLineEdit *>(u"noteEdit"_s)->text(), u"Hardware test"_s);
    QCOMPARE(window.findChild<QSpinBox *>(u"minTemp"_s)->value(), 220);
    QCOMPARE(window.findChild<QSpinBox *>(u"maxTemp"_s)->value(), 260);

    // Protection "none": write with password, then remove it
    window.findChild<QRadioButton *>(u"protectNone"_s)->setChecked(true);
    acceptQuestion();
    write(window);
    QVERIFY2(waitLog(u"Password protection removed from the tag."_s), qPrintable(log->toPlainText()));
    qInfo("%s", qPrintable(log->toPlainText()));
}

void TestHardware::appMfcWriteProtectRead()
{
    if (!m_mfcSkip.isEmpty())
        QSKIP(qPrintable(m_mfcSkip));
    MainWindow window;
    QVERIFY(open(*window.connection()));
    auto *log = window.findChild<QPlainTextEdit *>(u"log"_s);
    // n-th occurrence; the log only grows
    const auto waitLog = [log](const QString &text, int n) {
        return QTest::qWaitFor([&] { return log->toPlainText().count(text) >= n; }, 30000);
    };
    auto *hex = window.findChild<QLineEdit *>(u"colorHex"_s);
    auto *note = window.findChild<QLineEdit *>(u"noteEdit"_s);
    auto *read = window.findChild<QPushButton *>(u"openSpoolRead"_s);
    auto *brand = window.findChild<QComboBox *>(u"brandCombo"_s);
    auto *type = window.findChild<QComboBox *>(u"typeCombo"_s);
    brand->setEditText(u"OmniSpool Test"_s);
    type->setEditText(u"PETG"_s);
    hex->setText(u"12AB34"_s);
    note->setText(u"Hardware test"_s);
    auto *box = window.findChild<NtagProtectionBox *>(u"protectionBox"_s);
    box->addSessionPassword({u"HW"_s, QByteArray::fromHex(TestPwd.data()),
                             QByteArray::fromHex(TestPack.data())});
    const QString written = u"OpenSpool data written."_s;
    const QString dataRead = u"OpenSpool data read."_s;
    const QString locked = u"Protected with a password."_s;

    // Blank or NDEF tag, no protection
    window.findChild<QRadioButton *>(u"protectNone"_s)->setChecked(true);
    write(window);
    QVERIFY2(waitLog(written, 1), qPrintable(log->toPlainText()));
    hex->clear();
    note->clear();
    brand->clearEditText();
    type->clearEditText();
    read->click();
    QVERIFY2(waitLog(dataRead, 1), qPrintable(log->toPlainText()));
    QCOMPARE(log->toPlainText().count(locked), 0);
    QCOMPARE(brand->currentText(), u"OmniSpool Test"_s);
    QCOMPARE(type->currentText(), u"PETG"_s);
    QCOMPARE(hex->text(), u"12AB34"_s);
    QCOMPARE(note->text(), u"Hardware test"_s);
    QCOMPARE(window.findChild<QSpinBox *>(u"minTemp"_s)->value(), 220);
    QCOMPARE(window.findChild<QSpinBox *>(u"maxTemp"_s)->value(), 260);

    // Password: key B is PWD plus PACK
    window.findChild<QRadioButton *>(u"protectPassword"_s)->setChecked(true);
    write(window);
    QVERIFY2(waitLog(u"Tag protected with password \"HW\""_s, 1), qPrintable(log->toPlainText()));
    read->click();
    QVERIFY2(waitLog(dataRead, 2), qPrintable(log->toPlainText()));
    QCOMPARE(log->toPlainText().count(locked), 1);

    // None again: key B back to FFFFFFFFFFFF
    window.findChild<QRadioButton *>(u"protectNone"_s)->setChecked(true);
    acceptQuestion();
    write(window);
    QVERIFY2(waitLog(written, 3), qPrintable(log->toPlainText()));
    read->click();
    QVERIFY2(waitLog(dataRead, 3), qPrintable(log->toPlainText()));
    QCOMPARE(log->toPlainText().count(locked), 1);
    qInfo("%s", qPrintable(log->toPlainText()));
}

void TestHardware::firmwareNtagCommands()
{
    if (!m_ntagSkip.isEmpty())
        QSKIP(qPrintable(m_ntagSkip));
    ReaderConnection conn;
    QVERIFY(open(conn));
    OpenSpoolData d;
    // 148 bytes; 144 fill an NTAG213 exactly
    d.brand = m_original.type == "NTAG213"_L1 ? u"Gen"_s : u"Generic"_s;
    d.type = u"PLA"_s;
    d.colorHex = u"FFAABB"_s;
    d.minTemp = 220;
    d.maxTemp = 240;
    QByteArray image = ndef::wrapTlv(openspool::toNdefMessage(d));
    while (image.size() % 4)
        image.append('\0');
    const QString hex = QString::fromLatin1(image.toHex());
    const QString uid = m_original.uid;
    const QJsonObject write{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, uid}, {u"page"_s, 4}, {u"data"_s, hex}};

    QJsonObject r = call(conn, write);
    QVERIFY2(status(r) == "ok"_L1, qPrintable(compact(r)));
    QCOMPARE(r.value(u"bytes").toInt(), image.size());
    ntag::TagInfo t = ntag::fromResponse(call(conn, {{u"cmd"_s, u"ntagread"_s}}));
    QCOMPARE(t.data.left(image.size()), image);

    // Password set: reading free, writing needs it
    r = call(conn, {{u"cmd"_s, u"ntagprotect"_s}, {u"uid"_s, uid}, {u"newpwd"_s, TestPwd},
                    {u"pack"_s, TestPack}, {u"auth0"_s, 2}});
    QVERIFY2(status(r) == "ok"_L1, qPrintable(error(r)));
    t = ntag::fromResponse(call(conn, {{u"cmd"_s, u"ntagread"_s}}));
    QCOMPARE(t.auth0, 2);
    QCOMPARE(t.access & 0x80, 0);
    // Other content: nothing of it may arrive
    QJsonObject other = write;
    other.insert(u"data"_s, hex.toUpper().replace(u"464641414242"_s, u"303031313232"_s));
    QVERIFY(other.value(u"data"_s) != QJsonValue(hex.toUpper()));
    r = call(conn, other);
    const int failed = r.value(u"page").toInt();
    // Split writes send the last part first
    QVERIFY2(code(r) == "write_failed"_L1 && failed >= 4 && failed < 4 + int(image.size()) / 4,
             qPrintable(compact(r)));
    QCOMPARE(error(r), u"Write failed"_s); // no guess at the reason
    t = ntag::fromResponse(call(conn, {{u"cmd"_s, u"ntagread"_s}}));
    QCOMPARE(t.data.left(image.size()), image);
    // Zeros to page 3 (CC): harmless, still refused
    r = call(conn, {{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, uid}, {u"page"_s, 3}, {u"data"_s, u"00000000"_s}});
    QVERIFY2(code(r) == "write_failed"_L1 && r.value(u"page").toInt() == 3, qPrintable(compact(r)));
    QJsonObject withPwd = write;
    withPwd.insert(u"pwd"_s, u"99999999"_s);
    r = call(conn, withPwd);
    QVERIFY2(error(r).contains(u"Password authentication failed"_s), qPrintable(error(r)));
    withPwd.insert(u"pwd"_s, TestPwd);
    r = call(conn, withPwd);
    QVERIFY2(status(r) == "ok"_L1, qPrintable(error(r)));

    // Change the password, then remove the protection
    r = call(conn, {{u"cmd"_s, u"ntagprotect"_s}, {u"uid"_s, uid}, {u"pwd"_s, TestPwd}, {u"newpwd"_s, SecondPwd},
                    {u"pack"_s, SecondPack}, {u"auth0"_s, 2}});
    QVERIFY2(status(r) == "ok"_L1, qPrintable(error(r)));
    r = call(conn, {{u"cmd"_s, u"ntagunprotect"_s}, {u"uid"_s, uid}, {u"pwd"_s, TestPwd}});
    QVERIFY2(error(r).contains(u"Password authentication failed"_s), qPrintable(error(r)));
    r = call(conn, {{u"cmd"_s, u"ntagunprotect"_s}, {u"uid"_s, uid}, {u"pwd"_s, SecondPwd}});
    QVERIFY2(status(r) == "ok"_L1, qPrintable(error(r)));
    t = ntag::fromResponse(call(conn, {{u"cmd"_s, u"ntagread"_s}}));
    QCOMPARE(t.auth0, 255);
    r = call(conn, write);
    QVERIFY2(status(r) == "ok"_L1, qPrintable(error(r)));
}

void TestHardware::firmwareRejectsInvalidInput()
{
    if (!m_ntagSkip.isEmpty())
        QSKIP(qPrintable(m_ntagSkip));
    ReaderConnection conn;
    QVERIFY(open(conn));
    const QString uid = m_original.uid;
    const int last = m_original.type == "NTAG213"_L1 ? 0x27 : m_original.type == "NTAG215"_L1 ? 0x81 : 0xE1;
    const QByteArray before = ntag::fromResponse(call(conn, {{u"cmd"_s, u"ntagread"_s}})).data;
    const struct
    {
        QJsonObject cmd;
        QString part;
        QLatin1StringView code;
    } cases[] = {
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, uid}, {u"page"_s, 2}, {u"data"_s, u"00000000"_s}}, u"Invalid page"_s,
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, uid}, {u"page"_s, last}, {u"data"_s, u"0000000000000000"_s}},
         u"Page range"_s, "invalid_argument"_L1},
        // Part of a longer write: refused before writing
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, uid}, {u"page"_s, 4}, {u"data"_s, u"00000000"_s}, {u"end"_s, last + 1}},
         u"Page range"_s, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, uid}, {u"page"_s, 4}, {u"data"_s, u"0000000000000000"_s}, {u"end"_s, 4}},
         u"Invalid end"_s, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, uid}, {u"page"_s, 4}, {u"data"_s, u"XYZ0"_s}}, u"Invalid data"_s,
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, uid}, {u"page"_s, 4}, {u"data"_s, u"AABBCC"_s}}, u"Invalid data"_s,
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"page"_s, 4}, {u"data"_s, u"00000000"_s},
          {u"uid"_s, u"00000000000000"_s}}, u"Another tag"_s, "tag_mismatch"_L1},
        {{{u"cmd"_s, u"ntagprotect"_s}, {u"uid"_s, uid}, {u"newpwd"_s, u"123"_s}, {u"pack"_s, TestPack},
          {u"auth0"_s, 2}}, u"Invalid newpwd"_s, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagprotect"_s}, {u"uid"_s, uid}, {u"newpwd"_s, TestPwd}, {u"pack"_s, TestPack},
          {u"auth0"_s, 300}}, u"Invalid newpwd"_s, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagunprotect"_s}, {u"uid"_s, uid}}, u"Password required"_s, "missing_argument"_L1},
        {{{u"cmd"_s, u"ntaglock"_s}}, u"uid required"_s, "missing_argument"_L1},
        {{{u"cmd"_s, u"ntagread"_s}, {u"pwd"_s, u"XYZ"_s}}, u"Invalid password"_s,
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"scan"_s}, {u"uid"_s, uid}}, u"Not a MIFARE Classic tag"_s, "wrong_tag"_L1},
        {{{u"cmd"_s, u"gibtsnicht"_s}}, u"Unknown command"_s, "unknown_command"_L1},
    };
    for (const auto &c : cases) {
        if (c.cmd.contains(u"end") && !knowsEnd(conn.readerInfo()))
            continue;
        const QJsonObject r = call(conn, c.cmd);
        QVERIFY2(status(r) == "error"_L1 && error(r).contains(c.part) && code(r) == c.code,
                 qPrintable(compact(c.cmd) + u" -> "_s + compact(r)));
    }
    // Tag unchanged, unprotected
    const ntag::TagInfo t = ntag::fromResponse(call(conn, {{u"cmd"_s, u"ntagread"_s}}));
    QCOMPARE(t.auth0, 255);
    QVERIFY(!t.isReadOnly());
    QCOMPARE(t.data, before);
}

// Envelope, identification, options, errors; no tag writes
void TestHardware::firmwareEnvelope()
{
    ReaderConnection conn;
    QVERIFY(open(conn));
    const ReaderInfo info = conn.readerInfo();
    QCOMPARE(info.protocol(), SP_PROTOCOL_VERSION);
    QVERIFY2(!hw::mcuCandidates(info.mcu()).isEmpty(), qPrintable(info.mcu()));
    QVERIFY(info.supports(proto::str(SP_CMD_SUBSCRIBE)));
    QVERIFY(info.supports(proto::str(SP_CMD_NTAG_LOCK)));
    QCOMPARE(info.readers().size(), 1);
    const QString chip = info.readers().at(0).chip;
    // 8-bit AVR boards name no chips
    const bool settings = info.supports(proto::str(SP_CMD_CFG_SET));
    QVERIFY2(!settings || info.chips().contains(chip.toLower()), qPrintable(chip));
    qInfo("%s, version %s", qPrintable(chip), qPrintable(info.readers().at(0).version));
    QVERIFY(info.hasRf(proto::str(SP_RF_14A)));
    QCOMPARE(info.maxLine(), 300);
    QCOMPARE(info.maxData(), 300);
    if (settings && info.board().isEmpty()) // board images leave some out
        QCOMPARE(info.chips().size(), 7);
    if (chip == "MFRC522"_L1)
        QVERIFY(info.hasFullRaw());
    QCOMPARE(info.events(), QStringList{u"progress"_s});

    // Replies echo "cmd" and "id"
    const QJsonObject ping = call(conn, {{u"cmd"_s, u"ping"_s}});
    QCOMPARE(ping.value(u"cmd").toString(), u"ping"_s);
    QVERIFY(ping.value(u"id").toInt() > 0);

    // Valid options
    QJsonObject r = call(conn, {{u"cmd"_s, u"ping"_s}, {u"reader"_s, 0}, {u"timeout"_s, 100}});
    QVERIFY2(status(r) == "ok"_L1, qPrintable(compact(r)));
    r = call(conn, {{u"cmd"_s, u"subscribe"_s},
                    {u"events"_s, QJsonArray{u"progress"_s, u"nonsense"_s}}});
    QCOMPARE(r.value(u"events").toArray(), QJsonArray{u"progress"_s});
    r = call(conn, {{u"cmd"_s, u"subscribe"_s}, {u"events"_s, QJsonArray()}});
    QCOMPARE(r.value(u"events").toArray(), QJsonArray());

    // Invalid options and arguments
    const struct
    {
        QJsonObject cmd;
        QLatin1StringView code;
    } cases[] = {
        {{{u"cmd"_s, u"ping"_s}, {u"reader"_s, 1}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ping"_s}, {u"reader"_s, u"0"_s}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ping"_s}, {u"timeout"_s, 99}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ping"_s}, {u"timeout"_s, 60001}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ping"_s}, {u"timeout"_s, 1.5}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"subscribe"_s}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"subscribe"_s}, {u"events"_s, u"progress"_s}}, "invalid_argument"_L1},
    };
    for (const auto &c : cases) {
        r = call(conn, c.cmd);
        QVERIFY2(status(r) == "error"_L1 && code(r) == c.code,
                 qPrintable(compact(c.cmd) + u" -> "_s + compact(r)));
    }

    // Raw lines: invalid id, no JSON, too long
    r = rawCall(conn, R"({"cmd":"ping","id":0})");
    QCOMPARE(code(r), u"invalid_argument"_s);
    QVERIFY(!r.contains(u"id"));
    r = rawCall(conn, R"({"cmd":"ping","id":"7"})");
    QCOMPARE(code(r), u"invalid_argument"_s);
    r = rawCall(conn, R"([1,2])");
    QCOMPARE(code(r), u"invalid_json"_s);
    // Only JSON as in RFC 8259
    for (const char *line : {R"({'cmd':"ping"})", R"({"cmd":'ping'})", R"({cmd:"ping"})", R"({"cmd":"ping","x":"\'"})",
                             R"({"cmd":"ping","x":+1})", R"({"cmd":"ping"} x)", R"({"cmd":"ping"}{})"}) {
        r = rawCall(conn, line);
        QVERIFY2(code(r) == u"invalid_json"_s, line);
    }
    r = rawCall(conn, R"( { "cmd" : "ping" , "x" : [ -1.5e+2 , "\"\/\u00e4" ] } )");
    QCOMPARE(status(r), u"ok"_s);
    r = rawCall(conn, R"({"cmd":"ping","x":")" + QByteArray(8200, 'a') + R"("})");
    QCOMPARE(code(r), u"line_too_long"_s);
    r = rawCall(conn, R"({"cmd":"ping","id":12345})");
    QCOMPARE(status(r), u"ok"_s);
    QCOMPARE(r.value(u"id").toInt(), 12345);
}

// Refused before tag access; unknown uid guards too
void TestHardware::firmwareWrongType()
{
    ReaderConnection conn;
    QVERIFY(open(conn));
    const QString key = u"FFFFFFFFFFFF"_s;
    for (const QJsonValue &v : {QJsonValue(1), QJsonValue(u"yes"_s), QJsonValue(QJsonArray())}) {
        const QJsonObject cmd{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 0}, {u"count"_s, 1},
                              {u"key"_s, key}, {u"anytype"_s, v}};
        const QJsonObject r = call(conn, cmd);
        QVERIFY2(status(r) == "error"_L1 && code(r) == "invalid_argument"_L1,
                 qPrintable(compact(cmd) + u" -> "_s + compact(r)));
    }
    // SAK 00 or a longer UID's ATQA: never
    for (const char *block0 : {"00000000000044006263646566676869", "00000000000844006263646566676869"}) {
        const QJsonObject cmd{{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, 0}, {u"block0"_s, true},
                              {u"key"_s, key}, {u"uid"_s, u"00000000"_s},
                              {u"data"_s, QString::fromLatin1(block0)}};
        const QJsonObject r = call(conn, cmd);
        QVERIFY2(status(r) == "error"_L1 && code(r) == "invalid_argument"_L1
                     && r.value(u"block"_s).toInt(-1) == 0,
                 qPrintable(compact(cmd) + u" -> "_s + compact(r)));
    }
}

void TestHardware::firmwareScan()
{
    ReaderConnection conn;
    QVERIFY(open(conn));
    // Invalid keys: refused before tag access
    const QString key = u"FFFFFFFFFFFF"_s;
    const QJsonValue bad[] = {QJsonValue(123), QJsonValue(QJsonArray{key}), QJsonValue(QString()),
                              QJsonValue(key.left(11)), QJsonValue(key + u"F"_s),
                              QJsonValue(key.repeated(17)), QJsonValue(u"G"_s + key.mid(1)),
                              QJsonValue(true)};
    for (const QJsonValue &v : bad) {
        const QJsonObject cmd{{u"cmd"_s, u"scan"_s}, {u"uid"_s, u"00000000"_s}, {u"keys"_s, v}};
        const QJsonObject r = call(conn, cmd);
        QVERIFY2(status(r) == "error"_L1 && code(r) == "invalid_argument"_L1,
                 qPrintable(compact(cmd) + u" -> "_s + compact(r)));
    }
    const tagid::Identity id =
        tagid::fromResponse(call(conn, {{u"cmd"_s, u"select"_s}, {u"timeout"_s, 2000}}));
    if (!id.isClassic())
        QSKIP("No MIFARE Classic on the reader");
    if (!m_only.isEmpty())
        QCOMPARE(id.uid, m_only);
    QString keys;
    for (const QByteArray &k : BambuDump::deriveKeysA(QByteArray::fromHex(id.uid.toLatin1())))
        keys += QString::fromLatin1(k.toHex().toUpper());
    // Keyed scan finds at least the plain one
    QElapsedTimer t;
    t.start();
    const QJsonObject plain = call(conn, {{u"cmd"_s, u"scan"_s}, {u"uid"_s, id.uid}}, 120000);
    const qint64 plainMs = t.restart();
    const QJsonObject keyed = call(conn, {{u"cmd"_s, u"scan"_s}, {u"uid"_s, id.uid}, {u"keys"_s, keys}}, 120000);
    const qint64 keyedMs = t.elapsed();
    QCOMPARE(status(plain), u"ok"_s);
    QCOMPARE(status(keyed), u"ok"_s);
    const QJsonArray a = plain.value(u"sectors"_s).toArray();
    const QJsonArray b = keyed.value(u"sectors"_s).toArray();
    QCOMPARE(a.size(), b.size());
    int extra = 0;
    for (qsizetype i = 0; i < a.size(); ++i) {
        const QJsonObject x = a.at(i).toObject();
        const QJsonObject y = b.at(i).toObject();
        if (x.value(u"key"_s).toString() == u"-"_s) {
            extra += y.value(u"key"_s).toString() != u"-"_s;
            continue;
        }
        QVERIFY2(y.value(u"key"_s).toString() != u"-"_s, qPrintable(compact(y)));
        QCOMPARE(y.value(u"read"_s).toBool(), x.value(u"read"_s).toBool());
        // Key A keeps its try
        if (x.value(u"key"_s) == y.value(u"key"_s))
            QCOMPARE(x.value(u"slot"_s).toString(), y.value(u"slot"_s).toString());
    }
    qInfo().noquote() << "UID" << id.uid << "plain scan" << plainMs << "ms, with keys" << keyedMs
                      << "ms, sectors found only with keys:" << extra;
}

// Nothing is written: only refused writes
void TestHardware::firmwareIso15693()
{
    ReaderConnection conn;
    QVERIFY(open(conn));
    const ReaderInfo info = conn.readerInfo();
    if (!info.supports(proto::str(SP_CMD_I15_INV))) // 8-bit AVR
        QSKIP("No ISO 15693 commands on this board");
    QVERIFY(info.supports(proto::str(SP_CMD_I15_XFER)));
    const QJsonObject inventory{{u"cmd"_s, u"i15inv"_s}, {u"timeout"_s, 500}};
    const QString uid = u"E000000000000000"_s;
    const auto xfer = [](QJsonObject more) {
        more.insert(u"cmd"_s, u"i15xfer"_s);
        return more;
    };
    const QList<std::pair<QJsonObject, QString>> refused{
        {xfer({}), u"missing_argument"_s},
        {xfer({{u"data"_s, u""_s}}), u"invalid_argument"_s},
        {xfer({{u"data"_s, u"2B0"_s}}), u"invalid_argument"_s},
        {xfer({{u"data"_s, u"20"_s.repeated(54)}}), u"invalid_argument"_s},
        {xfer({{u"data"_s, u"010000"_s}}), u"invalid_argument"_s},
        {xfer({{u"data"_s, u"2000"_s}, {u"flags"_s, 2}}), u"invalid_argument"_s},
        {xfer({{u"data"_s, u"2B"_s}, {u"uid"_s, u"11223344"_s}}), u"invalid_argument"_s},
        {xfer({{u"data"_s, u"210000000000"_s}}), u"missing_argument"_s},
        {xfer({{u"data"_s, u"210000000000"_s}, {u"uid"_s, uid}, {u"flags"_s, 64}}), u"invalid_argument"_s}};
    for (const auto &[cmd, want] : refused) {
        const QJsonObject r = call(conn, cmd);
        QVERIFY2(code(r) == want, qPrintable(compact(cmd) + compact(r)));
    }
    if (!info.hasRf(proto::str(SP_RF_15693))) {
        QCOMPARE(code(call(conn, inventory)), u"not_supported"_s);
        QCOMPARE(code(call(conn, xfer({{u"data"_s, u"2B"_s}}))), u"not_supported"_s);
        return;
    }
    const QJsonObject r = call(conn, inventory);
    QVERIFY2(status(r) == u"ok"_s || code(r) == u"no_tag"_s, qPrintable(compact(r)));
    qInfo().noquote() << "NFC-V tags:" << compact(r);
}

void TestHardware::firmwareTagAccess()
{
    ReaderConnection conn;
    QVERIFY(open(conn));
    const ReaderInfo info = conn.readerInfo();
    for (const char *cmd : {SP_CMD_SELECT, SP_CMD_MFC_READ, SP_CMD_MFC_WRITE, SP_CMD_RAW, SP_CMD_FIELD})
        QVERIFY2(info.supports(proto::str(cmd)), cmd);

    // Rejected before any tag access
    const QString key = u"FFFFFFFFFFFF"_s;
    const QString none = u"00000000"_s; // uid of no tag
    const QString block = u"00"_s.repeated(16);
    const QString badTrailer = u"FFFFFFFFFFFFFF078169FFFFFFFFFFFF"_s;
    const struct
    {
        QJsonObject cmd;
        QLatin1StringView code;
    } cases[] = {
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"key"_s, key}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"count"_s, 0}, {u"key"_s, key}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"count"_s, 65}, {u"key"_s, key}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"count"_s, 1}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"count"_s, 1}, {u"key"_s, u"FFFF"_s}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 256}, {u"count"_s, 1}, {u"key"_s, key}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"count"_s, 1}, {u"key"_s, key}, {u"keyb"_s, u"yes"_s}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 4}, {u"data"_s, u"00"_s}, {u"key"_s, key}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 0}, {u"data"_s, block}, {u"key"_s, key}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 7}, {u"data"_s, badTrailer}, {u"key"_s, key}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, none}, {u"page"_s, 2147483618LL}, {u"data"_s, u"00"_s.repeated(124)}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, none}, {u"page"_s, 65540}, {u"data"_s, u"00000000"_s}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, none}, {u"page"_s, 2}, {u"data"_s, u"00000000"_s}}, "invalid_argument"_L1},
        // end below the own range, or no page
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, none}, {u"page"_s, 4}, {u"data"_s, u"0000000000000000"_s}, {u"end"_s, 4}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, none}, {u"page"_s, 4}, {u"data"_s, u"00000000"_s}, {u"end"_s, u"x"_s}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, none}, {u"page"_s, 4}, {u"data"_s, u"00000000"_s}, {u"end"_s, 256}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 4}, {u"data"_s, block + block}, {u"key"_s, key},
          {u"end"_s, 4}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 4}, {u"data"_s, block}, {u"key"_s, key},
          {u"end"_s, 256}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagread"_s}, {u"page"_s, 65540}, {u"count"_s, 1}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"count"_s, 65537}, {u"key"_s, key}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, 4}, {u"data"_s, block}, {u"key"_s, key}, {u"uid"_s, QString()}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, 4}, {u"data"_s, block}, {u"key"_s, key}, {u"uid"_s, 5}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, 4}, {u"data"_s, block}, {u"key"_s, key},
          {u"uid"_s, QJsonValue(QJsonValue::Null)}},
         "invalid_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"page"_s, 4}, {u"data"_s, u"00000000"_s}, {u"uid"_s, QString()}},
         "invalid_argument"_L1},
        // Writing without uid
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, 4}, {u"data"_s, block}, {u"key"_s, key}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"page"_s, 4}, {u"data"_s, u"00000000"_s}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"ntagprotect"_s}, {u"newpwd"_s, TestPwd}, {u"pack"_s, TestPack}, {u"auth0"_s, 4}},
         "missing_argument"_L1},
        {{{u"cmd"_s, u"ntagunprotect"_s}, {u"pwd"_s, TestPwd}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"ntaglock"_s}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"scan"_s}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"scan"_s}, {u"uid"_s, u"zz"_s}}, "invalid_argument"_L1},
        // Missing keys
        {{{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 4}, {u"key"_s, key}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, none}, {u"page"_s, 4}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"ntagwrite"_s}, {u"uid"_s, none}, {u"data"_s, u"00000000"_s}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"ntagprotect"_s}, {u"uid"_s, none}, {u"newpwd"_s, TestPwd}, {u"pack"_s, TestPack}},
         "missing_argument"_L1},
        {{{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"count"_s, 1}, {u"key"_s, 5}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"raw"_s}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"raw"_s}, {u"data"_s, u"ABC"_s}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"raw"_s}, {u"data"_s, u"00"_s.repeated(63)}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"raw"_s}, {u"data"_s, u"26"_s}, {u"bits"_s, 8}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"raw"_s}, {u"data"_s, u"26"_s}, {u"bits"_s, 7}, {u"crc"_s, true}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"raw"_s}, {u"data"_s, u"26"_s}, {u"wupa"_s, u"x"_s}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"field"_s}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"field"_s}, {u"on"_s, 1}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwprobe"_s}, {u"block"_s, 0}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"mfcwprobe"_s}, {u"key"_s, key}}, "missing_argument"_L1},
        {{{u"cmd"_s, u"mfcwprobe"_s}, {u"block"_s, 0}, {u"key"_s, u"FFFF"_s}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwprobe"_s}, {u"block"_s, -1}, {u"key"_s, key}}, "invalid_argument"_L1},
        {{{u"cmd"_s, u"mfcwprobe"_s}, {u"block"_s, 0}, {u"key"_s, key}, {u"keyb"_s, 1}},
         "invalid_argument"_L1},
    };
    for (const auto &c : cases) {
        const QJsonObject r = call(conn, c.cmd);
        // The write probe needs incomplete frames
        const bool missing = !info.hasFullRaw() && c.cmd.value(u"cmd").toString() == "mfcwprobe"_L1;
        const bool refused = !knowsEnd(info) && c.cmd.contains(u"end") // no tag has this uid
            ? QStringList{u"wrong_tag"_s, u"tag_mismatch"_s, u"no_tag"_s}.contains(code(r))
            : code(r) == (missing ? "not_supported"_L1 : c.code);
        QVERIFY2(status(r) == "error"_L1 && refused, qPrintable(compact(c.cmd) + u" -> "_s + compact(r)));
    }
    // 65 blocks: the app refuses, too long raw
    QVERIFY(call(conn, {{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 4}, {u"data"_s, block.repeated(65)},
                        {u"key"_s, key}}).isEmpty());
    const QJsonObject longLine = rawCall(conn, QJsonDocument(QJsonObject{
        {u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, 4}, {u"data"_s, block.repeated(65)},
        {u"key"_s, key}}).toJson(QJsonDocument::Compact));
    QCOMPARE(code(longLine), u"line_too_long"_s);
    // Block 0 refused before tag access
    const QString good = u"11223344440804006263646566676869"_s; // BCC 44
    const QString badBcc = u"11223344000804006263646566676869"_s;
    const QJsonObject b0cases[] = {
        {{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 0}, {u"data"_s, good}, {u"key"_s, key},
         {u"block0"_s, u"yes"_s}},
        {{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 0}, {u"data"_s, good + block}, {u"key"_s, key},
         {u"block0"_s, true}},
        {{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, none}, {u"block"_s, 0}, {u"data"_s, badBcc}, {u"key"_s, key},
         {u"block0"_s, true}},
    };
    for (const QJsonObject &c : b0cases) {
        const QJsonObject r = call(conn, c);
        QVERIFY2(status(r) == "error"_L1 && code(r) == "invalid_argument"_L1,
                 qPrintable(compact(c) + u" -> "_s + compact(r)));
    }

    QJsonObject r = call(conn, {{u"cmd"_s, u"field"_s}, {u"on"_s, false}});
    QVERIFY2(status(r) == "ok"_L1 && !r.value(u"on").toBool(true), qPrintable(compact(r)));
    r = call(conn, {{u"cmd"_s, u"field"_s}, {u"on"_s, true}});
    QVERIFY2(status(r) == "ok"_L1 && r.value(u"on").toBool(), qPrintable(compact(r)));

    // Read-only: identification and magic probes
    r = call(conn, {{u"cmd"_s, u"select"_s}, {u"timeout"_s, 2000}});
    if (code(r) == "no_tag"_L1)
        QSKIP("No tag on the reader for select");
    QVERIFY2(status(r) == "ok"_L1, qPrintable(compact(r)));
    const tagid::Identity id = tagid::fromResponse(r);
    QVERIFY(id.isValid());
    // The probes need incomplete frames, and ISO 14443-A
    QCOMPARE(id.magicChecked, !id.isNfcV() && info.hasFullRaw());
    qInfo("select: %s", qPrintable(tagid::describe(id)));
    for (const QString &line : tagid::magicDescriptions(id))
        qInfo("  %s", qPrintable(line));
    // NTAG: READ_SIG answer, empty if none; not AVR
    QCOMPARE(id.sigRead, !id.ntagModel().isEmpty() && info.supports(proto::str(SP_CMD_CFG_SET)));
    if (id.sigRead)
        qInfo("  sig %s: %s", id.sig.toHex().toUpper().constData(),
              id.origin() == ntagsig::Origin::Nxp ? "NXP original" : "no NXP original");
    // MIFARE Classic 1K: range past the tag, unwritten
    if (tagid::toCore(id).classicBlocks() == 64 && knowsEnd(info)) {
        // Transport, NDEF or MAD key, as tests left
        QJsonObject read4, before;
        for (const QString &k : {key, u"D3F7D3F7D3F7"_s, u"A0A1A2A3A4A5"_s}) {
            read4 = {{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 4}, {u"count"_s, 1}, {u"key"_s, k}};
            before = call(conn, read4);
            if (status(before) == "ok"_L1)
                break;
        }
        QVERIFY2(status(before) == "ok"_L1, qPrintable(compact(before)));
        const QJsonObject w = call(conn, {{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, id.uid}, {u"block"_s, 4},
                                          {u"data"_s, u"AB"_s.repeated(16)}, {u"key"_s, key}, {u"end"_s, 64}});
        QVERIFY2(code(w) == "invalid_argument"_L1 && error(w).contains(u"Block range"_s), qPrintable(compact(w)));
        QCOMPARE(call(conn, read4).value(u"data"_s), before.value(u"data"_s));
    }
    // Same answer twice: the probes change nothing
    const QJsonObject again = call(conn, {{u"cmd"_s, u"select"_s}, {u"timeout"_s, 2000}});
    QCOMPARE(tagid::fromResponse(again).uid, id.uid);
    QCOMPARE(tagid::fromResponse(again).magic, id.magic);
    QCOMPARE(tagid::fromResponse(again).sak, id.sak);
    QCOMPARE(tagid::fromResponse(again).sig, id.sig);
}

// cfgget/cfgset; no tag needed, nothing written.
// Drives the pins of the settings it tries.
void TestHardware::firmwareReaderSetting()
{
    if (qEnvironmentVariableIntValue("OMNISPOOL_TEST_SETTINGS") != 1)
        QSKIP("OMNISPOOL_TEST_SETTINGS=1 not set");
    ReaderConnection conn;
    QVERIFY(open(conn));
    if (!conn.readerInfo().supports(proto::str(SP_CMD_CFG_SET)))
        QSKIP("No reader setting on this board");
    const QJsonObject setting{{u"cmd"_s, u"cfgget"_s}, {u"name"_s, u"reader"_s}};
    QJsonObject r = call(conn, setting);
    QCOMPARE(status(r), u"ok"_s);
    const QString found = r.value(u"value").toString();
    if (!found.startsWith(u"mfrc522,spi,"_s))
        QSKIP("Written for an RC522 over SPI");
    const auto set = [&](const QString &value) {
        return call(conn, {{u"cmd"_s, u"cfgset"_s}, {u"name"_s, u"reader"_s}, {u"value"_s, value}});
    };
    // Also after a failed check
    auto restore = qScopeGuard([&] {
        if (status(set(found)) != "ok"_L1)
            qWarning("Reader setting %s not restored: restart the board", qPrintable(found));
    });
    const QString ss = found.section(u",ss="_s, 1, 1).section(u',', 0, 0);
    const QString rst = found.section(u",rst="_s, 1, 1).section(u',', 0, 0);
    QVERIFY2(!ss.isEmpty() && !rst.isEmpty(), qPrintable(found));
    // Bus pins and free pin: app tables
    const QString mcuId = hw::mcuCandidates(conn.readerInfo().mcu()).value(0);
    QHash<QString, QString> pin;
    for (const hw::PinRole &p : hw::readerPins(mcuId, u"pn5180"_s, hw::BusSpi))
        pin.insert(p.role, QString::number(p.defaultGpio));
    QVERIFY2(pin.contains(u"BUSY"_s) && pin.contains(u"SCK"_s), qPrintable(mcuId));
    const QString freePin = pin.value(u"BUSY"_s);
    qInfo("%s: free pin %s, SCK %s, MOSI %s, MISO %s", qPrintable(mcuId), qPrintable(freePin),
          qPrintable(pin.value(u"SCK"_s)), qPrintable(pin.value(u"MOSI"_s)),
          qPrintable(pin.value(u"MISO"_s)));
    for (const QString &v : {u""_s, u"mfrc522"_s, u"mfrc522,spi,ss=99"_s, u"mfrc522,i2c,addr=200"_s,
                             u"mfrc522,spi,x=1"_s, u"pn532"_s, u"pn532,spi,ss=99"_s,
                             u"pn532,i2c,addr=40"_s, u"clrc663,i2c,addr=44"_s,
                             u"clrc663,spi,ss=99"_s, u"pn5180,spi"_s, u"pn5180,spi,busy=99"_s,
                             u"pn5180,spi,busy=%1"_s.arg(ss),
                             u"pn5180,i2c,busy=%1"_s.arg(freePin),
                             u"mfrc522,spi,busy=%1"_s.arg(freePin), u"pn7150,i2c"_s,
                             u"pn7150,i2c,irq=%1"_s.arg(freePin),
                             u"pn7150,spi,irq=%1,rst=2"_s.arg(freePin),
                             u"pn7160,i2c,addr=44,irq=%1,rst=2"_s.arg(freePin),
                             u"pn7160,spi,irq=%1,rst=2"_s.arg(ss),
                             u"pn7160,i2c,irq=%1,rst=%1"_s.arg(freePin),
                             u"mfrc522,spi,irq=%1"_s.arg(freePin), u"st25r3916,spi,rst=0"_s,
                             u"st25r3916,spi,irq=%1"_s.arg(ss), u"st25r3916,i2c,addr=40"_s,
                             u"st25r3916,i2c,sda=4,scl=5,irq=4"_s,
                             u"st25r3916,spi,busy=%1"_s.arg(freePin), u"mfrc522,uart"_s,
                             // SPI setting on SPI bus pin (firmware 37)
                             u"pn5180,spi,busy=%1"_s.arg(pin.value(u"MISO"_s)),
                             u"mfrc522,spi,ss=%1"_s.arg(pin.value(u"SCK"_s)),
                             u"mfrc522,spi,rst=%1"_s.arg(pin.value(u"MOSI"_s)),
                             u"st25r3916,spi,irq=%1"_s.arg(pin.value(u"SCK"_s))}) {
        r = set(v);
        QVERIFY2(code(r) == proto::str(SP_ERR_INVALID_ARGUMENT), qPrintable(v + u' ' + compact(r)));
    }
    r = set(u"st25r3917,spi"_s);
    QVERIFY2(code(r) == proto::str(SP_ERR_NOT_SUPPORTED), qPrintable(compact(r)));
    // A wrong SS: no chip, tag commands refused
    r = set(u"mfrc522,spi,ss=4,rst=-1"_s);
    QCOMPARE(code(r), proto::str(SP_ERR_NO_READER));
    r = call(conn, {{u"cmd"_s, u"select"_s}, {u"timeout"_s, 500}});
    QCOMPARE(code(r), proto::str(SP_ERR_NO_READER));
    r = call(conn, {{u"cmd"_s, u"ping"_s}});
    QCOMPARE(r.value(u"readers").toArray(), QJsonArray{QJsonObject()}); // the slot stays
    // None of the other chips here
    for (const QString &v : {u"st25r3916,i2c"_s, u"st25r3916,i2c,irq=%1"_s.arg(freePin),
                             u"st25r3916,spi,ss=4"_s, u"pn7150,i2c,irq=%1,rst=2"_s.arg(freePin),
                             u"pn7160,spi,ss=15,irq=%1,rst=2"_s.arg(freePin),
                             u"pn5180,spi,busy=%1,rst=%2"_s.arg(freePin, rst), u"clrc663,spi"_s,
                             u"clrc663,i2c"_s, u"pn532,spi"_s,
                             // I2C may use SPI pins (firmware 37)
                             u"st25r3916,i2c,irq=%1"_s.arg(pin.value(u"MISO"_s)),
                             u"pn7160,i2c,irq=%1,rst=2"_s.arg(pin.value(u"MISO"_s)),
                             u"pn532,i2c"_s}) {
        r = set(v);
        QVERIFY2(code(r) == proto::str(SP_ERR_NO_READER), qPrintable(v + u' ' + compact(r)));
    }
    r = call(conn, setting);
    QCOMPARE(r.value(u"value").toString(), u"pn532,i2c,addr=36,rst=-1"_s);
    // Back to the chip found at boot
    r = set(found);
    QCOMPARE(status(r), u"ok"_s);
    QCOMPARE(r.value(u"value").toString(), found);
    r = call(conn, {{u"cmd"_s, u"ping"_s}});
    QCOMPARE(r.value(u"readers").toArray().size(), 1);
    QCOMPARE(set(u"auto"_s).value(u"value").toString(), found);
    restore.dismiss();
}

QTEST_MAIN(TestHardware)
#include "tst_hardware.moc"

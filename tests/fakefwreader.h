#ifndef FAKEFWREADER_H
#define FAKEFWREADER_H

#include "core/protocol.h"
#include "fakedatacard.h"
#include "loopbackdevice.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QtEndian>

#include <functional>
#include <utility>

// Reader that updates itself, answers as OmniSpool.ino
class FakeFwReader : public QObject
{
    Q_OBJECT

public:
    std::function<void(const QByteArray &)> send; // a line to the app
    int fw = 42;
    int nextFw = 43;       // after a complete update
    QString mcu = QStringLiteral("ESP32");
    bool updates = true;   // knows fwupdate
    bool deafWhenFast = false;
    bool noFast = false;   // native USB: no "baud"
    bool mute = false;
    int room = 0x1E0000;
    int maxLine = 4236;
    QSet<int> lost, garbled, altered; // data lines, counted from 1
    QSet<int> replyLost;
    int brokenAt = -1;     // this data line cannot be written
    bool wrongChip = false, damaged = false;
    bool restarts = true;  // says "ready" afterwards
    std::function<void()> onRestart;
    bool wifi = false;     // can join a network and load firmware
    QString ssid, password; // stored
    bool wireless = false;  // this connection
    bool screen = false;    // the network is chosen there
    QString name;           // in the network; empty: older firmware
    QString address = QStringLiteral("192.0.2.7");
    bool joined = true;     // false: joins after "ready"
    QString accessKey, accessSalt; // hex
    qint64 accessRounds = 0;
    int webFw = 43;         // 0: tells no version
    QStringList addresses; // asked for
    QByteArray wifiCode;   // error of the next Wi-Fi command
    QString wifiMessage;
    bool holds = false;    // answers only after interrupted()
    bool loadReplyLost = false;
    int interrupts = 0;
    int subscribeMs = 0;   // answers it later
    bool chip = true;      // false: found only after cfgset
    int settings = 0;      // cfgset so far
    FakeDataCard *card = nullptr; // of a display

    QByteArray written;    // the finished firmware
    int starts = 0, dataLines = 0, stops = 0, baud = 0;
    bool confirmed = true; // false: a reset brings the old one back
    qsizetype longest = 0;

    QJsonObject identity(const char *status) const
    {
        QJsonArray commands{QStringLiteral("ping"), QStringLiteral("subscribe"), QStringLiteral("select")};
        if (updates)
            commands.append(QStringLiteral("fwupdate"));
        if (wifi) {
            for (const char *cmd : {"wifiget", "wifiset", "fwcheck", "fwload"}) {
                const bool web = qstrncmp(cmd, "fw", 2) == 0;
                if (qstrcmp(cmd, "wifiget") == 0 || (!screen && (web || !wireless)))
                    commands.append(QString::fromLatin1(cmd));
            }
            if (!name.isEmpty() && !wireless)
                commands.append(QStringLiteral("wifipwd"));
        }
        if (card) {
            commands.append(QStringLiteral("dataget"));
            commands.append(QStringLiteral("datasave"));
        }
        if (!chip)
            commands.append(QStringLiteral("cfgset"));
        QJsonArray readers;
        if (chip)
            readers.append(QJsonObject{{QStringLiteral("chip"), QStringLiteral("PN532")}});
        QJsonObject message{{QStringLiteral("status"), QString::fromLatin1(status)},
                {QStringLiteral("device"), QStringLiteral("OmniSpool-") + mcu},
                {QStringLiteral("fw"), fw},
                {QStringLiteral("proto"), SP_PROTOCOL_VERSION},
                {QStringLiteral("mcu"), mcu},
                {QStringLiteral("cmds"), commands},
                {QStringLiteral("readers"), readers},
                {QStringLiteral("chips"), QJsonArray{QStringLiteral("mfrc522"), QStringLiteral("pn532")}},
                {QStringLiteral("maxline"), 300},
                {QStringLiteral("maxdata"), 300},
                {QStringLiteral("events"), QJsonArray{QStringLiteral("progress")}}};
        if (!name.isEmpty()) {
            message.insert(QStringLiteral("name"), name);
            if (joined)
                message.insert(QStringLiteral("address"), address);
        }
        return message;
    }

    void take(const QByteArray &line)
    {
        if (mute)
            return;
        confirmed = true;
        const QJsonObject request = QJsonDocument::fromJson(line).object();
        const QString cmd = request.value(QStringLiteral("cmd")).toString();
        if (!identity("ok").value(QStringLiteral("cmds")).toArray().contains(cmd)) {
            // Lines are not encrypted in the network
            const bool secret = (cmd == QLatin1String("wifiset") && !screen)
                || (cmd == QLatin1String("wifipwd") && !name.isEmpty());
            return fail(request, wifi && wireless && secret ? "not_supported" : "unknown_command");
        }
        if (wifi && (cmd.startsWith(QLatin1String("wifi")) || cmd == QLatin1String("fwcheck") || cmd == QLatin1String("fwload")))
            return online(request, cmd);
        if (cmd.startsWith(QLatin1String("data"))) {
            longest = qMax(longest, line.size());
            if (const QJsonObject answer = card->handle(request); !answer.isEmpty())
                reply(request, answer);
            return;
        }
        if (cmd != QLatin1String("fwupdate")) {
            settings += cmd == QLatin1String("cfgset");
            if (cmd == QLatin1String("ping"))
                reply(request, identity("ok"));
            else if (cmd == QLatin1String("cfgset"))
                fail(request, "no_reader");
            else if (cmd == QLatin1String("subscribe") && subscribeMs)
                QTimer::singleShot(subscribeMs, [this, request] {
                    reply(request, {{QStringLiteral("status"), QStringLiteral("ok")}});
                });
            else
                reply(request, {{QStringLiteral("status"), QStringLiteral("ok")}});
            return;
        }
        if (!request.contains(QStringLiteral("data")))
            return start(request);
        longest = qMax(longest, line.size());
        ++dataLines;
        if (deafWhenFast && baud)
            return;
        if (lost.contains(dataLines))
            return;
        if (garbled.contains(dataLines))
            return fail(request, "invalid_json");
        if (m_size == 0)
            return fail(request, "invalid_argument");
        for (const QString &key : {QStringLiteral("offset"), QStringLiteral("md5")}) {
            if (request.value(key).isUndefined() || request.value(key).isNull())
                return fail(request, "missing_argument");
        }
        const int offset = request.value(QStringLiteral("offset")).toInt(-1);
        if (offset != request.value(QStringLiteral("offset")).toInt(0)) // no integer
            return fail(request, "invalid_argument");
        QByteArray block = QByteArray::fromHex(request.value(QStringLiteral("data")).toString().toLatin1());
        if (block.isEmpty() || block.size() > m_size - m_got.size())
            return fail(request, "invalid_argument");
        if (altered.contains(dataLines))
            block.remove(block.size() / 2, 7); // still a valid line
        if (QCryptographicHash::hash(block, QCryptographicHash::Md5).toHex() != request.value(QStringLiteral("md5")).toString().toLatin1())
            return fail(request, "invalid_argument");
        if (offset == m_got.size()) {
            if (wrongChip || dataLines == brokenAt) {
                m_size = 0;
                return fail(request, wrongChip ? "not_supported" : "write_failed");
            }
            m_got += block;
        }
        const bool done = m_got.size() == m_size;
        if (done && (damaged || QCryptographicHash::hash(m_got, QCryptographicHash::Md5).toHex() != m_md5)) {
            m_size = 0;
            return fail(request, "verify_failed");
        }
        if (done) {
            written = m_got;
            m_size = 0;
        }
        if (!replyLost.contains(dataLines))
            reply(request, {{QStringLiteral("status"), QStringLiteral("ok")}, {QStringLiteral("offset"), m_got.size()}});
        if (done && restarts)
            QTimer::singleShot(20, this, &FakeFwReader::restart);
    }

    void interrupted()
    {
        ++interrupts;
        if (!m_held.isEmpty())
            fail(std::exchange(m_held, {}), "cancelled");
    }

    bool isHolding() const { return !m_held.isEmpty(); }

    void restart()
    {
        fw = nextFw;
        confirmed = false;
        m_size = 0;
        baud = 0;
        if (onRestart)
            onRestart();
        send(QByteArray("ets Jul 29 2019 12:21:46\r\n") + QJsonDocument(identity("ready")).toJson(QJsonDocument::Compact)
             + "\r\n");
    }

private:
    void online(const QJsonObject &request, const QString &cmd)
    {
        if (holds) {
            m_held = request;
            return;
        }
        if (!wifiCode.isEmpty()) {
            fail(request, std::exchange(wifiCode, {}).constData(), wifiMessage);
            return;
        }
        QJsonObject answer{{QStringLiteral("status"), QStringLiteral("ok")}};
        if (cmd == QLatin1String("wifipwd")) {
            accessKey = request.value(QStringLiteral("key")).toString();
            accessSalt = request.value(QStringLiteral("salt")).toString();
            accessRounds = request.value(QStringLiteral("rounds")).toInteger();
        }
        if (cmd.startsWith(QLatin1String("wifi"))) {
            if (cmd == QLatin1String("wifiset")) {
                ssid = request.value(QStringLiteral("ssid")).toString();
                password = request.value(QStringLiteral("password")).toString();
                if (!ssid.isEmpty())
                    answer.insert(QStringLiteral("address"), QStringLiteral("192.0.2.7"));
            }
            answer.insert(QStringLiteral("ssid"), ssid);
            if (!name.isEmpty()) {
                if (cmd == QLatin1String("wifiget") && !joined)
                    answer.insert(QStringLiteral("address"), address);
                answer.insert(QStringLiteral("name"), name);
                answer.insert(QStringLiteral("protected"), !accessKey.isEmpty());
            }
            reply(request, answer);
            return;
        }
        addresses << request.value(QStringLiteral("url")).toString();
        const bool install = cmd == QLatin1String("fwload");
        if (const int wanted = request.value(QStringLiteral("fw")).toInt(webFw); install && wanted != webFw)
            return fail(request, "update_refused", QStringLiteral("The address has another version now. Nothing was changed."));
        if (webFw)
            answer.insert(QStringLiteral("fw"), webFw);
        answer.insert(QStringLiteral("size"), 1000000);
        for (int done = 250000; install && done <= 1000000; done += 250000)
            reply(request, {{QStringLiteral("status"), QStringLiteral("event")},
                            {QStringLiteral("event"), QStringLiteral("progress")},
                            {QStringLiteral("done"), done},
                            {QStringLiteral("total"), 1000000}});
        if (!install || !loadReplyLost)
            reply(request, answer);
        if (install && restarts)
            QTimer::singleShot(20, this, &FakeFwReader::restart);
    }
    void start(const QJsonObject &request)
    {
        const int size = request.value(QStringLiteral("size")).toInt(-1);
        if (size == 0) {
            ++stops;
            m_size = 0;
            return reply(request, {{QStringLiteral("status"), QStringLiteral("ok")}});
        }
        const QByteArray md5 = request.value(QStringLiteral("md5")).toString().toLatin1();
        const int speed = request.value(QStringLiteral("baud")).toInt(request.contains(QStringLiteral("baud")) ? -1 : 115200);
        if (size < 0 || md5.size() != 32 || QByteArray::fromHex(md5).size() != 16 || speed < 115200 || speed > 921600)
            return fail(request, "invalid_argument");
        ++starts;
        if (size > room)
            return fail(request, "no_storage");
        m_size = size;
        m_md5 = md5;
        m_got.clear();
        QJsonObject answer{{QStringLiteral("status"), QStringLiteral("ok")},
                           {QStringLiteral("offset"), 0},
                           {QStringLiteral("maxline"), maxLine}};
        baud = noFast || speed == 115200 ? 0 : speed;
        if (baud)
            answer.insert(QStringLiteral("baud"), baud);
        reply(request, answer);
    }
    void fail(const QJsonObject &request, const char *code, const QString &message = {})
    {
        QJsonObject answer{{QStringLiteral("status"), QStringLiteral("error")},
                           {QStringLiteral("code"), QString::fromLatin1(code)},
                           {QStringLiteral("message"), message.isEmpty() ? QStringLiteral("Test: ") + QLatin1String(code) : message}};
        if (qstrcmp(code, "invalid_json") == 0) { // it could not read the id
            send(QJsonDocument(answer).toJson(QJsonDocument::Compact) + "\r\n");
            return;
        }
        reply(request, answer);
    }
    void reply(const QJsonObject &request, QJsonObject answer)
    {
        answer.insert(QStringLiteral("cmd"), request.value(QStringLiteral("cmd")));
        answer.insert(QStringLiteral("id"), request.value(QStringLiteral("id")));
        send(QJsonDocument(answer).toJson(QJsonDocument::Compact) + "\r\n");
    }

    int m_size = 0;
    QByteArray m_md5, m_got;
    QJsonObject m_held;
};

// Device whose other end is a FakeFwReader
class ReaderDevice : public LoopbackDevice
{
    Q_OBJECT

public:
    explicit ReaderDevice(FakeFwReader *reader)
    {
        reader->send = [this](const QByteArray &line) {
            QTimer::singleShot(0, this, [this, line] { feed(line); });
        };
        m_reader = reader;
    }

protected:
    qint64 writeData(const char *data, qint64 size) override
    {
        LoopbackDevice::writeData(data, size);
        if (size == 1 && *data == '\n') {
            takeWritten();
            m_reader->interrupted();
            return size;
        }
        for (const QByteArray &line : takeWritten().split('\n')) {
            if (!line.isEmpty())
                m_reader->take(line);
        }
        return size;
    }

private:
    FakeFwReader *m_reader;
};

// App image: header, one segment, checksum, hash
inline QByteArray fakeApp(int payload, char fill = 'x')
{
    QByteArray app(24, '\0');
    app[0] = '\xE9';
    app[1] = 1;
    app[23] = 1;
    QByteArray head(8, '\0');
    qToLittleEndian(quint32(payload), head.data() + 4);
    app += head + QByteArray(payload, fill);
    app.append((app.size() / 16 + 1) * 16 - app.size(), '\0');
    return app + QCryptographicHash::hash(app, QCryptographicHash::Sha256);
}

// As esptool merges it: partition table, app
inline QByteArray fakeImage(const QByteArray &app, quint32 at = 0x10000, int padding = 0)
{
    QByteArray image(at, '\xFF');
    const auto entry = [&image](int row, char type, quint32 offset) {
        QByteArray e(32, '\0');
        e[0] = '\xAA';
        e[1] = '\x50';
        e[2] = type;
        qToLittleEndian(offset, e.data() + 4);
        image.replace(0x8000 + row * 32, 32, e);
    };
    entry(0, 1, 0x9000);
    entry(1, 1, 0xe000);
    entry(2, 0, at);
    return image + app + QByteArray(padding, '\xFF');
}

#endif // FAKEFWREADER_H

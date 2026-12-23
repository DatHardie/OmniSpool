#ifndef FAKEFWREADER_H
#define FAKEFWREADER_H

#include "core/protocol.h"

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
    int maxLine = 4196;
    QSet<int> lost, garbled; // data lines, counted from 1
    QSet<int> replyLost;
    int brokenAt = -1;     // this data line cannot be written
    bool wrongChip = false, damaged = false;
    bool restarts = true;  // says "ready" afterwards
    std::function<void()> onRestart;

    QByteArray written;    // the finished firmware
    int starts = 0, dataLines = 0, stops = 0, baud = 0;
    bool confirmed = true; // false: a reset brings the old one back
    qsizetype longest = 0;

    QJsonObject identity(const char *status) const
    {
        QJsonArray commands{QStringLiteral("ping"), QStringLiteral("subscribe"), QStringLiteral("select")};
        if (updates)
            commands.append(QStringLiteral("fwupdate"));
        return {{QStringLiteral("status"), QString::fromLatin1(status)},
                {QStringLiteral("device"), QStringLiteral("OmniSpool-") + mcu},
                {QStringLiteral("fw"), fw},
                {QStringLiteral("proto"), SP_PROTOCOL_VERSION},
                {QStringLiteral("mcu"), mcu},
                {QStringLiteral("cmds"), commands},
                {QStringLiteral("readers"), QJsonArray{QJsonObject{{QStringLiteral("chip"), QStringLiteral("PN532")}}}},
                {QStringLiteral("maxline"), 300},
                {QStringLiteral("maxdata"), 300},
                {QStringLiteral("events"), QJsonArray{QStringLiteral("progress")}}};
    }

    void take(const QByteArray &line)
    {
        if (mute)
            return;
        confirmed = true;
        const QJsonObject request = QJsonDocument::fromJson(line).object();
        const QString cmd = request.value(QStringLiteral("cmd")).toString();
        if (cmd != QLatin1String("fwupdate")) {
            if (cmd == QLatin1String("ping"))
                reply(request, identity("ok"));
            else
                reply(request, {{QStringLiteral("status"), QStringLiteral("ok")}});
            return;
        }
        if (!updates)
            return fail(request, "unknown_command");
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
        const QByteArray block = QByteArray::fromHex(request.value(QStringLiteral("data")).toString().toLatin1());
        if (request.value(QStringLiteral("offset")).toInt(-1) == m_got.size()) {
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
    void start(const QJsonObject &request)
    {
        const int size = request.value(QStringLiteral("size")).toInt(-1);
        if (size == 0) {
            ++stops;
            m_size = 0;
            return reply(request, {{QStringLiteral("status"), QStringLiteral("ok")}});
        }
        ++starts;
        if (size > room)
            return fail(request, "no_storage");
        m_size = size;
        m_md5 = request.value(QStringLiteral("md5")).toString().toLatin1();
        m_got.clear();
        QJsonObject answer{{QStringLiteral("status"), QStringLiteral("ok")},
                           {QStringLiteral("offset"), 0},
                           {QStringLiteral("maxline"), maxLine}};
        baud = noFast ? 0 : request.value(QStringLiteral("baud")).toInt();
        if (baud)
            answer.insert(QStringLiteral("baud"), baud);
        reply(request, answer);
    }
    void fail(const QJsonObject &request, const char *code)
    {
        QJsonObject answer{{QStringLiteral("status"), QStringLiteral("error")},
                           {QStringLiteral("code"), QString::fromLatin1(code)},
                           {QStringLiteral("message"), QStringLiteral("Test: ") + QLatin1String(code)}};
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

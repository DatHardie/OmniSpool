// The PC's end of the firmware in arduino/sketch.cpp
#ifndef SKETCHBOARD_H
#define SKETCHBOARD_H

#include "arduino/sim.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QString>

using namespace Qt::StringLiterals;

// arduino/sketch.cpp
void setup();
void loop();
std::string lineBuffers(); // what the last line left there

constexpr int MaxLine = 300; // "maxline" of ready

inline QString hex(const std::vector<uint8_t> &b, size_t from = 0, size_t count = size_t(-1))
{
    const size_t n = std::min(count, b.size() - from);
    return QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(b.data()) + from, qsizetype(n)).toHex().toUpper());
}

inline QJsonObject merged(QJsonObject to, const QJsonObject &from)
{
    for (auto it = from.begin(); it != from.end(); ++it)
        to.insert(it.key(), it.value());
    return to;
}

inline QString protocol()
{
    QFile file(QStringLiteral(OMNISPOOL_PROTOCOL_MD));
    return file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll()) : QString();
}

// Keys of "ready" and "ping" in PROTOCOL.md
inline QSet<QString> documentedKeys()
{
    const QString list = protocol().section(u"\n## Identification and capabilities\n"_s, 1).section(u"\n## "_s, 0, 0);
    QSet<QString> keys;
    static const QRegularExpression entry(u"^- `(\\w+)`:"_s, QRegularExpression::MultilineOption);
    for (auto it = entry.globalMatch(list); it.hasNext();)
        keys << it.next().captured(1);
    return keys;
}

// Lines over the serial port, unless talk() differs
class SketchLine
{
public:
    virtual ~SketchLine() = default;

    static QList<QByteArray> linesOf(std::string *text)
    {
        QList<QByteArray> lines = QByteArray::fromStdString(std::exchange(*text, {})).split('\n');
        lines.removeLast(); // after the last end of line
        return lines;
    }
    static QList<QByteArray> takeLines() { return linesOf(&sim::serial.fromBoard); }
    // Everything the board says to it
    virtual QList<QByteArray> talk(const QByteArray &data)
    {
        sim::serial.toBoard.insert(sim::serial.toBoard.end(), data.begin(), data.end());
        for (int i = 0; i < 3 || !sim::serial.toBoard.empty(); i++) {
            const size_t before = sim::serial.fromBoard.size();
            loop();
            if (sim::serial.fromBoard.size() != before)
                m_deaf = qMax(m_deaf, sim::us - sim::serial.wrote);
        }
        return takeLines();
    }
    // Exactly one reply, events aside
    QJsonObject reply(const QByteArray &line)
    {
        m_events.clear();
        QJsonObject last;
        int replies = 0;
        for (const QByteArray &text : talk(line + '\n')) {
            QJsonParseError error;
            const QJsonObject o = QJsonDocument::fromJson(text, &error).object();
            if (error.error != QJsonParseError::NoError || !text.endsWith('\r'))
                qWarning("no JSON line: %s", text.constData());
            if (o["status"_L1] == "event"_L1) {
                m_events << o;
                continue;
            }
            last = o;
            replies++;
        }
        return replies == 1 ? last : QJsonObject{{u"replies"_s, replies}};
    }
    QJsonObject request(QJsonObject o)
    {
        o.insert(u"id"_s, ++m_id);
        QJsonObject r = reply(QJsonDocument(o).toJson(QJsonDocument::Compact));
        // Request number and command come back
        if (r["id"_L1] != m_id || r["cmd"_L1] != o["cmd"_L1])
            r.insert(u"echo"_s, false);
        r.remove("id"_L1);
        r.remove("cmd"_L1);
        return r;
    }
    QJsonObject request(const QString &cmd, const QJsonObject &args = {}) { return request(merged(args, {{u"cmd"_s, cmd}})); }

    static QString code(const QJsonObject &r)
    {
        const QString status = r["status"_L1].toString();
        return status == "error"_L1 ? r["code"_L1].toString() : status;
    }
    static QStringList keys(QJsonObject r)
    {
        r.remove("status"_L1);
        return r.keys();
    }

    QList<QJsonObject> m_events; // before the last reply
    int m_id = 0;
    uint64_t m_deaf = 0; // us from a reply to reading again, worst
};

#endif // SKETCHBOARD_H

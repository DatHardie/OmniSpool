#ifndef FAKECLASSIC_H
#define FAKECLASSIC_H

#include "core/mfc.h"

#include <QJsonObject>
#include <QString>

// MIFARE Classic test double, MF1S50YYX_V1 Tables 7-8
class FakeClassic
{
public:
    explicit FakeClassic(int blocks)
        : memory(blocks * 16, '\0')
    {
        for (int s = 0; s < mfc::sectorCount(blocks); ++s)
            setTrailer(s, mfc::transportKey(), QByteArray::fromHex("FF0780"), 0x69,
                       mfc::transportKey());
        memory.replace(0, 5, QByteArray::fromHex("3A1C6DAE5F"));
    }

    void setTrailer(int sector, const QByteArray &keyA, const QByteArray &access, quint8 gpb,
                    const QByteArray &keyB)
    {
        memory.replace(mfc::trailerBlock(sector) * 16, 16, mfc::trailer(keyA, access, gpb, keyB));
    }
    QByteArray block(int b) const { return memory.mid(b * 16, 16); }
    QByteArray keyA(int s) const { return block(mfc::trailerBlock(s)).left(6); }
    QByteArray keyB(int s) const { return block(mfc::trailerBlock(s)).mid(10, 6); }
    QByteArray access(int s) const { return block(mfc::trailerBlock(s)).mid(6, 3); }
    int blocks() const { return int(memory.size() / 16); }

    QJsonObject handle(const QJsonObject &cmd)
    {
        const QString name = cmd.value(QStringLiteral("cmd")).toString();
        const int first = cmd.value(QStringLiteral("block")).toInt();
        const QByteArray key = QByteArray::fromHex(cmd.value(QStringLiteral("key")).toString().toLatin1());
        const bool useB = cmd.value(QStringLiteral("keyb")).toBool();
        QJsonObject reply{{QStringLiteral("id"), cmd.value(QStringLiteral("id"))}};
        if (cmd.contains(QStringLiteral("uid")) && cmd.value(QStringLiteral("uid")).toString() != uid)
            return error(reply, "tag_mismatch", -1);
        if (name == QStringLiteral("mfcread")) {
            ++reads;
            const int count = cmd.value(QStringLiteral("count")).toInt();
            QByteArray out;
            for (int b = first; b < first + count; ++b) {
                const int s = mfc::sectorOf(b);
                if ((b == first || mfc::sectorOf(b - 1) != s) && !auth(s, key, useB))
                    return error(reply, "auth_failed", b);
                if (mfc::isTrailer(b)) {
                    const QByteArray t = block(b);
                    out += QByteArray(6, '\0') + t.mid(6, 4)
                         + (keyBReadable(s) ? t.mid(10, 6) : QByteArray(6, '\0'));
                } else if (!dataAllowed(b, useB, false)) {
                    return error(reply, "read_failed", b);
                } else {
                    out += block(b);
                }
            }
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            reply.insert(QStringLiteral("block"), first);
            reply.insert(QStringLiteral("data"), QString::fromLatin1(out.toHex().toUpper()));
            return reply;
        }
        if (name == QStringLiteral("mfcwrite")) {
            ++writes;
            const QByteArray data = QByteArray::fromHex(cmd.value(QStringLiteral("data")).toString().toLatin1());
            const int count = int(data.size() / 16);
            if (first == 0)
                return error(reply, "invalid_argument", 0);
            for (int i = 0; i < count; ++i) {
                if (mfc::isTrailer(first + i) && !mfc::accessBytesValid(data.mid(i * 16 + 6, 3)))
                    return error(reply, "invalid_argument", first + i);
            }
            int i = 0;
            while (i < count) {
                const int s = mfc::sectorOf(first + i);
                if (!auth(s, key, useB))
                    return error(reply, "auth_failed", first + i);
                int trailer = -1;
                for (; i < count && mfc::sectorOf(first + i) == s; ++i) {
                    const int b = first + i;
                    if (mfc::isTrailer(b)) {
                        trailer = i;
                        continue;
                    }
                    if (!dataAllowed(b, useB, true))
                        return error(reply, "write_failed", b);
                    memory.replace(b * 16, 16, data.mid(i * 16, 16));
                }
                if (trailer >= 0) {
                    if (!trailerWritable(s, useB))
                        return error(reply, "write_failed", first + trailer);
                    memory.replace((first + trailer) * 16, 16, data.mid(trailer * 16, 16));
                }
            }
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            reply.insert(QStringLiteral("bytes"), int(data.size()));
            return reply;
        }
        return error(reply, "unknown_command", -1);
    }

    QByteArray memory;
    QString uid = QStringLiteral("3A1C6DAE");
    int reads = 0;
    int writes = 0;

private:
    mfc::Conditions conditions(int s) const
    {
        mfc::Conditions c{};
        mfc::decodeAccess(access(s), &c);
        return c;
    }
    bool keyBReadable(int s) const
    {
        const quint8 t = conditions(s)[3];
        return t == 0 || t == 1 || t == 2;
    }
    bool auth(int s, const QByteArray &key, bool useB) const
    {
        if (useB)
            return !keyBReadable(s) && key == keyB(s);
        return key == keyA(s);
    }
    bool dataAllowed(int b, bool useB, bool write) const
    {
        const int s = mfc::sectorOf(b);
        const int offset = b - mfc::firstBlock(s);
        const quint8 c = conditions(s)[s < 32 ? offset : qMin(offset / 5, 2)];
        if (!write)
            return c == 7 ? false : (c == 3 || c == 5) ? useB : true;
        if (c == 0)
            return true;
        return (c == 3 || c == 4 || c == 6) && useB;
    }
    bool trailerWritable(int s, bool useB) const
    {
        const quint8 t = conditions(s)[3];
        return (t == 1 && !useB) || (t == 3 && useB);
    }
    static QJsonObject error(QJsonObject reply, const char *code, int block)
    {
        reply.insert(QStringLiteral("status"), QStringLiteral("error"));
        reply.insert(QStringLiteral("code"), QLatin1StringView(code));
        reply.insert(QStringLiteral("message"), QLatin1StringView(code));
        if (block >= 0)
            reply.insert(QStringLiteral("block"), block);
        return reply;
    }
};


#endif // FAKECLASSIC_H

#ifndef FAKECLASSIC_H
#define FAKECLASSIC_H

#include "qtcore.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QString>

#include <utility>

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
        // Commands that write need the uid
        if (!cmd.contains(QStringLiteral("uid"))
            && (name == QStringLiteral("mfcwrite") || name == QStringLiteral("scan")))
            return error(reply, "missing_argument", -1);
        if (cmd.contains(QStringLiteral("uid")) && cmd.value(QStringLiteral("uid")).toString() != uid)
            return error(reply, "tag_mismatch", -1);
        if (sectorsLeft == 0)
            return error(reply, "no_tag", -1);
        if (several)
            return error(reply, "several_tags", -1);
        if (chipGone)
            return error(reply, "no_reader", -1);
        if (name == QStringLiteral("select")) {
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            reply.insert(QStringLiteral("uid"), uid);
            reply.insert(QStringLiteral("type"), !classicType() ? QStringLiteral("ULTRALIGHT_NTAG")
                                                 : blocks() == 64    ? QStringLiteral("MIFARE_1K")
                                                 : blocks() == 256 ? QStringLiteral("MIFARE_4K")
                                                                   : QStringLiteral("MIFARE_MINI"));
            reply.insert(QStringLiteral("sak"), sakFromBlock0
                                                    ? QString::fromLatin1(memory.mid(5, 1).toHex().toUpper())
                                                    : QStringLiteral("08"));
            reply.insert(QStringLiteral("atqa"),
                         sakFromBlock0 ? QString::fromLatin1(QByteArray().append(memory.at(7)).append(memory.at(6))
                                                                 .toHex().toUpper())
                                       : QStringLiteral("0004"));
            if (!classicType()) {
                if (probesMagic)
                    reply.insert(QStringLiteral("magic"), QJsonArray());
                return reply;
            }
            // Gen 2 shows only with key FF
            QJsonArray magic;
            if (gen1a)
                magic.append(QStringLiteral("gen1a"));
            if (gen4)
                magic.append(QStringLiteral("gen4gtu"));
            if (block0Writable && keyA(0) == mfc::transportKey())
                magic.append(QStringLiteral("gen2"));
            for (const QString &m : extraMagic)
                magic.append(m);
            if (probesMagic)
                reply.insert(QStringLiteral("magic"), magic);
            return reply;
        }
        if (name == QStringLiteral("field")) {
            unlock = 0;
            pending = -1;
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            return reply;
        }
        if (name == QStringLiteral("raw") && cmd.value(QStringLiteral("wupa")).toBool())
            reply.insert(QStringLiteral("uid"), uid);
        if (name == QStringLiteral("raw"))
            return backdoor(reply, QByteArray::fromHex(cmd.value(QStringLiteral("data")).toString().toLatin1()));
        if (name == QStringLiteral("mfcwprobe")) {
            if (probeLost)
                return error(reply, "tag_lost", -1);
            if (!classicType() && !cmd.value(QStringLiteral("anytype")).toBool())
                return error(reply, "wrong_tag", -1);
            if (!auth(mfc::sectorOf(first), key, useB))
                return error(reply, "auth_failed", first);
            const TrailerAccess t = trailerAccess(mfc::sectorOf(first), useB);
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            reply.insert(QStringLiteral("block"), first);
            reply.insert(QStringLiteral("writable"),
                         first == 0                ? block0Takes(useB)
                         : mfc::isTrailer(first) ? (t.keyA || t.bits || t.keyB)
                                                 : dataAllowed(first, useB, true));
            return reply;
        }
        // Firmware: Classic commands only for Classic SAK
        if (name.startsWith(QStringLiteral("mfc")) && !classicType()
            && !cmd.value(QStringLiteral("anytype")).toBool())
            return error(reply, "wrong_tag", -1);
        if (name == QStringLiteral("mfcread")) {
            ++reads;
            const int count = cmd.value(QStringLiteral("count")).toInt();
            QByteArray out;
            for (int b = first; b < first + count; ++b) {
                const int s = mfc::sectorOf(b);
                if ((b == first || mfc::sectorOf(b - 1) != s) && !auth(s, key, useB))
                    return error(reply, "auth_failed", b);
                if (uselessKeyB(s, useB))
                    return error(reply, "read_failed", b);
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
            ++blockWrites;
            const QByteArray data = QByteArray::fromHex(cmd.value(QStringLiteral("data")).toString().toLatin1());
            const int count = int(data.size() / 16);
            const auto fails = [this](int b) {
                if (b != failBlock || failTimes <= 0)
                    return false;
                --failTimes;
                lostLogins += failDeafens ? 1 : 0;
                return true;
            };
            const auto stores = [this] { return failStores || (failStoresLast && failTimes == 0); };
            // Block 0 alone, valid BCC
            if (first == 0) {
                if (!cmd.value(QStringLiteral("block0")).toBool() || count != 1
                    || (data[0] ^ data[1] ^ data[2] ^ data[3]) != data[4])
                    return error(reply, "invalid_argument", 0);
                // SAK and ATQA of MIFARE Classic
                if ((quint8(data[5]) & 0x08) == 0 || (quint8(data[6]) & 0xC0) != 0)
                    return error(reply, "invalid_argument", 0);
                if (!auth(0, key, useB))
                    return error(reply, "auth_failed", 0);
                if (!block0Takes(useB))
                    return error(reply, "write_failed", 0);
                memory.replace(0, 16, data);
                uid = QString::fromLatin1(data.left(4).toHex().toUpper());
                reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
                reply.insert(QStringLiteral("bytes"), 16);
                return reply;
            }
            for (int i = 0; i < count; ++i) {
                if (mfc::isTrailer(first + i) && !mfc::accessBytesValid(data.mid(i * 16 + 6, 3)))
                    return error(reply, "invalid_argument", first + i);
            }
            int i = 0;
            while (i < count) {
                // Gone within a command: as the firmware's failAt()
                if (sectorsLeft == 0)
                    return error(reply, "tag_lost", first + i);
                if (sectorsLeft > 0)
                    --sectorsLeft;
                const int s = mfc::sectorOf(first + i);
                if (!auth(s, key, useB) || (s == deafWrite && std::exchange(deafWrite, -1) == s))
                    return error(reply, "auth_failed", first + i);
                int trailer = -1;
                for (; i < count && mfc::sectorOf(first + i) == s; ++i) {
                    const int b = first + i;
                    if (mfc::isTrailer(b)) {
                        trailer = i;
                        continue;
                    }
                    const bool lost = dataAllowed(b, useB, true) && fails(b);
                    if (!dataAllowed(b, useB, true) || (lost && !stores()))
                        return error(reply, lost ? failCode : "write_failed", b);
                    memory.replace(b * 16, 16, data.mid(i * 16, 16));
                    if (lost)
                        return error(reply, failCode, b);
                }
                if (trailer >= 0) {
                    // Only the writable parts change
                    const TrailerAccess t = trailerAccess(s, useB);
                    const bool lost = (t.keyA || t.bits || t.keyB) && fails(first + trailer);
                    if ((!t.keyA && !t.bits && !t.keyB) || (lost && !stores()))
                        return error(reply, lost ? failCode : "write_failed", first + trailer);
                    const int at = (first + trailer) * 16;
                    const QByteArray in = data.mid(trailer * 16, 16);
                    if (t.keyA)
                        memory.replace(at, 6, in.left(6));
                    if (t.bits)
                        memory.replace(at + 6, 4, in.mid(6, 4));
                    if (t.keyB)
                        memory.replace(at + 10, 6, in.mid(10, 6));
                    if (lost)
                        return error(reply, failCode, first + trailer);
                }
            }
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            reply.insert(QStringLiteral("bytes"), int(data.size()));
            return reply;
        }
        if (name == QStringLiteral("scan"))
            return scan(reply, cmd);
        if (name.startsWith(QStringLiteral("ntag")))
            return error(reply, "wrong_tag", -1);
        return error(reply, "unknown_command", -1);
    }

    QByteArray memory;
    QString uid = QStringLiteral("3A1C6DAE");
    bool block0Writable = false; // magic Gen 2/CUID
    bool block0Obeys = false;    // block 0 keeps to the access bits
    bool probeLost = false;      // mfcwprobe: the tag left
    bool sakFromBlock0 = false;  // answers with SAK/ATQA of block 0
    bool block0Takes(bool useB) const { return block0Writable && (!block0Obeys || dataAllowed(0, useB, true)); }
    bool classicType() const { return !sakFromBlock0 || (quint8(memory.at(5)) & 0x08) != 0; }
    bool gen1a = false;          // backdoor 40/43
    bool gen4 = false;           // CF commands, password 00000000
    QStringList extraMagic;      // e.g. "uscuid"
    bool probesMagic = true;     // false: reader without magic probes
    int reads = 0;
    int writes = 0;      // raw frames, too
    int blockWrites = 0; // mfcwrite only
    // Writes of this block: failCode so often
    int failBlock = -1;
    int failTimes = 0;
    const char *failCode = "write_failed";
    bool failStores = false;     // stored all the same
    bool failStoresLast = false; // only at the last failure
    bool failDeafens = false;    // then the right key fails once
    int lostLogins = 0;          // so many right keys fail next
    int deafWrite = -1;          // sector: once in mfcwrite
    // The right key fails so often
    int deafSector = -1;
    bool deafKeyB = false;
    int deafTimes = 0;
    int sectorsLeft = -1; // mfcwrite: tag gone after so many sectors
    bool several = false; // another tag beside it
    bool chipGone = false;
    QString scanKeys;  // "keys" of the last scan
    int scanAuths = 0; // authentications of all scans

private:
    // Given key, then a small dictionary
    QJsonObject scan(QJsonObject reply, const QJsonObject &cmd)
    {
        const QJsonValue keysValue = cmd.value(QStringLiteral("keys"));
        const QString keys = keysValue.toString();
        if (!keysValue.isUndefined()
            && (!keysValue.isString() || keys.isEmpty() || keys.size() % 12 || keys.size() > 192))
            return error(reply, "invalid_argument", -1);
        scanKeys = keys;
        const QList<QByteArray> dictionary{mfc::transportKey(), QByteArray::fromHex("A0A1A2A3A4A5"),
                                           QByteArray::fromHex("D3F7D3F7D3F7")};
        QJsonArray sectors;
        for (int s = 1; s < mfc::sectorCount(blocks()); ++s) {
            QList<QByteArray> candidates;
            if ((s + 1) * 12 <= keys.size())
                candidates << QByteArray::fromHex(keys.mid(s * 12, 12).toLatin1());
            candidates << dictionary;
            QJsonObject entry{{QStringLiteral("s"), s}, {QStringLiteral("key"), QStringLiteral("-")},
                              {QStringLiteral("slot"), QStringLiteral("-")},
                              {QStringLiteral("read"), false}, {QStringLiteral("write"), false}};
            bool found = false;
            for (const QByteArray &k : candidates) {
                for (bool useB : {false, true}) {
                    ++scanAuths;
                    if (!auth(s, k, useB))
                        continue;
                    const int b = mfc::firstBlock(s);
                    entry = {{QStringLiteral("s"), s},
                             {QStringLiteral("key"), QString::fromLatin1(k.toHex().toUpper())},
                             {QStringLiteral("slot"), useB ? QStringLiteral("B") : QStringLiteral("A")},
                             {QStringLiteral("read"), dataAllowed(b, useB, false)},
                             {QStringLiteral("write"), dataAllowed(b, useB, true)}};
                    found = true;
                    break;
                }
                if (found)
                    break;
            }
            sectors.append(entry);
        }
        reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
        reply.insert(QStringLiteral("uid"), uid);
        reply.insert(QStringLiteral("type"), blocks() == 64 ? QStringLiteral("MIFARE_1K")
                                                            : QStringLiteral("MIFARE_4K"));
        reply.insert(QStringLiteral("sectors"), sectors);
        return reply;
    }

    // Backdoor writes ignore keys and access bits
    QJsonObject backdoor(QJsonObject reply, const QByteArray &frame)
    {
        QString answer;
        if (gen1a && frame == QByteArray(1, char(0x40))) {
            unlock = 1;
            answer = QStringLiteral("0A");
        } else if (gen1a && unlock >= 1 && frame == QByteArray(1, char(0x43))) {
            unlock = 2;
            answer = QStringLiteral("0A");
        } else if (unlock == 2 && frame == QByteArray::fromHex("3000")) {
            // CRC_A as 0000, the host ignores it
            answer = QString::fromLatin1(block(0).toHex().toUpper()) + QStringLiteral("0000");
        } else if (unlock == 2 && frame.size() == 2 && quint8(frame.at(0)) == 0xA0) {
            pending = quint8(frame.at(1));
            answer = QStringLiteral("0A");
        } else if (unlock == 2 && pending >= 0 && frame.size() == 16) {
            memory.replace(pending * 16, 16, frame);
            if (pending == 0)
                uid = QString::fromLatin1(frame.left(4).toHex().toUpper());
            pending = -1;
            answer = QStringLiteral("0A");
        } else if (gen4 && frame.size() == 23 && quint8(frame.at(0)) == 0xCF
                   && frame.mid(1, 4) == QByteArray(4, '\0') && quint8(frame.at(5)) == 0xCD) {
            memory.replace(quint8(frame.at(6)) * 16, 16, frame.mid(7, 16));
            if (frame.at(6) == 0)
                uid = QString::fromLatin1(frame.mid(7, 4).toHex().toUpper());
            answer = QStringLiteral("9000FD07");
        }
        ++writes;
        reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
        reply.insert(QStringLiteral("data"), answer);
        return reply;
    }

    int unlock = 0;
    int pending = -1;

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
    bool auth(int s, const QByteArray &key, bool useB)
    {
        if (key != (useB ? keyB(s) : keyA(s)))
            return false;
        if (lostLogins > 0 && lostLogins-- > 0)
            return false;
        return s != deafSector || useB != deafKeyB || deafTimes <= 0 || deafTimes-- <= 0;
    }
    // Readable key B: authenticates, then nothing works
    bool uselessKeyB(int s, bool useB) const { return useB && keyBReadable(s); }
    bool dataAllowed(int b, bool useB, bool write) const
    {
        const int s = mfc::sectorOf(b);
        const int offset = b - mfc::firstBlock(s);
        const quint8 c = conditions(s)[s < 32 ? offset : qMin(offset / 5, 2)];
        if (uselessKeyB(s, useB))
            return false;
        if (!write)
            return c == 7 ? false : (c == 3 || c == 5) ? useB : true;
        if (c == 0)
            return true;
        return (c == 3 || c == 4 || c == 6) && useB;
    }
    // Writable trailer parts, Table 7
    struct TrailerAccess
    {
        bool keyA = false;
        bool bits = false; // with GPB
        bool keyB = false;
    };
    TrailerAccess trailerAccess(int s, bool useB) const
    {
        if (uselessKeyB(s, useB))
            return {};
        switch (conditions(s)[3]) {
        case 0:
            return {!useB, false, !useB};
        case 1:
            return {!useB, !useB, !useB};
        case 3:
            return {useB, useB, useB};
        case 4:
            return {useB, false, useB};
        case 5:
            return {false, useB, false};
        default:
            return {};
        }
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

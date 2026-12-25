// Firmware 43 with ISO 15693 tags: JSON side of
// handleI15Inv() and handleI15Xfer(), real request code
#ifndef FAKEREADERV_H
#define FAKEREADERV_H

#include "fakenfcv.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

#include <cstring>

class FakeReaderV
{
public:
    explicit FakeReaderV(std::vector<std::shared_ptr<fake::TagV>> tags)
    {
        air.air.tags = std::move(tags);
        air.air.power(true);
    }

    // PN5180 with firmware 33
    static QByteArray identity()
    {
        return R"({"device":"OmniSpool-RP2040","fw":33,"proto":19,"mcu":"RP2040",)"
               R"("cmds":["ping","subscribe","scan","ntagread","ntagwrite","ntagprotect",)"
               R"("ntagunprotect","ntaglock","select","mfcread","mfcwrite","raw","field",)"
               R"("mfcwprobe","cfgget","cfgset","i15inv","i15xfer"],)"
               R"("readers":[{"chip":"PN5180","ver":"41","rf":["14a","15693"],"raw":["crc"],)"
               R"("bus":"spi"}],"maxline":300,"maxdata":300,"events":["progress"]})";
    }
    static QString printed(const uint8_t *uid)
    {
        QByteArray b;
        for (int i = 7; i >= 0; i--)
            b += char(uid[i]);
        return QString::fromLatin1(b.toHex().toUpper());
    }

    QJsonObject handle(const QJsonObject &cmd)
    {
        QJsonObject reply = answer(cmd);
        reply.insert(QStringLiteral("id"), cmd.value(QStringLiteral("id")));
        return reply;
    }

    fake::ReaderV air;
    int others = 0;
    bool fieldOff = false;

private:
    QJsonObject answer(const QJsonObject &cmd)
    {
        const QString name = cmd.value(QStringLiteral("cmd")).toString();
        // Commands switch the field on themselves
        if (name.startsWith(QStringLiteral("i15")) && fieldOff) {
            air.field(true);
            fieldOff = false;
        }
        if (name == QStringLiteral("i15inv"))
            return inventory();
        if (name == QStringLiteral("i15xfer"))
            return transfer(cmd);
        if (name == QStringLiteral("field")) { // as handleField()
            fieldOff = !cmd.value(QStringLiteral("on")).toBool();
            air.field(!fieldOff);
            return {{QStringLiteral("status"), QStringLiteral("ok")}};
        }
        ++others;
        return error("no_tag"); // ISO 14443-A commands
    }

    static QJsonObject error(const char *code, QJsonObject more = {})
    {
        more.insert(QStringLiteral("status"), QStringLiteral("error"));
        more.insert(QStringLiteral("code"), QLatin1StringView(code));
        more.insert(QStringLiteral("message"), QLatin1StringView(code));
        return more;
    }

    QJsonObject inventory()
    {
        OsrI15Tag tags[8];
        const uint8_t n = osrI15Inventory(air, tags, 8);
        if (!n)
            return error("no_tag");
        QJsonArray list;
        for (uint8_t i = 0; i < n; i++) {
            list.append(QJsonObject{{QStringLiteral("uid"), printed(tags[i].uid)},
                                    {QStringLiteral("dsfid"),
                                     QStringLiteral("%1").arg(tags[i].dsfid, 2, 16, QLatin1Char('0')).toUpper()}});
        }
        return {{QStringLiteral("status"), QStringLiteral("ok")}, {QStringLiteral("tags"), list}};
    }

    QJsonObject transfer(const QJsonObject &cmd)
    {
        const QByteArray tx = QByteArray::fromHex(cmd.value(QStringLiteral("data")).toString().toLatin1());
        const int flags = cmd.value(QStringLiteral("flags")).toInt();
        const bool readOnly = !tx.isEmpty() && osrI15ReadOnly(uint8_t(tx.at(0)));
        if (tx.isEmpty() || tx.size() > OSR_I15_MAX_DATA || (flags && (flags != 0x40 || !readOnly)))
            return error("invalid_argument");
        const QByteArray want = QByteArray::fromHex(cmd.value(QStringLiteral("uid")).toString().toLatin1());
        if (!readOnly && want.isEmpty())
            return error("missing_argument");
        if (!want.isEmpty() && want.size() != 8)
            return error("invalid_argument");
        uint8_t uid[8];
        for (int i = 0; i < want.size() && i < 8; i++)
            uid[i] = uint8_t(want.at(7 - i));
        // i15Wait()
        OsrI15Tag t;
        if (want.isEmpty() || !osrI15Present(air, uid)) {
            if (!osrI15Inventory(air, &t, 1))
                return error("no_tag");
            if (!want.isEmpty() && std::memcmp(t.uid, uid, 8) != 0)
                return error("tag_mismatch", {{QStringLiteral("uid"), printed(t.uid)}});
            std::memcpy(uid, t.uid, 8);
        }
        uint8_t rx[255], n = 0;
        OsrStatus st = OSR_ERROR;
        for (int i = 0; i < (readOnly ? 3 : 1) && st != OSR_OK; i++) {
            n = 255;
            st = osrI15Request(air, uid, reinterpret_cast<const uint8_t *>(tx.constData()),
                               uint8_t(tx.size()), flags != 0, rx, &n);
        }
        const QJsonObject tag{{QStringLiteral("uid"), printed(uid)}};
        if (st != OSR_OK)
            return error(!osrI15Present(air, uid) ? "tag_lost" : readOnly ? "read_failed" : "write_failed", tag);
        if (rx[0] & 1) {
            QJsonObject more = tag;
            if (n > 1)
                more.insert(QStringLiteral("tagcode"),
                            QStringLiteral("%1").arg(rx[1], 2, 16, QLatin1Char('0')).toUpper());
            return error("tag_error", more);
        }
        QJsonObject reply = tag;
        reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
        reply.insert(QStringLiteral("data"),
                     QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(rx + 1), n - 1).toHex().toUpper()));
        return reply;
    }
};

#endif // FAKEREADERV_H

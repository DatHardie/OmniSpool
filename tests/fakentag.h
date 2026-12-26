#ifndef FAKENTAG_H
#define FAKENTAG_H

#include "qtcore.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

// NTAG21x test double, NXP data sheet Rev. 3.2
class FakeNtag
{
public:
    explicit FakeNtag(const QString &tagType)
        : type(tagType)
    {
        const int user = type == QStringLiteral("NTAG213") ? 36 : type == QStringLiteral("NTAG215") ? 126 : 222;
        pages = user + 9; // 4 header, 5 lock/config
        cc = ntag::defaultCc(type);
        data = taganalysis::ntagDeliveryData(type, user * 4);
    }

    QJsonObject handle(const QJsonObject &cmd)
    {
        const QString name = cmd.value(QStringLiteral("cmd")).toString();
        QJsonObject reply{{QStringLiteral("id"), cmd.value(QStringLiteral("id"))}};
        // Commands that write need the uid
        if (!cmd.contains(QStringLiteral("uid")) && name.startsWith(QStringLiteral("ntag"))
            && name != QStringLiteral("ntagread"))
            return error(reply, "missing_argument");
        if (cmd.contains(QStringLiteral("uid"))
            && cmd.value(QStringLiteral("uid")).toString().compare(uid, Qt::CaseInsensitive) != 0) // hex digits
            return error(reply, "tag_mismatch");
        if (name == QStringLiteral("select")) {
            const char storage = type == QStringLiteral("NTAG213") ? 0x0F : type == QStringLiteral("NTAG215") ? 0x11 : 0x13;
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            reply.insert(QStringLiteral("uid"), uid);
            reply.insert(QStringLiteral("atqa"), QStringLiteral("0044"));
            reply.insert(QStringLiteral("sak"), QStringLiteral("00"));
            reply.insert(QStringLiteral("type"), QStringLiteral("ULTRALIGHT_NTAG"));
            reply.insert(QStringLiteral("getver"),
                         QString::fromLatin1((QByteArray::fromHex("000404020100") + storage
                                              + QByteArray(1, char(0x03))).toHex().toUpper()));
            reply.insert(QStringLiteral("magic"), QJsonArray());
            if (!sig.isUndefined())
                reply.insert(QStringLiteral("sig"), sig);
            return reply;
        }
        // PWD_AUTH before the command
        bool authed = false;
        if (cmd.contains(QStringLiteral("pwd"))) {
            if (QByteArray::fromHex(cmd.value(QStringLiteral("pwd")).toString().toLatin1()) != pwd)
                return error(reply, "auth_failed");
            authed = true;
        }
        const bool locked = lock.count('\0') != lock.size();
        if (name == QStringLiteral("ntagread")) {
            if ((access & 0x80) && auth0 < pages && !authed)
                return error(reply, "read_failed");
            // Page range, reply limit
            QByteArray out = data;
            if (cmd.contains(QStringLiteral("page"))) {
                const int first = cmd.value(QStringLiteral("page")).toInt();
                const int count = cmd.value(QStringLiteral("count")).toInt();
                if (first < 4 || count < 1 || (first - 4 + count) * 4 > data.size()
                    || (replyLimit > 0 && count * 4 > replyLimit))
                    return error(reply, "invalid_argument");
                out = data.mid((first - 4) * 4, count * 4);
                reply.insert(QStringLiteral("page"), first);
                ++rangedReads;
            } else if (replyLimit > 0 && data.size() > replyLimit) {
                return error(reply, "not_supported");
            }
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            reply.insert(QStringLiteral("uid"), uid);
            reply.insert(QStringLiteral("type"), QStringLiteral("ULTRALIGHT_NTAG"));
            reply.insert(QStringLiteral("model"), type);
            reply.insert(QStringLiteral("pages"), pages);
            reply.insert(QStringLiteral("cc"), hex(cc));
            reply.insert(QStringLiteral("lock"), hex(lock));
            reply.insert(QStringLiteral("auth0"), auth0);
            reply.insert(QStringLiteral("access"), access);
            reply.insert(QStringLiteral("data"), hex(out));
            return reply;
        }
        if (name == QStringLiteral("ntagwrite")) {
            ++writes;
            int page = cmd.value(QStringLiteral("page")).toInt();
            QByteArray in = QByteArray::fromHex(cmd.value(QStringLiteral("data")).toString().toLatin1());
            // Whole range of a split write (firmware 36)
            if (cmd.contains(QStringLiteral("end"))) {
                const int end = cmd.value(QStringLiteral("end")).toInt(-1);
                if (end < page + int(in.size()) / 4 - 1 || (end - 3) * 4 > data.size())
                    return error(reply, "invalid_argument");
            }
            QByteArray newCc;
            if (page == 3 && in.size() >= 4 && !locked) {
                newCc = in.left(4);
                in = in.mid(4);
                page = 4;
            }
            if (page < 4 || (page - 4) * 4 + in.size() > data.size())
                return error(reply, "invalid_argument");
            // Page 3 alone lies before page 4
            const int guarded = !newCc.isEmpty() && in.isEmpty() ? 3 : page;
            if (locked || (auth0 <= guarded && !authed))
                return error(reply, "write_failed");
            // CC bits are one-time programmable
            for (int i = 0; i < newCc.size(); ++i)
                cc[i] = char(cc.at(i) | newCc.at(i));
            data.replace((page - 4) * 4, in.size(), in);
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            reply.insert(QStringLiteral("bytes"),
                         int(QByteArray::fromHex(cmd.value(QStringLiteral("data")).toString().toLatin1()).size()));
            return reply;
        }
        if (name == QStringLiteral("ntagprotect")) {
            ++writes;
            if (access & 0x40)
                return error(reply, "locked");
            if (auth0 < pages && !authed)
                return error(reply, "write_failed");
            pwd = QByteArray::fromHex(cmd.value(QStringLiteral("newpwd")).toString().toLatin1());
            pack = QByteArray::fromHex(cmd.value(QStringLiteral("pack")).toString().toLatin1());
            access &= ~0x80;
            auth0 = cmd.value(QStringLiteral("auth0")).toInt();
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            return reply;
        }
        if (name == QStringLiteral("ntagunprotect")) {
            ++writes;
            if (access & 0x40)
                return error(reply, "locked");
            if (auth0 < pages && !authed)
                return error(reply, "auth_failed");
            auth0 = 0xFF;
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            return reply;
        }
        if (name == QStringLiteral("ntaglock")) {
            ++writes;
            if (auth0 < pages && !authed)
                return error(reply, "auth_failed");
            const int cfg1 = pages - 3;
            for (const int page : {3, pages - 5, cfg1, 2}) {
                if (page == cfg1 && (access & 0x40))
                    continue; // locked itself, left out
                if (page == lockStopsAt || (page == 3 && lock.startsWith("\xFF\xFF"))) {
                    reply.insert(QStringLiteral("page"), page);
                    return error(reply, "write_failed");
                }
                if (page == 3)
                    cc[3] = char(cc.at(3) | 0x0F);
                else if (page == cfg1)
                    access |= 0x40;
                else if (page == 2)
                    lock.replace(0, 2, "\xFF\xFF");
                else
                    lock.replace(2, 3, QByteArray::fromHex("FF0FBD"));
            }
            if (lockDeviates) {
                lock[2] = '\x7F';
                return error(reply, "verify_failed");
            }
            reply.insert(QStringLiteral("status"), QStringLiteral("ok"));
            return reply;
        }
        return error(reply, "unknown_command");
    }

    QString type;
    QString uid = QStringLiteral("04A1B2C3D4E5F6");
    int pages = 0;
    QByteArray cc;
    QByteArray lock = QByteArray(5, '\0');
    int auth0 = 0xFF;
    int access = 0;
    QByteArray pwd = QByteArray::fromHex("FFFFFFFF");
    QByteArray pack = QByteArray::fromHex("0000");
    QByteArray data;
    QJsonValue sig = QJsonValue::Undefined; // select: READ_SIG, undefined before firmware 36
    int writes = 0;
    int replyLimit = 0; // bytes per ntagread reply, 0 = none
    int rangedReads = 0;
    int lockStopsAt = -1; // ntaglock: page that takes no write
    bool lockDeviates = false; // ntaglock: reads back otherwise

private:
    static QString hex(const QByteArray &b) { return QString::fromLatin1(b.toHex().toUpper()); }
    static QJsonObject error(QJsonObject reply, const char *code)
    {
        reply.insert(QStringLiteral("status"), QStringLiteral("error"));
        reply.insert(QStringLiteral("code"), QLatin1StringView(code));
        reply.insert(QStringLiteral("message"), QLatin1StringView(code));
        return reply;
    }
};

#endif // FAKENTAG_H

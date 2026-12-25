#include "fakeclassic.h"
#include "fakentag.h"
#include "fakereaderv.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextStream>

#include <functional>

using namespace Qt::StringLiterals;

/*
 * Reader in the network with one simulated tag, for tst_release.py:
 * fake_reader ntag213|ntag215|classic|unprobed|slix2 FIRMWARE [FAIL [COUNT]]
 * COUNT write commands from FAIL on (from 1) end with write_failed,
 * NFC-V: WRITE SINGLE BLOCK, WRITE PASSWORD, PROTECT PAGE.
 * "fakestate" answers what the test wants to know.
 */
int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() < 3)
        return 2;
    // unprobed: a reader that finds no magic tags
    const bool unprobed = args.at(1) == "unprobed"_L1;
    const QString kind = unprobed ? u"classic"_s : args.at(1);
    const int failAt = args.value(3).toInt();
    const int failures = args.value(4, u"1"_s).toInt();
    FakeClassic classic(64);
    classic.block0Writable = true;
    classic.probesMagic = !unprobed;
    // As from the factory: block 0 matches the UID
    classic.memory.replace(0, 16, QByteArray::fromHex("3A1C6DAEE5080400") + QByteArray(8, '\0'));
    FakeNtag ntag(kind == "ntag215"_L1 ? u"NTAG215"_s : u"NTAG213"_s);
    ntag.sig = u""_s;
    const std::shared_ptr<fake::TagV> slix = fake::slix2();
    FakeReaderV nfcV({slix});
    std::function<QJsonObject(const QJsonObject &)> tag;
    if (kind == "classic"_L1)
        tag = [&](const QJsonObject &cmd) { return classic.handle(cmd); };
    else if (kind == "slix2"_L1)
        tag = [&](const QJsonObject &cmd) { return nfcV.handle(cmd); };
    else if (kind.startsWith("ntag"_L1))
        tag = [&](const QJsonObject &cmd) { return ntag.handle(cmd); };
    else
        return 2;
    QJsonObject identity = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    identity.insert(u"fw"_s, args.at(2).toInt());
    identity.insert(u"proto"_s, SP_PROTOCOL_VERSION);
    if (kind != "slix2"_L1) {
        identity.insert(u"readers"_s,
                        QJsonArray{QJsonObject{{u"chip"_s, u"MFRC522"_s}, {u"ver"_s, u"92"_s}, {u"rf"_s, QJsonArray{u"14a"_s}},
                                               {u"raw"_s, unprobed ? QJsonArray{u"crc"_s}
                                                                   : QJsonArray{u"crc"_s, u"bits"_s, u"nocrc"_s}},
                                               {u"bus"_s, u"spi"_s}}});
    }

    // No password, no lock: blank or NDEF
    const auto classicOpen = [&classic] {
        const QList<QByteArray> writable{QByteArray::fromHex("FF0780"), QByteArray::fromHex("787788"),
                                         QByteArray::fromHex("7F0788")};
        for (int s = 0; s < 16; ++s) {
            if (classic.keyB(s) != mfc::transportKey() || !writable.contains(classic.access(s)))
                return false;
        }
        return true;
    };
    int writes = 0;
    const auto answer = [&](const QJsonObject &cmd) {
        const QString name = cmd.value(u"cmd"_s).toString();
        const QString data = cmd.value(u"data"_s).toString();
        QJsonObject reply;
        if (name == "ping"_L1) {
            reply = identity;
            reply.insert(u"status"_s, u"ok"_s);
        } else if (name == "subscribe"_L1) {
            reply = {{u"status"_s, u"ok"_s}};
        } else if (name == "fakestate"_L1) {
            const bool open = kind == "slix2"_L1 ? !slix->conditions && slix->locked.empty()
                                                       && slix->passwords == fake::slix2()->passwords
                                                 : kind == "classic"_L1 ? classicOpen() : ntag.auth0 == 0xFF;
            reply = {{u"status"_s, u"ok"_s}, {u"writes"_s, writes}, {u"open"_s, open}};
        } else if ((name.startsWith("ntag"_L1) && name != "ntagread"_L1) || name == "mfcwrite"_L1
                   || (name == "i15xfer"_L1 && QStringList({u"21"_s, u"B4"_s, u"B6"_s}).contains(data.left(2)))) {
            if (++writes >= failAt && writes < failAt + failures && failAt > 0)
                reply = {{u"status"_s, u"error"_s}, {u"code"_s, u"write_failed"_s}, {u"message"_s, u"simulated"_s}};
            else
                reply = tag(cmd);
        } else {
            reply = tag(cmd);
        }
        reply.insert(u"id"_s, cmd.value(u"id"_s));
        return reply;
    };

    QTcpServer server;
    QObject::connect(&server, &QTcpServer::newConnection, &app, [&] {
        QTcpSocket *client = server.nextPendingConnection();
        const auto say = [client](const QJsonObject &message) {
            client->write(QJsonDocument(message).toJson(QJsonDocument::Compact) + "\r\n");
        };
        QObject::connect(client, &QTcpSocket::disconnected, client, &QObject::deleteLater);
        QObject::connect(client, &QTcpSocket::readyRead, client, [client, say, &answer] {
            while (client->canReadLine()) {
                const QByteArray line = client->readLine().trimmed();
                if (!line.isEmpty())
                    say(answer(QJsonDocument::fromJson(line).object()));
            }
        });
        QJsonObject ready = identity;
        ready.insert(u"status"_s, u"ready"_s);
        say(ready);
    });
    if (!server.listen(QHostAddress::LocalHost))
        return 1;
    QTextStream(stdout) << server.serverPort() << Qt::endl;
    return app.exec();
}

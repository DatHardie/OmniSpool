#ifndef NETWORKREADER_H
#define NETWORKREADER_H

#include "protocol.h"

#include <QHostAddress>
#include <QList>
#include <QString>

class QJsonObject;

// A reader in the network
struct NetworkReader
{
    QString name; // the same over USB, e.g. omnispool-1a2b3c
    QHostAddress address;
    quint16 port = SP_NET_PORT;
    QString mcu, board; // as the reader reports; empty: not told
    int firmware = 0, protocol = 0;
    bool isProtected = false;

    // Stands for a serial port: wifi:NAME or wifi:ADDRESS[:PORT]
    static bool isPort(const QString &port);
    static QString portOf(const QString &name);
    // For people: without wifi:
    static QString shownPort(const QString &port);
    // Name with its last address, if known; else an address
    static NetworkReader fromPort(const QString &port);

    // From "ready", ping and wifiget; empty name: none
    static NetworkReader fromMessage(const QJsonObject &message);
    static bool isName(const QString &name);

    // Finds readers behind a router, where no search gets
    static QList<NetworkReader> known();
    void remember() const;
};

#endif // NETWORKREADER_H

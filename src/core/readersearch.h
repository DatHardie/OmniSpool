#ifndef READERSEARCH_H
#define READERSEARCH_H

#include "networkreader.h"

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTimer>

class QTcpSocket;
class QUdpSocket;

// Looks for readers: DNS-SD in this network, else the last addresses
class ReaderSearch : public QObject
{
    Q_OBJECT

public:
    static constexpr int SearchMs = 4000;

    explicit ReaderSearch(QObject *parent = nullptr);

    void start(); // again: from the beginning
    void stop();  // no finished()
    bool isRunning() const { return m_timer.isActive(); }
    const QList<NetworkReader> &found() const { return m_found; }

    static QByteArray question();
    // sender: where an answer without an address came from
    static QList<NetworkReader> parse(const QByteArray &packet, const QHostAddress &sender);
    // Tests: only this one is asked
    static void setResponder(const QHostAddress &address, quint16 port);

signals:
    void changed(); // found(), also at the start
    void finished();

private:
    void tick();
    void ask();
    void read(QUdpSocket *socket);
    void askKnown();
    void add(const NetworkReader &reader);
    void end();

    QTimer m_timer;
    QElapsedTimer m_clock;
    int m_asked = 0;
    bool m_knownAsked = false;
    QList<QUdpSocket *> m_sockets;
    QList<QTcpSocket *> m_tries;
    QList<NetworkReader> m_found;
};

#endif // READERSEARCH_H

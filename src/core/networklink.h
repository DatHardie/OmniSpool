#ifndef NETWORKLINK_H
#define NETWORKLINK_H

#include "networkreader.h"

#include <OscAccess.h>

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>

#include <functional>
#include <memory>

class QJsonObject;
class QTcpSocket;
class ReaderSearch;
class SecretBackend;

// To a network reader: finds, connects, logs in
class NetworkLink : public QObject
{
    Q_OBJECT

public:
    explicit NetworkLink(QObject *parent = nullptr);
    ~NetworkLink() override;

    // Keeps access keys; none: until the program ends
    void setSecrets(std::unique_ptr<SecretBackend> secrets);

    // Exactly one signal follows, unless cancelled
    void open(const NetworkReader &reader);
    // After passwordNeeded: tries again
    void usePassword(const QString &password);
    void cancel();
    bool isOpening() const { return m_step != Step::Idle; }

    static QString passwordError(const QString &password);
    // New key for a reader; slow, not here
    void makeAccess(const QString &password, const std::function<void(const osc::access::Access &)> &done);
    // This program knows it from now on
    void keepAccess(const QString &name, const osc::access::Access &access);
    void forgetAccess(const QString &name);
    bool isSaving() const { return m_saving > 0; } // both take a moment

signals:
    // The receiver takes the socket; ready: first line
    void connected(QTcpSocket *socket, const QByteArray &ready);
    void failed(const QString &text);
    // Its connection is closed meanwhile
    void passwordNeeded(const QString &name, bool wrong);

private:
    enum class Step { Idle, Connect, Search, Key };

    void connectTo();
    void search();
    void onLine(const QByteArray &line);
    void onLoginNeeded(const QJsonObject &message);
    void login();
    void lost(const QString &reason);
    void fail(const QString &text);
    void askPassword(bool wrong);
    void dropSocket();
    std::function<void(bool, const QByteArray &, const QString &)> saved(); // counts it
    void deriveKey(const QString &password, const osc::access::Access &access,
                   const std::function<void(const osc::access::Access &)> &done);

    std::unique_ptr<SecretBackend> m_secrets;
    ReaderSearch *m_search;
    QPointer<QTcpSocket> m_socket;
    QTimer m_timer;
    Step m_step = Step::Idle;
    NetworkReader m_reader;
    bool m_searched = false;
    int m_run = 0; // drops late answers
    int m_saving = 0;
    osc::access::Access m_asked; // of the reader, without key
    QByteArray m_nonce;
    bool m_loggedIn = false; // a proof is on its way
    bool m_secretsRead = false;
    QHash<QString, osc::access::Access> m_keys; // by name
    QSet<QString> m_unsaved; // names; typed, not proven yet
};

#endif // NETWORKLINK_H

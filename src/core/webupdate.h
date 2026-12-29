#ifndef WEBUPDATE_H
#define WEBUPDATE_H

#include "databasetransfer.h"

#include <QByteArray>

#include <cstddef>
#include <map>
#include <memory>

class QNetworkAccessManager;
class QNetworkRequest;
class QTimer;
class WebFetch;

namespace osc {
class Inflate;
}

// Databases from the web, one after another
class WebUpdate : public DatabaseTransfer
{
    Q_OBJECT

public:
    using Loader = osc::database::Loader;

    struct Failure
    {
        QList<Kind> kinds;
        QString code;
        QString message;
    };

    explicit WebUpdate(QObject *parent = nullptr);
    ~WebUpdate() override;

    void start(const QList<Kind> &kinds);
    void cancel() override;
    const QList<Failure> &failures() const { return m_failures; }

protected:
    // Tests: this server instead of the real ones
    void setServer(const QString &baseUrl, int timeoutMs);
    int timeoutMs() const { return m_timeoutMs; }

    // Shown while this one loads
    virtual QString partName(Kind kind) const;
    // Empty: its files cannot be saved
    virtual std::unique_ptr<Loader> newLoader(Kind kind, QString *error) = 0;
    // One is there: a line for the log
    virtual QString ended(Kind kind, const Loader &loader) = 0;
    // Broken off, what is of use is saved
    virtual void brokenOff(Kind kind) { Q_UNUSED(kind) }

private:
    // Loaded before its turn
    struct Single
    {
        std::unique_ptr<WebFetch> fetch;
        QByteArray content;
        bool ended = false;
        QString code, message;
    };

    void next();
    void load(Kind kind);
    void step();
    void run(const Loader::Next &next);
    void fetch(const Loader::Next &next);
    void fetchSingles(const Loader::Next &next);
    QNetworkRequest request(const Loader::Next &next, QString *address = nullptr) const;
    bool take(const Loader::Next &next, const QByteArray &data);
    // The current one ended; code empty: ok
    void done(bool changed, const QString &code, const QString &message);
    void breakOff();

    QNetworkAccessManager *m_network;
    WebFetch *m_fetch;
    QTimer *m_work; // the loader's next step
    QList<Kind> m_waiting;
    QList<Failure> m_failures;
    bool m_several = false; // messages name the tag type
    Kind m_kind = Kind::OpenSpool;
    std::unique_ptr<Loader> m_loader;
    std::map<QString, Single> m_singles; // by address
    QString m_single;      // whose turn it is
    std::size_t m_got = 0; // of the file, as sent
    QByteArray m_packed;
    std::unique_ptr<osc::Inflate> m_gunzip;
    QString m_baseUrl;
    int m_timeoutMs = 30000;
};

#endif // WEBUPDATE_H

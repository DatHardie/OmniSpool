#ifndef DATABASEUPDATE_H
#define DATABASEUPDATE_H

#include "databasetransfer.h"

#include <QByteArray>
#include <QMap>

#include <cstddef>
#include <map>
#include <memory>

class QLockFile;
class QNetworkAccessManager;
class QNetworkRequest;
class QTimer;
class WebFetch;

namespace osc {
class Inflate;
}

// Newer files of the projects, one by one
class DatabaseUpdate : public DatabaseTransfer
{
    Q_OBJECT

public:
    struct Failure
    {
        QList<Kind> kinds;
        QString code;
        QString message;
    };

    explicit DatabaseUpdate(QObject *parent = nullptr);
    ~DatabaseUpdate() override;

    // false: another program is at it, see error
    bool start(const QList<Kind> &kinds, QString *error);
    // have: full dates of a display
    // Only what is newer than there
    bool start(const QMap<Kind, QString> &have, QString *error);
    void cancel() override;
    const QList<Failure> &failures() const { return m_failures; }

    // Tests: this server instead of the real ones
    void setServer(const QString &baseUrl, int timeoutMs);
    // The build: into this folder, these commits
    void setTarget(const QString &folder, const QMap<Kind, QString> &commits);

private:
    using Loader = osc::database::Loader;

    // Loaded before its turn
    struct Single
    {
        std::unique_ptr<WebFetch> fetch;
        QByteArray content;
        bool ended = false;
        QString code, message;
    };

    QString folder() const;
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
    // Listeners still read under the lock
    void finish();

    QNetworkAccessManager *m_network;
    WebFetch *m_fetch;
    QTimer *m_work; // the loader's next step
    std::unique_ptr<QLockFile> m_lock; // app or CLI, else they mix files
    QString m_target; // empty: the user's folder
    QMap<Kind, QString> m_commits;
    QMap<Kind, QString> m_have;
    QList<Kind> m_waiting;
    QList<Failure> m_failures;
    bool m_several = false; // messages name the tag type
    Kind m_kind = Kind::OpenSpool;
    std::unique_ptr<Loader> m_loader;
    std::map<QString, Single> m_singles; // by address
    QString m_single;      // whose turn it is
    std::size_t m_got = 0; // of the file, as sent
    std::unique_ptr<osc::Inflate> m_gunzip;
    QString m_baseUrl;
    int m_timeoutMs = 30000;
};

#endif // DATABASEUPDATE_H

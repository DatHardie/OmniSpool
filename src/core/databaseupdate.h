#ifndef DATABASEUPDATE_H
#define DATABASEUPDATE_H

#include "databasetransfer.h"

#include <QByteArray>

#include <cstddef>
#include <memory>

class Databases;
class QSaveFile;
class QTimer;
class WebFetch;

namespace osc {
class Inflate;
}

// Newer databases from the web, one after another
class DatabaseUpdate : public DatabaseTransfer
{
    Q_OBJECT

public:
    using Origin = osc::database::Origin;

    explicit DatabaseUpdate(Databases *databases, QObject *parent = nullptr);
    ~DatabaseUpdate() override;

    void start(const QList<Kind> &kinds);
    void cancel() override;
    // Tests: this server in place of the origin's
    void setSource(const QString &baseUrl, int timeoutMs, Origin origin = Origin::Branch);

private:
    using Loader = osc::database::Loader;

    void next();
    void load(Kind kind);
    void run(const Loader::Next &next);
    void fetch(const Loader::Next &next);
    bool take(const Loader::Next &next, const QByteArray &data);
    // The current one ended; code empty: ok
    void done(bool changed, const QString &code, const QString &message);
    void breakOff();

    Databases *m_databases;
    WebFetch *m_fetch;
    QTimer *m_work; // the loader's next step
    QList<Kind> m_waiting;
    bool m_several = false; // messages name the tag type
    Kind m_kind = Kind::OpenSpool;
    std::unique_ptr<Loader> m_loader;
    std::unique_ptr<QSaveFile> m_file;
    QString m_name; // of the TigerTag file
    QByteArray m_content;
    std::size_t m_got = 0; // of the file, as sent
    QByteArray m_packed;
    std::unique_ptr<osc::Inflate> m_gunzip;
    Origin m_origin = osc::database::BuiltOrigin;
    QString m_baseUrl;
    int m_timeoutMs = 30000;
};

#endif // DATABASEUPDATE_H

#ifndef DATABASEUPDATE_H
#define DATABASEUPDATE_H

#include "databasetransfer.h"

#include <QByteArray>

#include <memory>

class Databases;
class QSaveFile;
class WebFetch;

// Newer databases from the web, one after another
// TigerTag: TigerTagDb asks its own source
class DatabaseUpdate : public DatabaseTransfer
{
    Q_OBJECT

public:
    explicit DatabaseUpdate(Databases *databases, QObject *parent = nullptr);
    ~DatabaseUpdate() override;

    void start(const QList<Kind> &kinds);
    void cancel() override;
    void setSource(const QString &baseUrl, int timeoutMs); // tests

private:
    void next();
    void load(Kind kind);
    void run(const osc::database::Update::Next &next);
    // The current one ended; code empty: ok
    void done(bool changed, const QString &code, const QString &message);

    Databases *m_databases;
    WebFetch *m_fetch;
    QList<Kind> m_waiting;
    bool m_several = false; // messages name the tag type
    Kind m_kind = Kind::OpenSpool;
    std::unique_ptr<osc::database::Update> m_update;
    std::unique_ptr<QSaveFile> m_file;
    QByteArray m_packed;
    QString m_baseUrl;
    int m_timeoutMs = 30000;
};

#endif // DATABASEUPDATE_H

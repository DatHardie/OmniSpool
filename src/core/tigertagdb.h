#ifndef TIGERTAGDB_H
#define TIGERTAGDB_H

#include <OscTigerDb.h>
#include <OscTigerDbUpdate.h>

#include <QList>
#include <QObject>
#include <QPointer>
#include <QSaveFile>
#include <QString>
#include <QUrl>

#include <memory>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;

// TigerTag products: data/tigertag of the program, or
// the user's update of it if that is newer
class TigerTagDb : public QObject
{
    Q_OBJECT

public:
    explicit TigerTagDb(QObject *parent = nullptr);
    ~TigerTagDb() override;

    bool load();
    const osc::tigerdb::Tables &tables() const { return m_tables; }
    QString date() const; // yyyy-MM-dd
    int productCount() const;
    // In the order of the source; empty if not there
    QList<osc::tigerdb::Product> products(quint16 brand) const;
    std::optional<osc::tigerdb::Product> product(quint16 brand, quint32 id) const;
    std::optional<osc::tigerdb::Product> product(quint32 id) const; // of any brand

    // Loads what changed, result by updated()
    void update();
    void cancel();
    bool isUpdating() const { return m_update != nullptr; }
    void setSource(const QString &baseUrl, int timeoutMs); // tests

signals:
    void progress(qint64 done, qint64 total); // bytes
    // code: empty if ok, else a stable name
    void updated(bool ok, bool changed, const QString &code, const QString &message);

private:
    static QString shippedDir();
    static QString userDir();
    QString filePath(const QString &name) const;
    bool readTables(const QString &dir, osc::tigerdb::Tables *out) const;
    void run(const osc::tigerdb::Update::Next &next);
    void finish(bool ok, bool changed, const QString &code, const QString &message);

    osc::tigerdb::Tables m_tables;
    bool m_own = false; // tables from the user folder
    QNetworkAccessManager *m_network = nullptr;
    QPointer<QNetworkReply> m_reply;
    std::unique_ptr<osc::tigerdb::Update> m_update;
    std::unique_ptr<QSaveFile> m_file;
    qint64 m_done = 0;
    qint64 m_total = 0;
    QString m_baseUrl;
    int m_timeoutMs = 30000;
};

#endif // TIGERTAGDB_H

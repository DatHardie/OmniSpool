#ifndef SPOOLMANCLIENT_H
#define SPOOLMANCLIENT_H

#include "replylimit.h"

#include <OscSpoolman.h>

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>
#include <optional>

class QNetworkAccessManager;

// One spool from GET /api/v1/spool
struct SpoolmanSpool
{
    int id = 0;
    int filamentId = 0; // 0: not sent
    QString filament;
    QString vendor;
    QString material;
    QString colorHex;
    std::optional<double> remainingWeight;
    double fullWeight = 0; // g, 0: unknown
    bool archived = false;
    QStringList tags;
    QString firstColor; // RRGGBB, empty if unknown
    osc::spoolman::Spool core; // all of it
    QString productName() const { return QString::fromStdString(osc::spoolman::productName(core.vendor, core.material, core.filament)); }
};

// One filament from GET /api/v1/filament
struct SpoolmanFilament
{
    int id = 0;
    QString name;
    QString vendor;
    QString material;
    QString colorHex; // several: comma separated
    QStringList tags;
};

// Spoolman API v1: spools and native tag links
class SpoolmanClient : public QObject
{
    Q_OBJECT

public:
    using Holder = osc::spoolman::Holder; // of a 409 reply

    static constexpr int DefaultTimeoutMs = 10000;

    explicit SpoolmanClient(QObject *parent = nullptr);

    static QUrl serverUrl(const QString &text, QString *error = nullptr);
    static bool supportsTags(const QString &version);
    static QString minimumVersion();
    static QString normalizeUid(const QString &uid);

    bool setServer(const QString &text, QString *error = nullptr);
    QUrl server() const { return m_server; }
    void setUser(const QString &user);
    void setPassword(const QString &password);
    QString user() const { return m_user; }
    QString password() const { return m_password; }
    void setTimeout(int milliseconds);
    void setMaxReply(qint64 bytes) { m_maxReply = bytes; } // tests

    // One request of osc::spoolman; needs a valid server
    using Answered = std::function<void(const osc::spoolman::Response &response)>;
    void exchange(const osc::spoolman::Request &request, Answered answered);
    static osc::spoolman::Parser parser();
    static QList<SpoolmanSpool> fromCore(const std::vector<osc::spoolman::Spool> &spools);
    static QList<SpoolmanFilament> fromCore(const std::vector<osc::spoolman::Filament> &filaments);

private:
    QNetworkAccessManager *m_nam;
    QUrl m_server;
    QString m_user;
    QString m_password;
    int m_timeoutMs = DefaultTimeoutMs;
    qint64 m_maxReply = MaxReplyBytes;
};

#endif // SPOOLMANCLIENT_H

#ifndef SPOOLMANCLIENT_H
#define SPOOLMANCLIENT_H

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

#include <functional>
#include <optional>

class QNetworkAccessManager;
class QNetworkReply;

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
    bool archived = false;
    QStringList tags;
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
    enum class Error { None, Input, Network, Timeout, Http, BadReply, TooOld, Conflict };

    // Current owner of a tag UID (409 reply)
    struct Holder
    {
        int spoolId = 0;
        int filamentId = 0;
        bool isValid() const { return spoolId > 0 || filamentId > 0; }
    };

    struct Result
    {
        Error error = Error::None;
        int httpStatus = 0;
        QString message;
        Holder holder;
        bool ok() const { return error == Error::None; }
    };

    using Done = std::function<void(const Result &result)>;
    using InfoDone = std::function<void(const Result &result, const QString &version)>;
    using SpoolsDone =
        std::function<void(const Result &result, const QList<SpoolmanSpool> &spools)>;
    using FilamentsDone =
        std::function<void(const Result &result, const QList<SpoolmanFilament> &filaments)>;

    static constexpr int DefaultTimeoutMs = 10000;
    // Native tags exist since Spoolman 0.27.0
    static constexpr int MinMajor = 0;
    static constexpr int MinMinor = 27;
    static constexpr int MinPatch = 0;

    explicit SpoolmanClient(QObject *parent = nullptr);

    static QUrl serverUrl(const QString &text, QString *error = nullptr);
    static bool versionAtLeast(const QString &version, int major, int minor, int patch);
    static bool supportsTags(const QString &version);
    static QString minimumVersion();
    static QString normalizeUid(const QString &uid);
    static QList<SpoolmanSpool> parseSpools(const QByteArray &json, bool *ok);
    static QList<SpoolmanFilament> parseFilaments(const QByteArray &json, bool *ok);

    bool setServer(const QString &text, QString *error = nullptr);
    QUrl server() const { return m_server; }
    void setUser(const QString &user);
    void setPassword(const QString &password);
    void setTimeout(int milliseconds);

    void checkServer(InfoDone done);
    void fetchSpools(bool withArchived, SpoolsDone done);
    void findSpoolsByTag(const QString &uid, SpoolsDone done);
    void findFilamentsByTag(const QString &uid, FilamentsDone done);
    void linkTag(int spoolId, const QString &uid, const QString &format, Done done);
    void moveTag(const Holder &from, int spoolId, const QString &uid, const QString &format,
                 Done done);
    void unlinkTags(int spoolId, const QStringList &uids, Done done);

signals:
    void logMessage(const QString &text);

private:
    using Handler = std::function<void(const Result &result, const QByteArray &body)>;

    static Result failure(Error error, const QString &message, int httpStatus = 0);
    void send(const QByteArray &verb, const QString &path, const QUrlQuery &query,
              const QByteArray &body, Handler handler);
    Result resultOf(QNetworkReply *reply, const QByteArray &body) const;
    void requireTags(std::function<void()> next, Done fail);
    void postTag(int spoolId, const QString &uid, const QString &format, Done done);
    void deleteTag(const Holder &holder, const QString &uid, Done done);
    void unlinkNext(int spoolId, QStringList uids, Done done);

    QNetworkAccessManager *m_nam;
    QUrl m_server;
    QString m_user;
    QString m_password;
    int m_timeoutMs = DefaultTimeoutMs;
};

#endif // SPOOLMANCLIENT_H

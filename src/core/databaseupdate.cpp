#include "databaseupdate.h"

#include "corebridge.h"
#include "datafiles.h"
#include "webfetch.h"

#include <OscInflate.h>
#include <OscOriginalsUpdate.h>

#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QNetworkAccessManager>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QTimer>

#include <utility>

using namespace Qt::StringLiterals;
namespace database = osc::database;
namespace originals = osc::originals;

namespace {

constexpr std::size_t Ahead = 15; // single files, besides the current one

database::Loader::Store newStore(const QString &folder)
{
    const auto file = std::make_shared<std::unique_ptr<QFileDevice>>();
    database::Loader::Store store;
    store.read = [folder](const std::string &name, std::size_t at, std::size_t size, osc::Bytes *out) {
        return datafiles::readPart(folder, name, at, size, out);
    };
    store.begin = [file, folder](const std::string &name) {
        *file = std::make_unique<QSaveFile>(datafiles::path(folder, name));
        return !folder.isEmpty() && QDir().mkpath(folder) && (*file)->open(QIODevice::WriteOnly);
    };
    store.extend = [file, folder](const std::string &name, std::size_t at) {
        *file = std::make_unique<QFile>(datafiles::path(folder, name));
        // Behind it: rest of a crash
        return (*file)->open(QIODevice::ReadWrite) && (*file)->size() >= qint64(at) && (*file)->resize(qint64(at))
               && (*file)->seek(qint64(at));
    };
    store.write = [file](std::string_view data) {
        return (*file)->write(data.data(), qint64(data.size())) == qint64(data.size());
    };
    store.commit = [file] {
        const std::unique_ptr<QFileDevice> written = std::move(*file);
        auto *whole = qobject_cast<QSaveFile *>(written.get());
        return whole ? whole->commit() : written->flush();
    };
    return store;
}

osc::Bytes newId()
{
    osc::Bytes id(originals::DataHead::IdSize, '\0');
    for (char &c : id)
        c = char(QRandomGenerator::system()->bounded(256));
    return id;
}

} // namespace

DatabaseUpdate::DatabaseUpdate(QObject *parent)
    : DatabaseTransfer(parent)
    , m_network(new QNetworkAccessManager(this))
    , m_fetch(new WebFetch(m_network, this))
    , m_work(new QTimer(this))
{
    m_work->setSingleShot(true);
    connect(m_work, &QTimer::timeout, this, &DatabaseUpdate::step);
}

DatabaseUpdate::~DatabaseUpdate()
{
    if (m_loader)
        m_loader->keep();
}

void DatabaseUpdate::setServer(const QString &baseUrl, int timeoutMs)
{
    m_baseUrl = baseUrl;
    m_timeoutMs = timeoutMs;
}

void DatabaseUpdate::setTarget(const QString &folder, const QMap<Kind, QString> &commits)
{
    m_target = folder;
    m_commits = commits;
}

QString DatabaseUpdate::folder() const
{
    return m_target.isEmpty() ? datafiles::userFolder() : m_target;
}

bool DatabaseUpdate::start(const QList<Kind> &kinds, QString *error)
{
    QMap<Kind, QString> have;
    for (const Kind kind : kinds)
        have.insert(kind, {});
    return start(have, error);
}

bool DatabaseUpdate::start(const QMap<Kind, QString> &have, QString *error)
{
    if (isRunning())
        return true;
    auto lock = std::make_unique<QLockFile>(datafiles::path(folder(), "originals/lock"));
    lock->setStaleLockTime(0); // may take longer than 30 s
    QDir().mkpath(folder());
    if (!lock->tryLock() && lock->error() == QLockFile::LockFailedError) {
        *error = tr("Another OmniSpool program is loading or sending databases. Try again later.");
        return false;
    }
    if (m_baseUrl.isEmpty())
        m_baseUrl = qEnvironmentVariable("OMNISPOOL_PROJECTS_URL"); // tests
    m_lock = std::move(lock);
    m_have = have;
    m_waiting = have.keys();
    m_failures.clear();
    m_several = have.size() > 1;
    begin();
    next();
    return true;
}

void DatabaseUpdate::cancel()
{
    if (!isRunning())
        return;
    breakOff();
    failCancelled();
    finish();
}

void DatabaseUpdate::next()
{
    if (!isRunning())
        return; // ended by who heard of it
    if (m_waiting.isEmpty())
        finish();
    else
        load(m_waiting.takeFirst());
}

void DatabaseUpdate::finish()
{
    end();
    m_lock.reset();
}

void DatabaseUpdate::load(Kind kind)
{
    m_kind = kind;
    //: %1 = tag type
    beginPart(tr("Loading %1").arg(QLatin1StringView(database::title(kind))));
    if (!isRunning())
        return;
    if (m_target.isEmpty() && !datafiles::takeShipped(kind))
        return done(false, u"save_failed"_s, QCoreApplication::translate("Database", "The data could not be saved."));
    m_loader = database::makeOriginalsLoader(kind, newStore(folder()), std::make_unique<osc::Inflate>(),
                                             corebridge::toStd(m_have.value(kind)), newId(),
                                             corebridge::toStd(m_commits.value(kind)));
    run(m_loader->start());
}

void DatabaseUpdate::run(const Loader::Next &next)
{
    using What = Loader::Next::Kind;
    if (next.total > 0)
        setProgress(qint64(next.done), qint64(next.total));
    if (!m_loader)
        return; // ended by who heard of it
    switch (next.kind) {
    case What::Fetch:
        return next.asSent ? fetchSingles(next) : fetch(next);
    case What::Work:
        return m_work->start(); // cancel() comes in between
    case What::Failed:
        return done(false, corebridge::fromStd(next.code), corebridge::toQString(next.message));
    case What::Finished:
        break;
    }
    const bool changed = m_loader->changed();
    //: %1 = tag type, %2 = date
    const QString text = changed ? tr("%1 data updated, as of %2.") : tr("The %1 data is up to date, as of %2.");
    done(changed, {}, text.arg(QLatin1StringView(database::title(m_kind)), corebridge::fromStd(m_loader->date()).left(10)));
}

QNetworkRequest DatabaseUpdate::request(const Loader::Next &next, QString *address) const
{
    QString url = corebridge::fromStd(next.url);
    if (!m_baseUrl.isEmpty()) {
        for (const char *source : {originals::ArchivesUrl, originals::GitUrl, originals::FilesUrl})
            url.replace(QLatin1StringView(source), m_baseUrl);
    }
    if (address)
        *address = url;
    QNetworkRequest request{QUrl(url)};
    if (!next.body.empty()) {
        for (const auto &header : database::GitHeaders)
            request.setRawHeader(header[0], header[1]);
    }
    if (next.asSent) // else Qt unpacks it
        request.setRawHeader("Accept-Encoding", "gzip");
    return request;
}

void DatabaseUpdate::fetch(const Loader::Next &next)
{
    m_got = 0;
    m_gunzip = std::make_unique<osc::Inflate>([this](const char *data, std::size_t size) { return m_loader->data(data, size); });
    m_fetch->start(request(next), QByteArray::fromStdString(next.body), m_timeoutMs,
                   [this, next](const QByteArray &data) { return take(next, data); },
                   [this](const QString &code, const QString &message) {
                       if (!m_loader)
                           return;
                       if (!code.isEmpty())
                           return done(false, code, message);
                       run(m_loader->fetched());
                   });
}

// This one, and some more meanwhile
void DatabaseUpdate::fetchSingles(const Loader::Next &next)
{
    std::vector<Loader::Next> files = m_loader->ahead(Ahead);
    files.insert(files.begin(), next);
    m_single.clear();
    for (const Loader::Next &file : files) {
        QString address;
        const QNetworkRequest from = request(file, &address);
        if (m_single.isEmpty())
            m_single = address;
        if (m_singles.count(address))
            continue;
        Single &single = m_singles[address];
        single.fetch = std::make_unique<WebFetch>(m_network);
        single.fetch->start(from, {}, m_timeoutMs,
                            [&single](const QByteArray &data) {
                                single.content += data;
                                return std::size_t(single.content.size()) <= database::MaxFile;
                            },
                            [this, &single, address](const QString &code, const QString &message) {
                                single.ended = true;
                                single.code = code;
                                single.message = message;
                                if (address == m_single)
                                    m_work->start();
                            });
    }
    if (m_singles.at(m_single).ended)
        m_work->start();
}

void DatabaseUpdate::step()
{
    if (const auto it = m_singles.find(std::exchange(m_single, {})); it != m_singles.end()) {
        const Single file = std::move(it->second);
        m_singles.erase(it);
        if (!file.code.isEmpty())
            return done(false, file.code, file.message);
        m_loader->data(file.content.constData(), std::size_t(file.content.size()));
    }
    run(m_loader->fetched());
}

// false: enough
bool DatabaseUpdate::take(const Loader::Next &next, const QByteArray &data)
{
    const auto size = std::size_t(data.size());
    m_got += size;
    if (next.total > 0)
        setProgress(qint64(next.doneAt(m_got)), qint64(next.total));
    if (!m_loader)
        return false;
    return next.packed == Loader::Next::Packed::Gzip ? m_gunzip->feed(data.constData(), size)
                                                     : m_loader->data(data.constData(), size);
}

void DatabaseUpdate::done(bool changed, const QString &code, const QString &message)
{
    if (code.isEmpty()) {
        m_loader.reset();
        m_singles.clear();
        if (changed) {
            m_result.changed << m_kind;
            emit loaded(m_kind);
        }
        emit logMessage(message);
        return next();
    }
    breakOff();
    Failure failure{{m_kind}, code, m_several ? QLatin1StringView(database::title(m_kind)) + u": "_s + message : message};
    fail(failure.code, failure.message);
    // No connection: the others would fail, too
    if (code == "network"_L1 || code == "timeout"_L1)
        failure.kinds << std::exchange(m_waiting, {});
    m_failures << failure;
    next();
}

// The old files stay, with the new ones
void DatabaseUpdate::breakOff()
{
    m_fetch->cancel();
    m_singles.clear();
    m_single.clear();
    m_work->stop();
    if (m_loader)
        m_loader->keep();
    m_loader.reset();
}

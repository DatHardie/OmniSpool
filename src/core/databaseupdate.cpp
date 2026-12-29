#include "databaseupdate.h"

#include "corebridge.h"
#include "databases.h"
#include "tigertagdb.h"
#include "webfetch.h"

#include <OscInflate.h>

#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QSaveFile>
#include <QTimer>
#include <QtEndian>

#include <utility>

using namespace Qt::StringLiterals;
namespace database = osc::database;
using Packed = database::Loader::Next::Packed;

namespace {

// zlib stream; empty: damaged
QByteArray unpacked(const QByteArray &packed)
{
    // Qt wants the size first, as a hint
    QByteArray data(4, '\0');
    qToBigEndian(quint32(packed.size()) * 4, data.data());
    return packed.isEmpty() ? QByteArray() : qUncompress(data + packed);
}

} // namespace

DatabaseUpdate::DatabaseUpdate(Databases *databases, QObject *parent)
    : DatabaseTransfer(parent)
    , m_databases(databases)
    , m_fetch(new WebFetch(this))
    , m_work(new QTimer(this))
{
    m_work->setSingleShot(true);
    connect(m_work, &QTimer::timeout, this, [this] { run(m_loader->fetched()); });
    // Tests: never the real sources
    if (const QString branch = qEnvironmentVariable("OMNISPOOL_DATA_URL"); !branch.isEmpty())
        setSource(branch, m_timeoutMs, Origin::Branch);
    else if (const QString projects = qEnvironmentVariable("OMNISPOOL_PROJECTS_URL"); !projects.isEmpty())
        setSource(projects, m_timeoutMs, Origin::Projects);
}

DatabaseUpdate::~DatabaseUpdate()
{
    if (m_loader)
        m_loader->keep();
}

void DatabaseUpdate::setSource(const QString &baseUrl, int timeoutMs, Origin origin)
{
    m_baseUrl = baseUrl;
    m_timeoutMs = timeoutMs;
    m_origin = origin;
}

void DatabaseUpdate::start(const QList<Kind> &kinds)
{
    if (isRunning())
        return;
    m_waiting = kinds;
    m_several = kinds.size() > 1;
    begin();
    next();
}

void DatabaseUpdate::cancel()
{
    if (!isRunning())
        return;
    breakOff();
    failCancelled();
    end();
}

void DatabaseUpdate::next()
{
    if (m_waiting.isEmpty())
        end();
    else
        load(m_waiting.takeFirst());
}

void DatabaseUpdate::load(Kind kind)
{
    m_kind = kind;
    beginPart(QLatin1StringView(database::title(kind)));
    const QPointer<TigerTagDb> tiger = m_databases->tigerTag();
    Loader::Store store;
    store.exists = [tiger](const std::string &name) { return QFile::exists(tiger->filePath(corebridge::fromStd(name))); };
    store.begin = [this, kind](const std::string &name) {
        m_name = corebridge::fromStd(name);
        m_content.clear();
        const QString path = kind == Kind::TigerTag ? TigerTagDb::updatePath(m_name) : datafiles::updatePath(kind);
        m_file = std::make_unique<QSaveFile>(path);
        return !path.isEmpty() && QDir().mkpath(QFileInfo(path).absolutePath()) && m_file->open(QIODevice::WriteOnly);
    };
    store.write = [this, kind](std::string_view data) {
        if (kind == Kind::TigerTag)
            m_content.append(data.data(), qsizetype(data.size()));
        return m_file->write(data.data(), qint64(data.size())) == qint64(data.size());
    };
    store.commit = [this, kind, tiger] {
        bool same = false;
        if (kind == Kind::TigerTag && tiger) { // gone as the program ends
            // The package brings all brands, most unchanged
            QFile old(tiger->filePath(m_name));
            same = old.open(QIODevice::ReadOnly) && old.readAll() == m_content;
        }
        const bool ok = same || m_file->commit();
        m_file.reset();
        return ok;
    };
    m_loader = database::makeLoader(kind, corebridge::parseJsonObject, std::move(store),
                                    corebridge::toStd(m_databases->file(kind).date), tiger->tables(), m_origin);
    if (kind == Kind::TigerTag && !tiger->beginUpdate())
        return done(false, u"save_failed"_s, QCoreApplication::translate("TigerDb", "The TigerTag data could not be saved."));
    run(m_loader->start());
}

void DatabaseUpdate::run(const Loader::Next &next)
{
    using What = Loader::Next::Kind;
    if (next.total > 0)
        setProgress(qint64(next.done), qint64(next.total), qint64(next.work));
    switch (next.kind) {
    case What::Fetch:
        return fetch(next);
    case What::Work:
        return m_work->start(); // cancel() comes in between
    case What::Failed:
        return done(false, corebridge::fromStd(next.code), corebridge::toQString(next.message));
    case What::Finished:
        break;
    }
    const bool changed = m_loader->changed();
    if (changed)
        m_databases->load(m_kind);
    if (m_kind == Kind::TigerTag)
        return done(changed, {}, m_databases->tigerTag()->updateMessage(changed));
    //: %1 = tag type, %2 = date
    done(changed, {}, (changed ? tr("%1 data updated, as of %2.") : tr("The %1 data is up to date, as of %2."))
                          .arg(QLatin1StringView(database::title(m_kind)), corebridge::fromStd(m_loader->date()).left(10)));
}

void DatabaseUpdate::fetch(const Loader::Next &next)
{
    QString url = corebridge::fromStd(next.url);
    if (!m_baseUrl.isEmpty()) {
        for (const char *source : {database::SourceUrl, database::ProjectsUrl, osc::tigerdb::SourceUrl})
            url.replace(QLatin1StringView(source), m_baseUrl);
    }
    m_got = 0;
    m_packed.clear();
    m_gunzip = std::make_unique<osc::Inflate>([this](const char *data, std::size_t size) { return m_loader->data(data, size); });
    m_fetch->start(QUrl(url), m_timeoutMs, [this, next](const QByteArray &data) { return take(next, data); },
                   [this, next](const QString &code, const QString &message) {
                       if (!code.isEmpty())
                           return done(false, code, message);
                       if (next.packed == Packed::Zlib) {
                           const QByteArray data = unpacked(std::exchange(m_packed, {}));
                           m_loader->data(data.constData(), std::size_t(data.size()));
                       }
                       run(m_loader->fetched());
                   });
}

// false: enough
bool DatabaseUpdate::take(const Loader::Next &next, const QByteArray &data)
{
    const auto size = std::size_t(data.size());
    m_got += size;
    if (next.total > 0)
        setProgress(qint64(next.doneAt(m_got)), qint64(next.total), qint64(next.work));
    if (next.packed == Packed::Gzip)
        return m_gunzip->feed(data.constData(), size);
    if (next.packed == Packed::None)
        return m_loader->data(data.constData(), size);
    // Unpacked at its end, so nothing comes halfway
    if (m_got > next.bytes) {
        m_packed.clear(); // not what was promised
        return false;
    }
    m_packed += data;
    return true;
}

void DatabaseUpdate::done(bool changed, const QString &code, const QString &message)
{
    if (code.isEmpty()) {
        m_loader.reset();
        if (changed)
            m_result.changed << m_kind;
        emit logMessage(message);
        return next();
    }
    breakOff();
    fail(code, m_several ? QLatin1StringView(database::title(m_kind)) + u": "_s + message : message);
    // No connection: the others would fail, too
    if (code == "network"_L1 || code == "timeout"_L1)
        m_waiting.clear();
    next();
}

// The old data stays, with new TigerTag brands
void DatabaseUpdate::breakOff()
{
    m_fetch->cancel();
    m_work->stop();
    m_loader->keep();
    m_loader.reset();
    m_file.reset(); // drops the new file
    if (m_kind == Kind::TigerTag)
        m_databases->load(m_kind);
}

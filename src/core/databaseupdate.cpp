#include "databaseupdate.h"

#include "corebridge.h"
#include "databases.h"
#include "tigertagdb.h"
#include "webfetch.h"

#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QtEndian>

using namespace Qt::StringLiterals;
namespace database = osc::database;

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
{
    connect(databases->tigerTag(), &TigerTagDb::progress, this, [this](qint64 done, qint64 total) {
        if (isRunning() && m_kind == Kind::TigerTag)
            setProgress(done, total);
    });
    connect(databases->tigerTag(), &TigerTagDb::updated, this,
            [this](bool, bool changed, const QString &code, const QString &message) {
                if (isRunning() && m_kind == Kind::TigerTag)
                    done(changed, code, message);
            });
}

DatabaseUpdate::~DatabaseUpdate() = default;

void DatabaseUpdate::setSource(const QString &baseUrl, int timeoutMs)
{
    m_baseUrl = baseUrl;
    m_timeoutMs = timeoutMs;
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
    if (m_kind == Kind::TigerTag)
        m_databases->tigerTag()->cancel();
    m_fetch->cancel();
    m_update.reset();
    m_file.reset(); // drops the new file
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
    if (kind == Kind::TigerTag) {
        m_databases->tigerTag()->update();
        return;
    }
    const QString path = datafiles::updatePath(kind);
    database::Update::Store store;
    store.begin = [this, path](const std::string &) {
        m_file = std::make_unique<QSaveFile>(path);
        return !path.isEmpty() && QDir().mkpath(QFileInfo(path).absolutePath()) && m_file->open(QIODevice::WriteOnly);
    };
    store.write = [this](std::string_view data) {
        return m_file->write(data.data(), qint64(data.size())) == qint64(data.size());
    };
    store.commit = [this] { return m_file->commit(); };
    m_update = std::make_unique<database::Update>(kind, corebridge::parseJsonObject, std::move(store),
                                                  corebridge::toStd(m_databases->file(kind).date));
    run(m_update->start());
}

void DatabaseUpdate::run(const database::Update::Next &next)
{
    using What = database::Update::Next::Kind;
    if (next.kind == What::Failed)
        return done(false, corebridge::fromStd(next.code), corebridge::toQString(next.message));
    if (next.kind == What::Finished) {
        const bool changed = m_update->changed();
        m_file.reset();
        if (changed)
            m_databases->load(m_kind);
        const QString title = QLatin1StringView(database::title(m_kind));
        //: %1 = tag type, %2 = date
        return done(changed, {}, (changed ? tr("%1 data updated, as of %2.") : tr("The %1 data is up to date, as of %2."))
                                     .arg(title, corebridge::fromStd(m_update->date()).left(10)));
    }
    QString url = corebridge::fromStd(next.url);
    const QString other = m_baseUrl.isEmpty() ? qEnvironmentVariable("OMNISPOOL_DATA_URL") : m_baseUrl; // tests
    if (!other.isEmpty())
        url.replace(QLatin1StringView(database::SourceUrl), other);
    const bool packed = next.packed;
    const auto total = qint64(next.total);
    m_packed.clear();
    if (packed)
        setProgress(0, total);
    m_fetch->start(QUrl(url), m_timeoutMs,
                   [this, packed, total](const QByteArray &data) {
                       if (!packed)
                           return m_update->data(data.constData(), size_t(data.size()));
                       m_packed += data;
                       if (m_packed.size() > total) {
                           m_packed.clear(); // not what was promised
                           return false;
                       }
                       setProgress(m_packed.size(), total);
                       return true;
                   },
                   [this, packed](const QString &code, const QString &message) {
                       if (!code.isEmpty())
                           return done(false, code, message);
                       if (packed) {
                           const QByteArray data = unpacked(m_packed);
                           m_update->data(data.constData(), size_t(data.size()));
                       }
                       run(m_update->fetched());
                   });
}

void DatabaseUpdate::done(bool changed, const QString &code, const QString &message)
{
    m_update.reset();
    m_file.reset();
    m_packed.clear();
    if (code.isEmpty()) {
        if (changed)
            m_result.changed << m_kind;
        emit logMessage(message);
        return next();
    }
    fail(code, m_several ? QLatin1StringView(database::title(m_kind)) + u": "_s + message : message);
    // No connection: the others would fail, too
    if (code == "network"_L1 || code == "timeout"_L1)
        m_waiting.clear();
    next();
}

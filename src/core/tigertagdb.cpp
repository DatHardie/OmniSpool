#include "tigertagdb.h"
#include "corebridge.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>

using namespace Qt::StringLiterals;
namespace db = osc::tigerdb;

static constexpr qint64 MaxErrorPage = 1024 * 1024;

TigerTagDb::TigerTagDb(QObject *parent)
    : QObject(parent)
{
}

TigerTagDb::~TigerTagDb()
{
    cancel();
}

QString TigerTagDb::shippedDir()
{
    const QString overridden = qEnvironmentVariable("OMNISPOOL_TIGERTAG_DATA"); // tests
    if (!overridden.isEmpty())
        return overridden;
    const QString dir = QCoreApplication::applicationDirPath() + u"/data/tigertag"_s;
    return QFile::exists(dir) ? dir : u"data/tigertag"_s; // started from the source folder
}

QString TigerTagDb::userDir()
{
    // Tests keep the user's data untouched
    const QString overridden = qEnvironmentVariable("OMNISPOOL_TIGERTAG_DIR");
    if (!overridden.isEmpty())
        return overridden;
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return base.isEmpty() ? QString() : base + u"/tigertag"_s;
}

bool TigerTagDb::readTables(const QString &dir, db::Tables *out) const
{
    QFile file(dir + u'/' + QLatin1StringView(db::IndexName));
    return !dir.isEmpty() && file.open(QIODevice::ReadOnly) && db::parseTables(file.readAll().toStdString(), out);
}

bool TigerTagDb::load()
{
    db::Tables shipped, own;
    const bool hasShipped = readTables(shippedDir(), &shipped);
    m_own = readTables(userDir(), &own) && (!hasShipped || own.date >= shipped.date);
    m_tables = m_own ? own : shipped;
    return m_own || hasShipped;
}

// Unchanged brands stay in the program's folder
QString TigerTagDb::filePath(const QString &name) const
{
    const QString own = userDir() + u'/' + name;
    return m_own && QFile::exists(own) ? own : shippedDir() + u'/' + name;
}

QString TigerTagDb::date() const
{
    return QString::fromStdString(m_tables.date).left(10);
}

int TigerTagDb::productCount() const
{
    int count = 0;
    for (const db::BrandFile &f : m_tables.files)
        count += f.products;
    return count;
}

QList<db::Product> TigerTagDb::products(quint16 brand) const
{
    QList<db::Product> out;
    QFile file(filePath(QString::fromStdString(db::fileName(brand))));
    if (!m_tables.file(brand) || !file.open(QIODevice::ReadOnly))
        return out;
    while (!file.atEnd()) {
        QByteArray line = file.readLine();
        if (line.endsWith('\n'))
            line.chop(1);
        db::Product p;
        if (db::parseProduct(std::string_view(line.constData(), size_t(line.size())), &p)) {
            p.data.brand = brand;
            out.append(p);
        }
    }
    return out;
}

std::optional<db::Product> TigerTagDb::product(quint16 brand, quint32 id) const
{
    const QList<db::Product> all = products(brand);
    for (const db::Product &p : all) {
        if (p.id == id)
            return p;
    }
    return std::nullopt;
}

std::optional<db::Product> TigerTagDb::product(quint32 id) const
{
    for (const db::BrandFile &f : m_tables.files) {
        if (auto p = product(f.brand, id))
            return p;
    }
    return std::nullopt;
}

void TigerTagDb::setSource(const QString &baseUrl, int timeoutMs)
{
    m_baseUrl = baseUrl;
    m_timeoutMs = timeoutMs;
}

void TigerTagDb::update()
{
    if (m_update)
        return;
    const QString dir = userDir();
    if (dir.isEmpty() || !QDir().mkpath(dir)) {
        emit updated(false, false, u"save_failed"_s, QCoreApplication::translate("TigerDb", "The TigerTag data could not be saved."));
        return;
    }
    if (!m_own) {
        // Older than the program's data
        QDir old(dir);
        const QStringList files = old.entryList({u"*.tsv"_s}, QDir::Files);
        for (const QString &name : files)
            old.remove(name);
    }
    db::Update::Store store;
    store.exists = [this](const std::string &name) { return QFile::exists(filePath(QString::fromStdString(name))); };
    store.begin = [this, dir](const std::string &name) {
        m_file = std::make_unique<QSaveFile>(dir + u'/' + QString::fromStdString(name));
        return m_file->open(QIODevice::WriteOnly);
    };
    store.write = [this](std::string_view data) {
        return m_file && m_file->write(data.data(), qint64(data.size())) == qint64(data.size());
    };
    store.commit = [this] {
        const bool ok = m_file && m_file->commit();
        m_file.reset();
        return ok;
    };
    m_update = std::make_unique<db::Update>(corebridge::parseJsonObject, std::move(store), m_tables);
    run(m_update->start());
}

void TigerTagDb::cancel()
{
    if (!m_update)
        return;
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
    }
    breakOff();
}

void TigerTagDb::run(const db::Update::Next &next)
{
    using Kind = db::Update::Next::Kind;
    if (next.kind == Kind::Failed)
        return finish(false, false, corebridge::fromStd(next.code), corebridge::toQString(next.message));
    if (next.kind == Kind::Finished) {
        const bool changed = m_update->changed();
        if (changed) {
            m_tables = m_update->tables();
            m_own = true;
        }
        //: %1 = number of products, %2 = date
        return finish(true, changed, {},
                      (changed ? tr("TigerTag data updated: %1 products, as of %2.")
                               : tr("The TigerTag data is up to date: %1 products, as of %2."))
                          .arg(QString::number(productCount()), date()));
    }
    m_done = qint64(next.done);
    m_total = qint64(next.total);
    emit progress(m_done, m_total);
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    QString url = corebridge::fromStd(next.url);
    const QString other = m_baseUrl.isEmpty() ? qEnvironmentVariable("OMNISPOOL_TIGERTAG_URL") : m_baseUrl; // tests
    if (!other.isEmpty())
        url.replace(QLatin1StringView(db::SourceUrl), other);
    QNetworkRequest request{QUrl(url)};
    request.setTransferTimeout(m_timeoutMs);
    QNetworkReply *reply = m_network->get(request);
    m_reply = reply;
    const auto take = [this, reply] {
        const QByteArray data = reply->readAll();
        if (!m_update->data(data.constData(), size_t(data.size())))
            return false;
        m_done += data.size();
        return true;
    };
    connect(reply, &QNetworkReply::readyRead, this, [this, reply, take] {
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
            // Never shown, only its status
            if (reply->bytesAvailable() > MaxErrorPage)
                reply->abort();
            return;
        }
        if (!take()) {
            reply->disconnect(this);
            reply->abort();
            reply->deleteLater();
            return run(m_update->fetched()); // tells why
        }
        if (m_total > 0)
            emit progress(m_done, m_total);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, take] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status != 0 && status != 200)
            return finish(false, false, u"http"_s, tr("Download failed: %1").arg(reply->errorString()));
        if (reply->error() != QNetworkReply::NoError) {
            const bool timeout = reply->error() == QNetworkReply::OperationCanceledError
                                 || reply->error() == QNetworkReply::TimeoutError;
            return finish(false, false, timeout ? u"timeout"_s : u"network"_s,
                          tr("Download failed: %1").arg(reply->errorString()));
        }
        take();
        run(m_update->fetched());
    });
}

// Loaded brand files stay, with their index
void TigerTagDb::breakOff()
{
    m_update->keep();
    m_update.reset();
    m_file.reset(); // drops the new file
    load();
}

void TigerTagDb::finish(bool ok, bool changed, const QString &code, const QString &message)
{
    if (!ok)
        breakOff();
    m_update.reset();
    m_file.reset();
    emit updated(ok, changed, code, message);
}

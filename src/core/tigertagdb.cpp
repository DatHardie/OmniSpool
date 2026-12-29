#include "tigertagdb.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;
namespace db = osc::tigerdb;

TigerTagDb::TigerTagDb(QObject *parent)
    : QObject(parent)
{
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
    emit loaded();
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

bool TigerTagDb::beginUpdate()
{
    const QString path = userDir();
    if (path.isEmpty() || !QDir().mkpath(path))
        return false;
    if (!m_own) {
        // Older than the program's data
        QDir dir(path);
        const QStringList files = dir.entryList({u"*.tsv"_s}, QDir::Files);
        for (const QString &name : files)
            dir.remove(name);
    }
    return true;
}

QString TigerTagDb::updatePath(const QString &name)
{
    const QString dir = userDir();
    return dir.isEmpty() ? QString() : dir + u'/' + name;
}

QString TigerTagDb::updateMessage(bool changed) const
{
    //: %1 = number of products, %2 = date
    return (changed ? tr("TigerTag data updated: %1 products, as of %2.")
                    : tr("The TigerTag data is up to date: %1 products, as of %2."))
        .arg(QString::number(productCount()), date());
}

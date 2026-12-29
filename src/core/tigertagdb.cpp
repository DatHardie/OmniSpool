#include "tigertagdb.h"

#include "datafiles.h"

namespace db = osc::tigerdb;
using osc::database::Kind;

TigerTagDb::TigerTagDb(QObject *parent)
    : QObject(parent)
{
}

bool TigerTagDb::load()
{
    m_tables = {};
    m_folder.clear();
    // A damaged one: the other
    for (const datafiles::Set &set : datafiles::sets(Kind::TigerTag)) {
        const auto files = datafiles::open(Kind::TigerTag, set.folder);
        db::Tables tables;
        if (!files || !db::readTables(*files, &tables))
            continue;
        m_tables = std::move(tables);
        m_folder = set.folder;
        break;
    }
    emit loaded();
    return !m_folder.isEmpty();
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

void TigerTagDb::eachProduct(quint16 brand, const db::ProductReader::Take &take) const
{
    const db::BrandFile *file = m_tables.file(brand);
    if (const auto files = file ? datafiles::open(Kind::TigerTag, m_folder) : nullptr)
        db::eachProduct(*files, *file, take);
}

QList<db::Product> TigerTagDb::products(quint16 brand) const
{
    QList<db::Product> out;
    eachProduct(brand, [&out](const db::Product &p) {
        out.append(p);
        return true;
    });
    return out;
}

std::optional<db::Product> TigerTagDb::product(quint16 brand, quint32 id) const
{
    std::optional<db::Product> found;
    eachProduct(brand, [&found, id](const db::Product &p) {
        if (p.id == id)
            found = p;
        return !found;
    });
    return found;
}

std::optional<db::Product> TigerTagDb::product(quint32 id) const
{
    for (const db::BrandFile &f : m_tables.files) {
        if (auto p = product(f.brand, id))
            return p;
    }
    return std::nullopt;
}

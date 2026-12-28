#include "databases.h"

#include "bambudumpstore.h"
#include "corebridge.h"
#include "filamentdb.h"
#include "tigertagdb.h"

using namespace Qt::StringLiterals;

Databases::Databases(QObject *parent)
    : QObject(parent)
    , m_openSpool(new FilamentDb(Kind::OpenSpool, this))
    , m_openPrintTag(new FilamentDb(Kind::OpenPrintTag, this))
    , m_tigerTag(new TigerTagDb(this))
{
    connect(m_openSpool, &FilamentDb::loaded, this, [this] { emit loaded(Kind::OpenSpool); });
    connect(m_openPrintTag, &FilamentDb::loaded, this, [this] { emit loaded(Kind::OpenPrintTag); });
    connect(m_tigerTag, &TigerTagDb::loaded, this, [this] { emit loaded(Kind::TigerTag); });
}

void Databases::load()
{
    for (const Kind kind : osc::database::Kinds)
        load(kind);
}

void Databases::load(Kind kind)
{
    switch (kind) {
    case Kind::OpenSpool:
        m_openSpool->load();
        break;
    case Kind::OpenPrintTag:
        m_openPrintTag->load();
        break;
    case Kind::TigerTag:
        m_tigerTag->load();
        break;
    case Kind::Bambu:
        m_bambu = BambuDumpStore::collectionFile();
        emit loaded(kind);
        break;
    }
}

datafiles::File Databases::file(Kind kind) const
{
    switch (kind) {
    case Kind::OpenSpool:
        return m_openSpool->file();
    case Kind::OpenPrintTag:
        return m_openPrintTag->file();
    case Kind::TigerTag:
        if (!m_tigerTag->tables().isValid())
            return {};
        return {m_tigerTag->filePath(QLatin1StringView(osc::tigerdb::IndexName)),
                corebridge::fromStd(m_tigerTag->tables().date)};
    case Kind::Bambu:
        break;
    }
    return m_bambu;
}

QString Databases::titles(const QList<Kind> &kinds)
{
    QStringList names;
    for (const Kind kind : kinds)
        names << QLatin1StringView(osc::database::title(kind));
    return names.join(u", "_s);
}

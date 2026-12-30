#include "databases.h"

#include "bambudumpstore.h"
#include "datafiles.h"
#include "filamentdb.h"
#include "tigertagdb.h"

using namespace Qt::StringLiterals;

namespace {

QString newest(Databases::Kind kind)
{
    return datafiles::sets(kind).value(0).date;
}

// The tab has its own list
QString collectionDate()
{
    BambuDumpStore dumps({}, {}); // without own scans
    dumps.load();
    return dumps.date();
}

} // namespace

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
    load({std::begin(osc::database::Kinds), std::end(osc::database::Kinds)});
}

void Databases::load(const QList<Kind> &kinds)
{
    for (const Kind kind : kinds)
        load(kind);
}

void Databases::loadChanged()
{
    for (const Kind kind : osc::database::Kinds) {
        if (isLoaded(kind) && newest(kind) != m_newest.value(kind))
            load(kind);
    }
}

void Databases::load(Kind kind)
{
    m_newest[kind] = newest(kind);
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
        m_bambuDate = collectionDate();
        emit loaded(kind);
        break;
    }
}

QString Databases::date(Kind kind) const
{
    if (!isLoaded(kind))
        return newest(kind).left(10);
    switch (kind) {
    case Kind::OpenSpool:
        return m_openSpool->date();
    case Kind::OpenPrintTag:
        return m_openPrintTag->date();
    case Kind::TigerTag:
        return m_tigerTag->date();
    case Kind::Bambu:
        break;
    }
    return m_bambuDate;
}

QString Databases::titles(const QList<Kind> &kinds)
{
    QStringList names;
    for (const Kind kind : kinds)
        names << QLatin1StringView(osc::database::title(kind));
    return names.join(u", "_s);
}

#include "openprinttag.h"

#include "corebridge.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUuid>
#include <QVariant>

using namespace Qt::StringLiterals;

// Qt types and JSON around osc::opt
namespace opt {

namespace {

using corebridge::fromStd;
using corebridge::toBytes;
using corebridge::toQByteArray;
using corebridge::toQString;
using corebridge::toStd;

Type typeOf(const QString &name, bool *ok)
{
    static const QMap<QString, Type> types{
        {u"int"_s, Type::Int},         {u"number"_s, Type::Number},
        {u"string"_s, Type::String},   {u"enum"_s, Type::Enum},
        {u"enum_array"_s, Type::EnumArray}, {u"timestamp"_s, Type::Timestamp},
        {u"color_rgba"_s, Type::ColorRgba}, {u"color_lab"_s, Type::ColorLab},
        {u"uuid"_s, Type::Uuid},       {u"bool"_s, Type::Bool}};
    *ok = types.contains(name);
    return types.value(name);
}

osc::opt::Value toValue(const QJsonValue &v)
{
    using Kind = osc::opt::Value::Kind;
    osc::opt::Value out;
    switch (v.type()) {
    case QJsonValue::Null:
        out.kind = Kind::Null;
        break;
    case QJsonValue::Bool:
        out.kind = Kind::Bool;
        out.flag = v.toBool();
        break;
    case QJsonValue::Double:
        if (v.toVariant().typeId() == QMetaType::LongLong)
            return osc::opt::integerValue(v.toInteger());
        out.kind = Kind::Double;
        out.number = v.toDouble();
        break;
    case QJsonValue::String:
        return osc::opt::textValue(toStd(v.toString()));
    case QJsonValue::Array:
        out.kind = Kind::List;
        out.text = QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact).toStdString();
        for (const QJsonValue &item : v.toArray())
            out.list.push_back(toValue(item));
        break;
    case QJsonValue::Object:
        out.kind = Kind::Other;
        out.text = QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact).toStdString();
        break;
    case QJsonValue::Undefined:
        break;
    }
    return out;
}

QJsonValue fromValue(const osc::opt::Value &v)
{
    using Kind = osc::opt::Value::Kind;
    switch (v.kind) {
    case Kind::Bool:
        return v.flag;
    case Kind::Integer:
        return qint64(v.integer);
    case Kind::Double:
        return v.number;
    case Kind::Text:
        return fromStd(v.text);
    case Kind::List: {
        QJsonArray out;
        for (const osc::opt::Value &item : v.list)
            out.append(fromValue(item));
        return out;
    }
    case Kind::Null:
    case Kind::Other:
    case Kind::Missing:
        break;
    }
    return QJsonValue::Null;
}

std::vector<osc::opt::Entry> toCore(const QList<Entry> &entries)
{
    std::vector<osc::opt::Entry> out;
    out.reserve(size_t(entries.size()));
    for (const Entry &e : entries)
        out.push_back({toBytes(e.key), toBytes(e.value)});
    return out;
}

QList<Entry> fromCore(const std::vector<osc::opt::Entry> &entries)
{
    QList<Entry> out;
    out.reserve(qsizetype(entries.size()));
    for (const osc::opt::Entry &e : entries)
        out.append({toQByteArray(e.key), toQByteArray(e.value)});
    return out;
}

Section fromCore(const osc::opt::Section &s)
{
    return {fromCore(s.entries), s.used, s.corrupt};
}

Area fromCore(const osc::opt::Area &a)
{
    return {a.present, a.offset, a.size, fromCore(a.section)};
}

osc::opt::Area toCore(const Area &a)
{
    return {a.present, a.offset, a.size, toCore(a.section)};
}

osc::opt::Layout toCore(const Layout &l)
{
    return {l.capacity, l.blockSize, l.auxSize, l.readMultiple, ndef::toCore(l.preceding)};
}

} // namespace

osc::opt::Fields toCore(const QJsonObject &fields)
{
    osc::opt::Fields out;
    for (auto it = fields.begin(); it != fields.end(); ++it)
        out.emplace(toStd(it.key()), toValue(it.value()));
    return out;
}

QJsonObject fromCore(const osc::opt::Fields &fields)
{
    QJsonObject out;
    for (const auto &[name, value] : fields)
        out.insert(fromStd(name), fromValue(value));
    return out;
}

osc::opt::Section toCore(const Section &s)
{
    return {toCore(s.entries), s.used, s.corrupt};
}

Record fromCore(const osc::opt::Record &r)
{
    // Damaged UTF-8 stays visible
    const QString uri = r.uri.empty() ? QString() : QString::fromUtf8(toQByteArray(r.uri));
    return {r.found, corebridge::orNull(r.error), r.capacity, r.payloadStart, r.payloadSize,
            uri, fromCore(r.meta), fromCore(r.main), fromCore(r.aux)};
}

QString regionName(Region region)
{
    return QString::fromLatin1(osc::opt::regionName(region));
}

const Spec &Spec::shipped()
{
    static const Spec spec = [] {
        Spec s;
        QFile f(u":/data/openprinttag.json"_s);
        QString error;
        if (!f.open(QIODevice::ReadOnly) || !s.load(f.readAll(), &error))
            qWarning("OpenPrintTag field tables missing: %s", qPrintable(error));
        return s;
    }();
    return spec;
}

bool Spec::load(const QByteArray &json, QString *error)
{
    *this = Spec();
    QJsonParseError parseError{};
    const QJsonObject root = QJsonDocument::fromJson(json, &parseError).object();
    if (parseError.error != QJsonParseError::NoError) {
        *error = parseError.errorString();
        return false;
    }
    const QJsonObject enums = root.value(u"enums"_s).toObject();
    for (auto it = enums.begin(); it != enums.end(); ++it) {
        QList<Item> items;
        for (const QJsonValue &v : it.value().toArray()) {
            const QJsonObject o = v.toObject();
            Item i;
            i.key = o.value(u"key"_s).toInt(-1);
            i.name = o.value(u"name"_s).toString();
            i.display = o.value(u"display"_s).toString();
            i.category = o.value(u"category"_s).toString();
            for (const QJsonValue &x : o.value(u"implies"_s).toArray())
                i.implies << x.toString();
            if (i.key < 0 || i.name.isEmpty()) {
                *error = u"enum %1"_s.arg(it.key());
                return false;
            }
            items << i;
            m_core.enums[toStd(it.key())].push_back({i.key, toStd(i.name), corebridge::toStrings(i.implies)});
        }
        m_items.insert(it.key(), items);
    }
    const QJsonObject regions = root.value(u"regions"_s).toObject();
    for (Region r : {Region::Meta, Region::Main, Region::Aux}) {
        for (const QJsonValue &v : regions.value(opt::regionName(r)).toArray()) {
            const QJsonObject o = v.toObject();
            Field f;
            bool known = false;
            f.key = o.value(u"key"_s).toInt(-1);
            f.name = o.value(u"name"_s).toString();
            f.type = typeOf(o.value(u"type"_s).toString(), &known);
            f.required = o.value(u"required"_s).toBool();
            f.recommended = o.value(u"required"_s).toString() == u"recommended"_s;
            f.maxLength = o.value(u"max_length"_s).toInt();
            if (o.contains(u"min"_s))
                f.min = o.value(u"min"_s).toDouble();
            if (o.contains(u"max"_s))
                f.max = o.value(u"max"_s).toDouble();
            f.unit = o.value(u"unit"_s).toString();
            f.category = o.value(u"category"_s).toString();
            f.enumName = o.value(u"enum"_s).toString();
            const bool enumType = f.type == Type::Enum || f.type == Type::EnumArray;
            if (f.key < 0 || f.name.isEmpty() || !known || enumType != m_items.contains(f.enumName)) {
                *error = u"%1 field %2"_s.arg(opt::regionName(r), f.name);
                *this = Spec();
                return false;
            }
            m_fields[int(r)] << f;
            m_core.fields[int(r)].push_back({f.key, toStd(f.name), f.type, f.recommended, f.maxLength, f.min,
                                             f.max, toStd(f.enumName)});
        }
    }
    m_source = root.value(u"source"_s).toString();
    m_updated = root.value(u"updated"_s).toString();
    if (!isValid()) {
        *error = u"no main fields"_s;
        return false;
    }
    return true;
}

const Field *Spec::field(Region region, int key) const
{
    for (const Field &f : m_fields[int(region)]) {
        if (f.key == key)
            return &f;
    }
    return nullptr;
}

const Field *Spec::field(Region region, const QString &name) const
{
    for (const Field &f : m_fields[int(region)]) {
        if (f.name == name)
            return &f;
    }
    return nullptr;
}

const QList<Item> &Spec::items(const QString &enumName) const
{
    static const QList<Item> none;
    const auto it = m_items.constFind(enumName);
    return it == m_items.constEnd() ? none : *it;
}

const Item *Spec::item(const QString &enumName, int key) const
{
    for (const Item &i : items(enumName)) {
        if (i.key == key)
            return &i;
    }
    return nullptr;
}

int intKey(const QByteArray &rawKey)
{
    return osc::opt::intKey(toBytes(rawKey));
}

const Entry *Section::find(int key) const
{
    for (const Entry &e : entries) {
        if (intKey(e.key) == key)
            return &e;
    }
    return nullptr;
}

Section decodeSection(const QByteArray &region)
{
    return fromCore(osc::opt::decodeSection(toBytes(region)));
}

QByteArray encodeSection(const QList<Entry> &entries, bool indefinite)
{
    return toQByteArray(osc::opt::encodeSection(toCore(entries), indefinite));
}

QJsonObject toJson(const Spec &spec, Region region, const Section &section, QJsonObject *unknown)
{
    osc::opt::Fields rest;
    const QJsonObject out = fromCore(osc::opt::toFields(spec.core(), region, toCore(section), &rest));
    const QJsonObject more = fromCore(rest);
    for (auto it = more.begin(); it != more.end(); ++it)
        unknown->insert(it.key(), it.value());
    return out;
}

bool apply(const Spec &spec, Region region, const QJsonObject &fields, const QJsonObject &unknown,
           QList<Entry> *entries, QStringList *errors)
{
    std::vector<osc::opt::Entry> all = toCore(*entries);
    std::vector<osc::Text> texts;
    const bool ok = osc::opt::apply(spec.core(), region, toCore(fields), toCore(unknown), &all, &texts);
    *entries = fromCore(all);
    *errors << corebridge::toQStringList(texts);
    return ok;
}

QStringList relationErrors(const QJsonObject &main)
{
    return corebridge::toQStringList(osc::opt::relationErrors(toCore(main)));
}

QStringList missingRecommended(const Spec &spec, const QJsonObject &main)
{
    return corebridge::toQStringList(osc::opt::missingRecommended(spec.core(), toCore(main)));
}

QStringList impliedTagWarnings(const Spec &spec, const QJsonObject &main)
{
    return corebridge::toQStringList(osc::opt::impliedTagWarnings(spec.core(), toCore(main)));
}

const Area &Record::area(Region region) const
{
    return region == Region::Meta ? meta : region == Region::Main ? main : aux;
}

Record parseTag(const QByteArray &data)
{
    return fromCore(osc::opt::parseTag(toBytes(data)));
}

QByteArray initialize(const Layout &layout, QString *error)
{
    osc::Text text;
    const osc::Bytes image = osc::opt::initialize(toCore(layout), &text);
    if (image.empty())
        *error = toQString(text);
    return corebridge::orNullBytes(image);
}

Layout layoutFor(int usableBytes, int blockSize, bool readMultiple)
{
    const osc::opt::Layout l = osc::opt::layoutFor(usableBytes, blockSize, readMultiple);
    return {l.capacity, l.blockSize, l.auxSize, l.readMultiple, {}};
}

QString materialTypeFor(const Spec &spec, const QString &material)
{
    return corebridge::orNull(osc::opt::materialTypeFor(spec.core(), corebridge::toStd(material)));
}

QString sizeText(const Spec &spec, const QJsonObject &main)
{
    return corebridge::toQString(osc::opt::sizeText(spec.core(), toCore(main)));
}

bool writeArea(QByteArray *data, const Record &record, Region region, const QByteArray &section,
               QString *error)
{
    osc::opt::Record r;
    r.found = record.found;
    r.payloadStart = record.payloadStart;
    r.payloadSize = record.payloadSize;
    r.meta = toCore(record.meta);
    r.main = toCore(record.main);
    r.aux = toCore(record.aux);
    osc::Bytes bytes = toBytes(*data);
    osc::Text text;
    if (!osc::opt::writeArea(&bytes, r, region, toBytes(section), &text)) {
        *error = toQString(text);
        return false;
    }
    *data = toQByteArray(bytes);
    return true;
}

QJsonObject uuids(const QJsonObject &main, const QString &uid)
{
    const auto uuid5 = [](const char *ns, const QByteArray &data) {
        return QUuid::createUuidV5(QUuid::fromString(QLatin1StringView(ns)), data);
    };
    const auto explicitOr = [&main](const QString &name, const QUuid &derived) {
        const QUuid given = QUuid::fromString(main.value(name).toString());
        return given.isNull() ? derived : given;
    };
    const auto text = [](const QUuid &u) {
        return u.isNull() ? QJsonValue(QJsonValue::Null) : QJsonValue(u.toString(QUuid::WithoutBraces));
    };
    const QString brandName = main.value(u"brand_name"_s).toString();
    const QUuid brand = explicitOr(u"brand_uuid"_s, brandName.isEmpty()
        ? QUuid() : uuid5("5269dfb7-1559-440a-85be-aba5f3eff2d2", brandName.toUtf8()));
    const QString materialName = main.value(u"material_name"_s).toString();
    const QUuid material = explicitOr(u"material_uuid"_s, brand.isNull() || materialName.isEmpty()
        ? QUuid() : uuid5("616fc86d-7d99-4953-96c7-46d2836b9be9", brand.toRfc4122() + materialName.toUtf8()));
    const QJsonValue gtin = main.value(u"gtin"_s);
    const QUuid package = explicitOr(u"package_uuid"_s, brand.isNull() || !gtin.isDouble()
        ? QUuid() : uuid5("6f7d485e-db8d-4979-904e-a231cd6602b2",
                          brand.toRfc4122() + QByteArray::number(gtin.toInteger())));
    // NFC-V UID with E0 first: 3.2.1
    const QByteArray tagUid = QByteArray::fromHex(uid.toLatin1());
    const bool uidOk = tagUid.size() == 8 && quint8(tagUid.at(0)) == 0xE0;
    const QUuid instance = explicitOr(u"instance_uuid"_s, uidOk
        ? uuid5("31062f81-b5bd-4f86-a5f8-46367e841508", tagUid) : QUuid());
    return {{u"brand_uuid"_s, text(brand)},
            {u"material_uuid"_s, text(material)},
            {u"package_uuid"_s, text(package)},
            {u"instance_uuid"_s, text(instance)}};
}

} // namespace opt

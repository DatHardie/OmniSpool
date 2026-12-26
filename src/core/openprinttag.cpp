#include "openprinttag.h"

#include "corebridge.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QCryptographicHash>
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
            const int key = o.value(u"key"_s).toInt(-1);
            const Item i{o.value(u"name"_s).toString(), o.value(u"display"_s).toString()};
            if (key < 0 || i.name.isEmpty()) {
                *error = u"enum %1"_s.arg(it.key());
                return false;
            }
            items << i;
            std::vector<std::string> implies;
            for (const QJsonValue &x : o.value(u"implies"_s).toArray())
                implies.push_back(toStd(x.toString()));
            m_core.enums[toStd(it.key())].push_back({key, toStd(i.name), implies});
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
            f.unit = o.value(u"unit"_s).toString();
            const QString enumName = o.value(u"enum"_s).toString();
            const bool enumType = f.type == Type::Enum || f.type == Type::EnumArray;
            if (f.key < 0 || f.name.isEmpty() || !known || enumType != m_items.contains(enumName)) {
                *error = u"%1 field %2"_s.arg(opt::regionName(r), f.name);
                *this = Spec();
                return false;
            }
            m_fields[int(r)] << f;
            osc::opt::Field c{f.key, toStd(f.name), f.type};
            c.recommended = o.value(u"required"_s).toString() == u"recommended"_s;
            c.maxLength = o.value(u"max_length"_s).toInt();
            if (o.contains(u"min"_s))
                c.min = o.value(u"min"_s).toDouble();
            if (o.contains(u"max"_s))
                c.max = o.value(u"max"_s).toDouble();
            c.enumName = toStd(enumName);
            m_core.fields[int(r)].push_back(c);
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

const Area &Record::area(Region region) const
{
    return region == Region::Meta ? meta : region == Region::Main ? main : aux;
}

QString materialTypeFor(const Spec &spec, const QString &material)
{
    return corebridge::orNull(osc::opt::materialTypeFor(spec.core(), corebridge::toStd(material)));
}

QString fieldLabel(const QString &field)
{
    return corebridge::toQString(osc::opt::withLabels(osc::Text("", "%1").arg(corebridge::toStd(field))));
}

QString sizeText(const Spec &spec, const QJsonObject &main)
{
    return corebridge::toQString(osc::opt::sizeText(spec.core(), toCore(main)));
}

QJsonObject uuids(const QJsonObject &main, const QString &uid)
{
    const auto sha1 = [](const osc::Bytes &bytes) {
        return toBytes(QCryptographicHash::hash(toQByteArray(bytes), QCryptographicHash::Sha1));
    };
    const osc::opt::Uuids u = osc::opt::uuids(toCore(main), corebridge::toStd(uid), sha1);
    const auto text = [](const std::string &uuid) {
        return uuid.empty() ? QJsonValue(QJsonValue::Null) : QJsonValue(corebridge::fromStd(uuid));
    };
    return {{u"brand_uuid"_s, text(u.brand)},
            {u"material_uuid"_s, text(u.material)},
            {u"package_uuid"_s, text(u.package)},
            {u"instance_uuid"_s, text(u.instance)}};
}

} // namespace opt

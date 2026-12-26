#include "tigertag.h"
#include "corebridge.h"
#include "tigertagdb.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QTimeZone>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

using namespace Qt::StringLiterals;
namespace tiger = osc::tiger;

namespace tigertag {
namespace {

struct TigerTagText
{
    Q_DECLARE_TR_FUNCTIONS(TigerTag)
};

QDateTime epoch()
{
    return QDateTime(QDate(2000, 1, 1), QTime(0, 0), QTimeZone(QTimeZone::UTC));
}

QJsonValue orNull(const QString &text)
{
    return text.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(text);
}

// 0 means not given
QJsonValue orNull(double value)
{
    return value > 0 ? QJsonValue(value) : QJsonValue(QJsonValue::Null);
}

QString hexColor(const tiger::Rgb &c)
{
    return u"#%1"_s.arg(QString::fromStdString(osc::toHex(osc::Bytes(c.begin(), c.end()))));
}

// Whole number up to largest
bool isNumber(const QJsonValue &v, qint64 largest, qint64 *out)
{
    const double d = v.toDouble(-1);
    if (!v.isDouble() || d < 0 || d > double(largest) || d != std::floor(d))
        return false;
    *out = qint64(d);
    return true;
}

template <typename T>
int idOf(const std::vector<T> &list, const QString &name)
{
    for (const T &t : list) {
        if (corebridge::fromStd(t.name).compare(name, Qt::CaseInsensitive) == 0)
            return t.id;
    }
    return -1;
}

const QString TypeFilament = u"filament"_s;
const QString TypeResin = u"resin"_s;

} // namespace

QString signatureName(tiger::Signature signature)
{
    switch (signature) {
    case tiger::Signature::None:
        return u"none"_s;
    case tiger::Signature::Valid:
        return u"valid"_s;
    case tiger::Signature::Invalid:
        return u"invalid"_s;
    }
    return {};
}

QString materialName(const Data &data, const TigerTagDb &db)
{
    const auto *m = db.tables().material(data.material);
    return m ? corebridge::fromStd(m->name) : QString();
}

QString brandName(const Data &data, const TigerTagDb &db)
{
    const auto *b = db.tables().brand(data.brand);
    return b ? corebridge::fromStd(b->name) : QString();
}

QString aspectName(quint8 id, const TigerTagDb &db)
{
    const auto *a = db.tables().aspect(id);
    // 0 and 255 stand for none
    return a && osc::tigerdb::offered(*a) ? corebridge::fromStd(a->name) : QString();
}

QStringList colors(const Data &data, const TigerTagDb &db)
{
    QStringList out{hexColor(data.color)};
    const int count = db.tables().colorCount(data);
    if (count > 1)
        out << hexColor(data.color2);
    if (count > 2)
        out << hexColor(data.color3);
    return out;
}

QDateTime date(const Data &data)
{
    return data.timestamp ? epoch().addSecs(data.timestamp) : QDateTime();
}

quint32 timestamp(const QDateTime &time)
{
    const qint64 seconds = epoch().secsTo(time);
    return seconds > 0 && seconds <= 0xFFFFFFFFLL ? quint32(seconds) : 0;
}

bool parseColor(const QString &text, tiger::Rgb *color)
{
    osc::Bytes b;
    const QString digits = text.startsWith(u'#') ? text.mid(1) : text;
    if (digits.size() != 6 || !osc::fromHex(corebridge::toStd(digits), &b))
        return false;
    std::copy(b.begin(), b.end(), color->begin());
    return true;
}

double diameter(const Data &data)
{
    return QByteArray(tiger::diameterMm(data.diameter)).toDouble(); // empty: 0
}

namespace {

QJsonObject json(const Data &d, const osc::tigerdb::Product *product, const TigerTagDb &db)
{
    const bool plus = d.kind == tiger::Kind::Plus;
    const auto text = [&](const std::string &t) { return orNull(corebridge::fromStd(t)); };
    const auto id = [](int v) { return v ? QJsonValue(v) : QJsonValue(QJsonValue::Null); };
    const QDateTime made = date(d);
    const quint32 grams = tiger::grams(d);
    tiger::Data left = d;
    left.measure = d.available;
    const QJsonValue type = d.type == tiger::TypeFilament ? QJsonValue(TypeFilament)
                            : d.type == tiger::TypeResin  ? QJsonValue(TypeResin)
                                                          : QJsonValue(int(d.type));
    QJsonObject o{{u"kind"_s, plus ? u"tigertag+"_s : d.kind == tiger::Kind::Init ? u"init"_s : u"tigertag"_s},
                  {u"product"_s, plus ? QJsonValue(qint64(d.product)) : QJsonValue(QJsonValue::Null)},
                  {u"series"_s, product ? text(product->series) : QJsonValue(QJsonValue::Null)},
                  {u"name"_s, product ? text(product->name) : QJsonValue(QJsonValue::Null)},
                  {u"sku"_s, product ? text(product->sku) : QJsonValue(QJsonValue::Null)},
                  {u"type"_s, type},
                  {u"material"_s, orNull(materialName(d, db))},
                  {u"material_id"_s, id(d.material)},
                  {u"brand"_s, orNull(brandName(d, db))},
                  {u"brand_id"_s, id(d.brand)},
                  {u"aspect"_s, orNull(aspectName(d.aspect1, db))},
                  {u"aspect_id"_s, id(d.aspect1)},
                  {u"aspect2"_s, orNull(aspectName(d.aspect2, db))},
                  {u"aspect2_id"_s, id(d.aspect2)},
                  {u"colors"_s, QJsonArray::fromStringList(colors(d, db))},
                  {u"alpha"_s, int(d.alpha)},
                  {u"weight"_s, orNull(double(grams))},
                  {u"remaining"_s, orNull(double(tiger::grams(left)))},
                  {u"date"_s, made.isValid() ? QJsonValue(made.toString(Qt::ISODate)) : QJsonValue(QJsonValue::Null)},
                  {u"tag_number"_s, id(d.tagIndex >> 4)},
                  {u"tag_count"_s, id(d.tagIndex & 0x0F)},
                  {u"message"_s, text(d.message)}};
    if (d.type != tiger::TypeFilament)
        return o; // same bytes, other meaning
    o.insert(u"diameter"_s, orNull(diameter(d)));
    o.insert(u"min_temp"_s, id(d.nozzleMin));
    o.insert(u"max_temp"_s, id(d.nozzleMax));
    o.insert(u"bed_min_temp"_s, id(d.bedMin));
    o.insert(u"bed_max_temp"_s, id(d.bedMax));
    o.insert(u"dry_temp"_s, id(d.dryTemp));
    o.insert(u"dry_time"_s, id(d.dryTime));
    o.insert(u"td"_s, orNull(d.td / 10.0));
    return o;
}

} // namespace

QJsonObject json(const Data &d, const TigerTagDb &db)
{
    const auto product = d.kind == tiger::Kind::Plus ? db.product(d.brand, d.product) : std::nullopt;
    return json(d, product ? &*product : nullptr, db);
}

QJsonObject json(const osc::tigerdb::Product &product, const TigerTagDb &db)
{
    return json(product.data, &product, db);
}

bool fromJson(const QJsonObject &o, const TigerTagDb &db, Data *data, QString *error)
{
    const auto fail = [error](const QString &text) {
        *error = text;
        return false;
    };
    const auto bad = [&](const QString &key) {
        //: %1 = key
        return fail(TigerTagText::tr("--data: %1 has no usable value.").arg(key));
    };
    const auto given = [&o](const QString &key) { return !o.value(key).isUndefined() && !o.value(key).isNull(); };
    // Names of the product come from the database
    static const QStringList ignored{u"kind"_s, u"series"_s, u"name"_s, u"sku"_s, u"type"_s};
    using Set = std::function<bool(const QJsonValue &)>;
    Data d;
    qint64 n = 0;
    if (given(u"kind"_s) && o.value(u"kind"_s).toString() == u"init"_s)
        return bad(u"kind"_s);
    if (given(u"type"_s) && o.value(u"type"_s).toString() != TypeFilament)
        return bad(u"type"_s);
    if (given(u"product"_s)) {
        if (!isNumber(o.value(u"product"_s), 0xFFFFFFFELL, &n))
            return bad(u"product"_s);
        const auto product = db.product(quint32(n));
        if (!product) {
            //: %1 = product number
            return fail(TigerTagText::tr("--data: product %1 is not in the TigerTag data.").arg(n));
        }
        d = product->data;
    } else if (o.value(u"kind"_s).toString() == u"tigertag+"_s) {
        return bad(u"product"_s);
    } else {
        d = tiger::ownData();
    }
    // Without largest: what the field holds
    const auto number = [&n](auto *out, qint64 largest = -1) {
        using Field = std::remove_pointer_t<decltype(out)>;
        const qint64 most = largest < 0 ? qint64(std::numeric_limits<Field>::max()) : largest;
        return Set([&n, out, most](const QJsonValue &v) {
            if (!isNumber(v, most, &n))
                return false;
            *out = std::remove_pointer_t<decltype(out)>(n);
            return true;
        });
    };
    // The number wins over the name
    const auto named = [&](const auto &list, auto *out, const QString &idKey) {
        return Set([&, out, idKey](const QJsonValue &v) {
            const int id = given(idKey) ? 0 : idOf(list, v.toString());
            if (id < 0)
                return false;
            if (!given(idKey))
                *out = std::remove_pointer_t<decltype(out)>(id);
            return true;
        });
    };
    const osc::tigerdb::Tables &t = db.tables();
    bool hasRemaining = false;
    const QList<std::pair<QString, Set>> known{
        {u"product"_s, [](const QJsonValue &) { return true; }},
        {u"material"_s, named(t.materials, &d.material, u"material_id"_s)},
        {u"material_id"_s, number(&d.material)},
        {u"brand"_s, named(t.brands, &d.brand, u"brand_id"_s)},
        {u"brand_id"_s, number(&d.brand)},
        {u"aspect"_s, named(t.aspects, &d.aspect1, u"aspect_id"_s)},
        {u"aspect_id"_s, number(&d.aspect1)},
        {u"aspect2"_s, named(t.aspects, &d.aspect2, u"aspect2_id"_s)},
        {u"aspect2_id"_s, number(&d.aspect2)},
        {u"colors"_s, [&d](const QJsonValue &v) {
             const QJsonArray list = v.toArray();
             tiger::Rgb *const target[] = {&d.color, &d.color2, &d.color3};
             if (list.isEmpty() || list.size() > 3)
                 return false;
             d.color2 = d.color3 = {};
             for (qsizetype i = 0; i < list.size(); ++i) {
                 if (!parseColor(list.at(i).toString(), target[i]))
                     return false;
             }
             return true;
         }},
        {u"alpha"_s, number(&d.alpha)},
        {u"weight"_s, [&](const QJsonValue &v) {
             d.unit = tiger::UnitGram;
             return number(&d.measure, tiger::MaxMeasure)(v);
         }},
        {u"remaining"_s, [&](const QJsonValue &v) {
             hasRemaining = true;
             return number(&d.available, tiger::MaxMeasure)(v);
         }},
        {u"diameter"_s, [&d](const QJsonValue &v) {
             d.diameter = 0;
             for (const quint8 code : tiger::Diameters) {
                 if (v.toDouble() == QByteArray(tiger::diameterMm(code)).toDouble())
                     d.diameter = code;
             }
             return d.diameter != 0;
         }},
        {u"min_temp"_s, number(&d.nozzleMin)},
        {u"max_temp"_s, number(&d.nozzleMax)},
        {u"bed_min_temp"_s, number(&d.bedMin)},
        {u"bed_max_temp"_s, number(&d.bedMax)},
        {u"dry_temp"_s, number(&d.dryTemp)},
        {u"dry_time"_s, number(&d.dryTime)},
        {u"td"_s, [&d](const QJsonValue &v) {
             d.td = quint16(std::clamp(std::lround(v.toDouble() * 10), 0L, 0xFFFFL));
             return v.isDouble() && v.toDouble() >= tiger::TdMin / 10.0 && v.toDouble() <= tiger::TdMax / 10.0;
         }},
        {u"date"_s, [&d](const QJsonValue &v) {
             d.timestamp = timestamp(QDateTime::fromString(v.toString(), Qt::ISODate));
             return d.timestamp != 0;
         }},
        {u"tag_number"_s, [&](const QJsonValue &v) {
             const bool ok = isNumber(v, 15, &n);
             d.tagIndex = quint8((d.tagIndex & 0x0F) | (n << 4));
             return ok;
         }},
        {u"tag_count"_s, [&](const QJsonValue &v) {
             const bool ok = isNumber(v, 15, &n);
             d.tagIndex = quint8((d.tagIndex & 0xF0) | n);
             return ok;
         }},
        {u"message"_s, [&d](const QJsonValue &v) {
             d.message = corebridge::toStd(v.toString());
             return v.isString() && !v.toString().contains(QChar(0));
         }},
    };
    for (auto it = o.begin(); it != o.end(); ++it) {
        const auto entry = std::find_if(known.begin(), known.end(), [&](const auto &k) { return k.first == it.key(); });
        if (entry == known.end()) {
            if (ignored.contains(it.key()))
                continue;
            //: %1 = key
            return fail(TigerTagText::tr("--data: unknown key %1.").arg(it.key()));
        }
        if (!it.value().isNull() && !entry->second(it.value()))
            return bad(it.key());
    }
    if (!hasRemaining)
        tiger::setFull(&d);
    *data = d;
    return true;
}

} // namespace tigertag

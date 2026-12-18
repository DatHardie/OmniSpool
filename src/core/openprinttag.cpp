#include "openprinttag.h"

#include <QCborArray>
#include <QCborStreamReader>
#include <QCborStreamWriter>
#include <QCborValue>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUuid>

#include <algorithm>
#include <climits>
#include <cmath>

using namespace Qt::StringLiterals;

namespace opt {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("opt", text);
}

QString hexLower(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex());
}

QByteArray cborInt(qint64 value)
{
    QByteArray out;
    QCborStreamWriter w(&out);
    w.append(value);
    return out;
}

// utils/fields.py CompactFloat: shortest within 0.001
QByteArray cborNumber(double value)
{
    QByteArray out;
    QCborStreamWriter w(&out);
    if (value == std::floor(value) && std::abs(value) < 9.2e18) {
        w.append(qint64(value));
        return out;
    }
    const qfloat16 half{float(value)};
    const float single = float(value);
    if (std::abs(value - double(float(half))) < 0.001)
        w.append(half);
    else if (std::abs(value - double(single)) < 0.001)
        w.append(single);
    else
        w.append(value);
    return out;
}

// utils/fields.py CompactFloat.decode
QJsonValue numberJson(const QCborValue &v)
{
    if (v.isInteger())
        return QJsonValue(v.toInteger());
    if (!v.isDouble() || !std::isfinite(v.toDouble()))
        return QJsonValue::Undefined;
    const double d = v.toDouble();
    if (d == std::floor(d))
        return std::abs(d) < 9.0e18 ? QJsonValue(qint64(d)) : QJsonValue(d);
    // Python round(): exact value, ties to even
    const double p = d * 1000;
    double q = std::nearbyint(p);
    const double e = std::fma(d, 1000, -p); // rounding error of p
    if (std::abs(p - q) == 0.5 && e != 0)
        q = e > 0 ? std::ceil(p) : std::floor(p);
    return QJsonValue(q / 1000);
}

// One data item with its tags
bool nextItem(QCborStreamReader &r)
{
    while (r.isTag()) {
        if (!r.next())
            return false;
    }
    return r.isValid() && r.next();
}

// Exactly one CBOR item
bool oneItem(const QByteArray &raw)
{
    QCborStreamReader r(raw);
    if (raw.isEmpty() || !nextItem(r))
        return false;
    return r.lastError() == QCborError::NoError && r.currentOffset() == raw.size();
}

bool keyLess(const Entry &a, const Entry &b)
{
    if (a.key.size() != b.key.size())
        return a.key.size() < b.key.size();
    return std::lexicographical_compare(a.key.begin(), a.key.end(), b.key.begin(), b.key.end(),
                                        [](char x, char y) { return quint8(x) < quint8(y); });
}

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

// Integer from JSON, tolerant to integral strings
bool jsonInteger(const QJsonValue &v, qint64 *out)
{
    if (v.isDouble()) {
        const double d = v.toDouble();
        if (!std::isfinite(d) || d != std::floor(d) || std::abs(d) > 9.0e15)
            return false;
        *out = qint64(d);
        return true;
    }
    bool ok = false;
    if (v.isString())
        *out = v.toString().trimmed().toLongLong(&ok);
    return ok;
}

bool jsonNumber(const QJsonValue &v, double *out)
{
    bool ok = v.isDouble();
    if (ok)
        *out = v.toDouble();
    else if (v.isString())
        *out = v.toString().trimmed().toDouble(&ok);
    return ok && std::isfinite(*out);
}

QString valueText(const QJsonValue &v)
{
    if (v.isString())
        return v.toString();
    return QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact)).mid(1).chopped(1);
}

// Enum item by name or number
bool enumKey(const Spec &spec, const Field &f, const QJsonValue &v, qint64 *key, QString *error)
{
    if (jsonInteger(v, key) && !v.isString()) {
        if (*key >= 0 && *key <= 65535) // unknown items: 3.1
            return true;
    } else if (v.isString()) {
        const QString name = v.toString().trimmed();
        for (const Item &i : spec.items(f.enumName)) {
            if (i.name == name) {
                *key = i.key;
                return true;
            }
        }
        for (const Item &i : spec.items(f.enumName)) {
            if (i.name.compare(name, Qt::CaseInsensitive) == 0) {
                *key = i.key;
                return true;
            }
        }
    }
    //: %1 = field, %2 = value
    *error = tr("%1: unknown value %2.").arg(f.name, valueText(v));
    return false;
}

bool inRange(const Field &f, double value, QString *error)
{
    if ((f.min && value < *f.min) || (f.max && value > *f.max)) {
        //: %1 = field, %2 = value, %3 = lowest, %4 = highest
        *error = tr("%1: %2 is outside %3 to %4.")
                     .arg(f.name, QString::number(value), QString::number(f.min.value_or(value)),
                          QString::number(f.max.value_or(value)));
        return false;
    }
    return true;
}

// One value as raw CBOR; empty on error
QByteArray encodeValue(const Spec &spec, const Field &f, const QJsonValue &v, QString *error)
{
    QByteArray out;
    QCborStreamWriter w(&out);
    //: %1 = field, %2 = what it expects
    const auto expects = [&f, error](const QString &what) {
        *error = tr("%1 expects %2.").arg(f.name, what);
        return QByteArray();
    };
    switch (f.type) {
    case Type::Int:
    case Type::Timestamp: {
        qint64 i = 0;
        if (!jsonInteger(v, &i))
            return expects(tr("a whole number"));
        if (!inRange(f, double(i), error))
            return {};
        return cborInt(i);
    }
    case Type::Number: {
        double d = 0;
        if (!jsonNumber(v, &d))
            return expects(tr("a number"));
        if (!inRange(f, d, error))
            return {};
        return cborNumber(d);
    }
    case Type::String: {
        if (!v.isString())
            return expects(tr("a text"));
        const QByteArray utf8 = v.toString().toUtf8();
        if (f.maxLength > 0 && utf8.size() > f.maxLength) {
            //: %1 = field, %2 = bytes allowed, %3 = bytes given
            *error = tr("%1: at most %2 bytes (UTF-8), not %3.")
                         .arg(f.name)
                         .arg(f.maxLength)
                         .arg(utf8.size());
            return {};
        }
        w.appendTextString(utf8.constData(), utf8.size());
        return out;
    }
    case Type::Enum: {
        qint64 key = 0;
        if (!enumKey(spec, f, v, &key, error))
            return {};
        return cborInt(key);
    }
    case Type::EnumArray: {
        if (!v.isArray())
            return expects(tr("a list"));
        const QJsonArray a = v.toArray();
        if (f.maxLength > 0 && a.size() > f.maxLength) {
            //: %1 = field, %2 = items allowed
            *error = tr("%1: at most %2 items.").arg(f.name).arg(f.maxLength);
            return {};
        }
        out = QByteArray(1, char(0x9F)); // indefinite, like the reference
        for (const QJsonValue &item : a) {
            qint64 key = 0;
            if (!enumKey(spec, f, item, &key, error))
                return {};
            out += cborInt(key);
        }
        return out + char(0xFF);
    }
    case Type::ColorRgba: {
        QString s = v.toString().trimmed();
        if (s.startsWith(u'#'))
            s.remove(0, 1);
        const QByteArray bytes = QByteArray::fromHex(s.toLatin1());
        // fromHex skips non-hex characters
        if (!v.isString() || (s.size() != 6 && s.size() != 8)
            || bytes.toHex() != s.toLower().toLatin1())
            return expects(tr("a color as #RRGGBB or #RRGGBBAA"));
        w.append(bytes);
        return out;
    }
    case Type::ColorLab: {
        const QJsonArray a = v.toArray();
        double lab[3] = {0, 0, 0};
        if (!v.isArray() || a.size() != 3 || !jsonNumber(a.at(0), &lab[0])
            || !jsonNumber(a.at(1), &lab[1]) || !jsonNumber(a.at(2), &lab[2]))
            return expects(tr("three numbers [L*, a*, b*]"));
        // utils/schema/field_types.schema.json
        if (lab[0] < 0 || lab[0] > 100 || std::abs(lab[1]) > 150 || std::abs(lab[2]) > 150)
            return expects(tr("L* from 0 to 100, a* and b* from -150 to 150"));
        out = QByteArray(1, char(0x83)); // definite, like the reference
        for (double d : lab)
            out += cborNumber(d);
        return out;
    }
    case Type::Uuid: {
        const QUuid uuid = QUuid::fromString(v.toString().trimmed());
        if (!v.isString() || uuid.isNull())
            return expects(tr("a UUID"));
        w.append(uuid.toRfc4122());
        return out;
    }
    case Type::Bool:
        if (!v.isBool())
            return expects(tr("true or false"));
        w.append(v.toBool());
        return out;
    }
    return {};
}

// Undefined: not valid for this field
QJsonValue decodeOne(const Spec &spec, const Field &f, const QByteArray &raw)
{
    QCborParserError error;
    const QCborValue v = QCborValue::fromCbor(raw, &error);
    if (error.error != QCborError::NoError)
        return QJsonValue::Undefined;
    const auto enumJson = [&spec, &f](const QCborValue &item) -> QJsonValue {
        // Items 0 to 65535: nfc_data_format.md 3.1
        if (!item.isInteger() || item.toInteger() < 0 || item.toInteger() > 65535)
            return QJsonValue::Undefined;
        const Item *known = spec.item(f.enumName, int(item.toInteger()));
        return known ? QJsonValue(known->name) : QJsonValue(item.toInteger());
    };
    switch (f.type) {
    case Type::Int:
    case Type::Timestamp: {
        const QJsonValue n = numberJson(v);
        return n.isDouble() && n.toDouble() == std::floor(n.toDouble()) ? n : QJsonValue::Undefined;
    }
    case Type::Number:
        return numberJson(v);
    case Type::String:
        return v.isString() ? QJsonValue(v.toString()) : QJsonValue::Undefined;
    case Type::Enum:
        return enumJson(v);
    case Type::EnumArray: {
        if (!v.isArray())
            return QJsonValue::Undefined;
        QJsonArray out;
        for (const QCborValue &item : v.toArray()) {
            const QJsonValue j = enumJson(item);
            if (j.isUndefined())
                return QJsonValue::Undefined;
            out.append(j);
        }
        return out;
    }
    case Type::ColorRgba: {
        const QByteArray b = v.toByteArray();
        if (!v.isByteArray() || (b.size() != 3 && b.size() != 4))
            return QJsonValue::Undefined;
        return QString(u'#' + hexLower(b));
    }
    case Type::ColorLab: {
        const QCborArray a = v.toArray();
        if (!v.isArray() || a.size() != 3)
            return QJsonValue::Undefined;
        QJsonArray out;
        for (const QCborValue &item : a) {
            const QJsonValue n = numberJson(item);
            if (n.isUndefined())
                return QJsonValue::Undefined;
            out.append(n);
        }
        return out;
    }
    case Type::Uuid:
        if (!v.isByteArray() || v.toByteArray().size() != 16)
            return QJsonValue::Undefined;
        return QUuid::fromRfc4122(v.toByteArray()).toString(QUuid::WithoutBraces);
    case Type::Bool:
        return v.isBool() ? QJsonValue(v.toBool()) : QJsonValue::Undefined;
    }
    return QJsonValue::Undefined;
}

// Only what writing accepts; the rest stays raw
QJsonValue decodeValue(const Spec &spec, const Field &f, const QByteArray &raw)
{
    const QJsonValue v = decodeOne(spec, f, raw);
    QString error;
    return v.isUndefined() || encodeValue(spec, f, v, &error).isEmpty() ? QJsonValue::Undefined : v;
}

void setEntry(QList<Entry> *entries, const QByteArray &key, const QByteArray &value)
{
    for (Entry &e : *entries) {
        if (e.key == key) {
            e.value = value;
            return;
        }
    }
    entries->append({key, value});
}

void removeEntry(QList<Entry> *entries, const QByteArray &key)
{
    entries->removeIf([&key](const Entry &e) { return e.key == key; });
}

// Also keys in a longer encoding
void removeField(QList<Entry> *entries, int key)
{
    entries->removeIf([key](const Entry &e) { return intKey(e.key) == key; });
}

// Replaces the first entry in place
void setField(QList<Entry> *entries, int key, const QByteArray &rawKey, const QByteArray &value)
{
    for (qsizetype i = 0; i < entries->size(); ++i) {
        if (intKey(entries->at(i).key) != key)
            continue;
        (*entries)[i] = Entry{rawKey, value};
        for (qsizetype k = entries->size() - 1; k > i; --k) {
            if (intKey(entries->at(k).key) == key)
                entries->removeAt(k);
        }
        return;
    }
    entries->append({rawKey, value});
}

// URI prefixes: nfcpy/ndeflib @2afb429 src/ndef/uri.py:47-54
QString uriOf(const QByteArray &payload)
{
    static const char *const prefixes[] = {
        "", "http://www.", "https://www.", "http://", "https://", "tel:", "mailto:",
        "ftp://anonymous:anonymous@", "ftp://ftp.", "ftps://", "sftp://", "smb://", "nfs://",
        "ftp://", "dav://", "news:", "telnet://", "imap:", "rtsp://", "urn:", "pop:", "sip:",
        "sips:", "tftp:", "btspp://", "btl2cap://", "btgoep://", "tcpobex://", "irdaobex://",
        "file://", "urn:epc:id:", "urn:epc:tag:", "urn:epc:pat:", "urn:epc:raw:", "urn:epc:",
        "urn:nfc:"};
    if (payload.isEmpty())
        return {};
    const int code = quint8(payload.at(0));
    const QString prefix = code < int(std::size(prefixes)) ? QString::fromLatin1(prefixes[code])
                                                           : QString();
    return prefix + QString::fromUtf8(payload.mid(1));
}

// Region stops as in utils/record.py _setup_regions
void setUpRegions(Record *r, const QByteArray &payload)
{
    const Section metaSection = decodeSection(payload.left(MaxRegion));
    if (metaSection.corrupt) {
        r->error = tr("The meta section is not valid CBOR.");
        return;
    }
    // Not an integer 0 to INT_MAX: outside, corrupt
    const auto number = [&metaSection](int key) -> std::optional<qint64> {
        const Entry *e = metaSection.find(key);
        if (!e)
            return std::nullopt;
        const QCborValue v = QCborValue::fromCbor(e->value);
        return v.isInteger() && v.toInteger() >= 0 && v.toInteger() <= INT_MAX ? v.toInteger()
                                                                               : qint64(INT_MAX);
    };
    // Keys 0 to 3: data/meta_fields.yaml
    const qint64 mainOffset = number(0).value_or(metaSection.used);
    const std::optional<qint64> mainSize = number(1);
    const std::optional<qint64> auxOffset = number(2);
    const std::optional<qint64> auxSize = number(3);
    if (auxSize && !auxOffset) {
        r->error = tr("The meta section gives an aux size without an aux offset.");
        return;
    }
    QList<qint64> stops{mainOffset, payload.size()};
    if (auxOffset)
        stops << *auxOffset;
    std::sort(stops.begin(), stops.end());
    const auto area = [&stops, &payload](qint64 offset, std::optional<qint64> size) {
        if (!size) {
            const auto next = std::find_if(stops.begin(), stops.end(), [offset](qint64 s) { return s > offset; });
            size = next == stops.end() ? 0 : *next - offset;
        }
        Area a;
        a.present = true;
        // Out of the payload: corrupt, never written
        const bool inside = *size > 0 && offset + *size <= payload.size();
        a.offset = int(std::min<qint64>(offset, payload.size()));
        a.size = inside ? int(*size) : 0;
        if (inside)
            a.section = decodeSection(payload.mid(offset, *size));
        else
            a.section.corrupt = true;
        return a;
    };
    r->meta = area(0, std::nullopt);
    r->main = area(mainOffset, mainSize);
    if (auxOffset)
        r->aux = area(*auxOffset, auxSize);
    r->found = true;
}

} // namespace

QString regionName(Region region)
{
    switch (region) {
    case Region::Meta:
        return u"meta"_s;
    case Region::Main:
        return u"main"_s;
    case Region::Aux:
        return u"aux"_s;
    }
    return {};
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
        }
        m_items.insert(it.key(), items);
    }
    const QJsonObject regions = root.value(u"regions"_s).toObject();
    for (Region r : {Region::Meta, Region::Main, Region::Aux}) {
        for (const QJsonValue &v : regions.value(regionName(r)).toArray()) {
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
                *error = u"%1 field %2"_s.arg(regionName(r), f.name);
                *this = Spec();
                return false;
            }
            m_fields[int(r)] << f;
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
    const QCborValue v = QCborValue::fromCbor(rawKey);
    return v.isInteger() && v.toInteger() >= 0 && v.toInteger() <= INT_MAX ? int(v.toInteger()) : -1;
}

const Entry *Section::find(int key) const
{
    for (const Entry &e : entries) {
        if (intKey(e.key) == key)
            return &e;
    }
    return nullptr;
}

// Padding after the map is ignored
Section decodeSection(const QByteArray &region)
{
    Section s;
    QCborStreamReader r(region);
    while (r.isTag() && r.next()) {
        // e.g. self-describe CBOR
    }
    if (region.isEmpty() || !r.isMap() || !r.enterContainer()) {
        s.corrupt = true;
        return s;
    }
    while (r.lastError() == QCborError::NoError && r.hasNext()) {
        const qint64 k = r.currentOffset();
        if (!nextItem(r))
            break;
        const qint64 v = r.currentOffset();
        if (!r.hasNext() || !nextItem(r))
            break;
        s.entries << Entry{region.mid(k, v - k), region.mid(v, r.currentOffset() - v)};
    }
    if (r.lastError() != QCborError::NoError || r.hasNext() || !r.leaveContainer()
        || r.lastError() != QCborError::NoError) {
        s.entries.clear();
        s.corrupt = true;
        return s;
    }
    s.used = int(r.currentOffset());
    return s;
}

QByteArray encodeSection(const QList<Entry> &entries, bool indefinite)
{
    QList<Entry> sorted = entries;
    std::stable_sort(sorted.begin(), sorted.end(), keyLess);
    QByteArray out;
    if (indefinite) {
        out += char(0xBF);
    } else {
        // Map header with its length: major type 5
        const qsizetype n = sorted.size();
        if (n < 24)
            out += char(0xA0 | n);
        else if (n < 256)
            out += QByteArray::fromHex("B8") + char(n);
        else
            out += QByteArray::fromHex("B9") + char(n >> 8) + char(n & 0xFF);
    }
    for (const Entry &e : sorted)
        out += e.key + e.value;
    if (indefinite)
        out += char(0xFF);
    return out;
}

QJsonObject toJson(const Spec &spec, Region region, const Section &section, QJsonObject *unknown)
{
    QJsonObject out;
    for (const Entry &e : section.entries) {
        const int key = intKey(e.key);
        const Field *f = key < 0 ? nullptr : spec.field(region, key);
        const QJsonValue v = f ? decodeValue(spec, *f, e.value) : QJsonValue(QJsonValue::Undefined);
        // Unknown or invalid: kept as found
        if (v.isUndefined() || out.contains(f->name))
            unknown->insert(hexLower(e.key), hexLower(e.value));
        else
            out.insert(f->name, v);
    }
    return out;
}

bool apply(const Spec &spec, Region region, const QJsonObject &fields, const QJsonObject &unknown,
           QList<Entry> *entries, QStringList *errors)
{
    const qsizetype before = errors->size();
    for (auto it = unknown.begin(); it != unknown.end(); ++it) {
        const QByteArray key = QByteArray::fromHex(it.key().toLatin1());
        const QByteArray value = QByteArray::fromHex(it.value().toString().toLatin1());
        //: %1 = region, %2 = key in hex
        const QString where = tr("unknown_fields.%1.%2").arg(regionName(region), it.key());
        if (!oneItem(key) || key.toHex() != it.key().toLower().toLatin1()) {
            *errors << tr("%1: the key is not one CBOR item in hex.").arg(where);
            continue;
        }
        const int number = intKey(key); // one entry per key number
        if (it.value().isNull()) {
            if (number >= 0)
                removeField(entries, number);
            else
                removeEntry(entries, key);
        } else if (!it.value().isString() || !oneItem(value)
                   || value.toHex() != it.value().toString().toLower().toLatin1()) {
            *errors << tr("%1: the value is not one CBOR item in hex.").arg(where);
        } else if (number >= 0) {
            setField(entries, number, key, value);
        } else {
            setEntry(entries, key, value);
        }
    }
    for (auto it = fields.begin(); it != fields.end(); ++it) {
        const Field *f = spec.field(region, it.key());
        if (!f) {
            //: %1 = region, %2 = field
            *errors << tr("Unknown field %1.%2.").arg(regionName(region), it.key());
            continue;
        }
        if (it.value().isNull()) {
            removeField(entries, f->key);
            continue;
        }
        QString error;
        const QByteArray value = encodeValue(spec, *f, it.value(), &error);
        if (value.isEmpty())
            *errors << error;
        else
            setField(entries, f->key, cborInt(f->key), value);
    }
    return errors->size() == before;
}

// utils/opt_check.py:71-78, all pairs in order
QStringList relationErrors(const QJsonObject &main)
{
    static const QList<QStringList> chains{
        {u"nominal_netto_full_weight"_s, u"actual_netto_full_weight"_s},
        {u"nominal_full_length"_s, u"actual_full_length"_s},
        {u"preheat_temperature"_s, u"min_print_temperature"_s, u"max_print_temperature"_s},
        {u"min_bed_temperature"_s, u"max_bed_temperature"_s},
        {u"min_chamber_temperature"_s, u"chamber_temperature"_s, u"max_chamber_temperature"_s},
        {u"container_hole_diameter"_s, u"container_inner_diameter"_s,
         u"container_outer_diameter"_s}};
    QStringList out;
    for (const QStringList &chain : chains) {
        for (int i = 0; i < chain.size(); ++i) {
            for (int k = i + 1; k < chain.size(); ++k) {
                const QJsonValue a = main.value(chain.at(i));
                const QJsonValue b = main.value(chain.at(k));
                if (a.isDouble() && b.isDouble() && a.toDouble() > b.toDouble())
                    //: %1, %3 = fields, %2, %4 = values
                    out << tr("%1 (%2) is greater than %3 (%4).")
                               .arg(chain.at(i), valueText(a), chain.at(k), valueText(b));
            }
        }
    }
    return out;
}

QStringList missingRecommended(const Spec &spec, const QJsonObject &main)
{
    QStringList out;
    for (const Field &f : spec.fields(Region::Main)) {
        if (f.recommended && !main.contains(f.name))
            out << f.name;
    }
    return out;
}

QStringList impliedTagWarnings(const Spec &spec, const QJsonObject &main)
{
    QStringList names;
    for (const QJsonValue &v : main.value(u"tags"_s).toArray())
        names << v.toString();
    QStringList out;
    for (const Item &i : spec.items(u"tags"_s)) {
        if (!names.contains(i.name))
            continue;
        for (const QString &implied : i.implies) {
            if (!names.contains(implied))
                //: %1, %2 = material tags
                out << tr("Tag %1 is set, but the tag %2 it implies is not.").arg(i.name, implied);
        }
    }
    return out;
}

const Area &Record::area(Region region) const
{
    return region == Region::Meta ? meta : region == Region::Main ? main : aux;
}

Record parseTag(const QByteArray &data)
{
    Record r;
    const auto at = [&data](qsizetype i) { return i < data.size() ? int(quint8(data.at(i))) : -1; };
    if (at(0) != 0xE1) {
        r.error = at(0) == 0xE2 ? tr("The tag has an 8-byte capability container; OmniSpool "
                                     "reads only the 4-byte one.")
                                : tr("The tag has no NDEF capability container.");
        return r;
    }
    r.capacity = at(2) * 8;
    const int end = int(std::min<qsizetype>(4 + r.capacity, data.size()));
    // TLVs, NFC Forum Type 5 Tag
    int pos = 4;
    int message = -1;
    int length = 0;
    while (pos < end) {
        const int t = at(pos);
        if (t == 0x00) {
            ++pos;
            continue;
        }
        if (t == 0xFE || pos + 1 >= end)
            break;
        int header = 2;
        length = at(pos + 1);
        if (length == 0xFF) {
            length = at(pos + 2) << 8 | at(pos + 3);
            header = 4;
        }
        if (t == 0x03) {
            message = pos + header;
            break;
        }
        pos += header + length;
    }
    // Within the CC data area, as type5::ndefMessage
    if (message < 0 || message + length > end) {
        r.error = tr("The tag holds no NDEF message.");
        return r;
    }
    // Records with their offsets
    pos = message;
    const int stop = message + length;
    while (pos < stop) {
        const int head = at(pos);
        const bool sr = head & 0x10;
        const bool il = head & 0x08;
        int p = pos + 1;
        const int typeLength = at(p++);
        qint64 payloadLength = 0;
        for (int i = 0; i < (sr ? 1 : 4); ++i)
            payloadLength = payloadLength << 8 | std::max(0, at(p++));
        const int idLength = il ? at(p++) : 0;
        const int type = p;
        const int payload = p + typeLength + idLength;
        if (typeLength < 0 || idLength < 0 || payload + payloadLength > stop) {
            r.error = tr("The NDEF message is damaged.");
            return r;
        }
        const QByteArray typeName = data.mid(type, typeLength);
        const int tnf = head & 0x07;
        if (tnf == 0x01 && typeName == "U" && r.uri.isEmpty())
            r.uri = uriOf(data.mid(payload, payloadLength));
        if (tnf == ndef::TnfMimeMedia && typeName == MimeType) {
            if (head & 0x20) {
                r.error = tr("The OpenPrintTag record is split into chunks.");
                return r;
            }
            r.payloadStart = payload;
            r.payloadSize = int(payloadLength);
            setUpRegions(&r, data.mid(payload, payloadLength));
            return r;
        }
        if (head & 0x40)
            break;
        pos = payload + int(payloadLength);
    }
    r.error = tr("The tag holds no OpenPrintTag record.");
    return r;
}

QByteArray initialize(const Layout &layout, QString *error)
{
    const int size = layout.capacity;
    if (size <= 0 || size % 8 != 0 || size / 8 > 255) {
        *error = tr("Invalid tag size %1.").arg(size);
        return {};
    }
    // CC: magic, version 1.0, free access
    const QByteArray cc{"\xE1\x40", 2};
    int message = size - 4 - 1 - 2;
    int tlvHeader = 2;
    if (message > 0xFE) {
        tlvHeader = 4;
        message -= 2;
    }
    const QByteArray preceding = ndef::encodeMessage(layout.preceding);
    int header = 3 + int(qstrlen(MimeType));
    int payloadStart = 4 + tlvHeader + int(preceding.size()) + header;
    int payloadSize = message - header - int(preceding.size());
    if (payloadSize <= 8) {
        *error = tr("The tag is too small for OpenPrintTag.");
        return {};
    }
    if (payloadSize > 255) {
        header += 3; // 4-byte payload length
        payloadStart += 3;
        payloadSize -= 3;
        if (payloadSize <= 255) {
            *error = tr("Unable to fill the NDEF message for tag size %1.").arg(size);
            return {};
        }
    }
    QByteArray payload(payloadSize, '\0');
    QList<Entry> meta;
    int mainSize = payloadSize;
    if (layout.auxSize > 0) {
        int aux = payloadSize - layout.auxSize;
        aux -= (payloadStart + aux) % std::max(1, layout.blockSize); // blocks of the tag
        meta << Entry{cborInt(2), cborInt(aux)};
        payload.replace(aux, 1, QByteArray(1, char(0xA0)));
        mainSize = aux;
    }
    const QByteArray metaBytes = encodeSection(meta, false);
    payload.replace(0, metaBytes.size(), metaBytes);
    mainSize -= int(metaBytes.size());
    if (mainSize < (layout.auxSize > 0 ? 4 : 8)) {
        *error = tr("The tag is too small for OpenPrintTag.");
        return {};
    }
    payload[metaBytes.size()] = char(0xA0);
    QList<ndef::Record> records = layout.preceding;
    records << ndef::Record{ndef::TnfMimeMedia, MimeType, payload};
    const QByteArray ndefMessage = ndef::encodeMessage(records);
    if (ndefMessage.size() != message) {
        *error = tr("NDEF message size %1, expected %2.").arg(ndefMessage.size()).arg(message);
        return {};
    }
    QByteArray out = cc + char(size / 8) + char(layout.readMultiple ? 0x01 : 0x00);
    out += tlvHeader == 2 ? QByteArray{"\x03", 1} + char(message)
                          : QByteArray("\x03\xFF", 2) + char(message >> 8) + char(message & 0xFF);
    out += ndefMessage + char(0xFE);
    return out + QByteArray(size - out.size(), '\0');
}

Layout layoutFor(int usableBytes, int blockSize, bool readMultiple)
{
    Layout l;
    l.blockSize = std::max(1, blockSize);
    l.readMultiple = readMultiple;
    // WRITE SINGLE BLOCK: block numbers up to 255
    const int top = std::min({usableBytes, 256 * l.blockSize, MaxCapacity});
    for (l.capacity = top / 8 * 8; l.capacity > 0; l.capacity -= 8) {
        l.auxSize = l.capacity >= 256 ? AuxSize : MinAuxSize;
        QString error;
        const Record r = parseTag(initialize(l, &error));
        if (r.found && r.main.size <= MaxRegion)
            return l;
    }
    return Layout{0, l.blockSize, 0, readMultiple, {}};
}

bool writeArea(QByteArray *data, const Record &record, Region region, const QByteArray &section,
               QString *error)
{
    const Area &a = record.area(region);
    const int start = record.payloadStart + a.offset;
    if (!record.found || !a.present || a.size <= 0 || a.offset + a.size > record.payloadSize
        || start + a.size > data->size()) {
        *error = tr("The tag has no %1 region.").arg(regionName(region));
        return false;
    }
    if (section.size() > MaxRegion) {
        //: %1 = region, %2 = bytes needed
        *error = tr("The %1 data needs %2 bytes; a section may have at most 512 (specification "
                    "3.1).").arg(regionName(region)).arg(section.size());
        return false;
    }
    if (section.size() > a.size) {
        //: %1 = region, %2 = bytes needed, %3 = bytes of the region
        *error = tr("The %1 data needs %2 bytes; its region on the tag has %3.")
                     .arg(regionName(region))
                     .arg(section.size())
                     .arg(a.size);
        return false;
    }
    data->replace(start, a.size, section + QByteArray(a.size - section.size(), '\0'));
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

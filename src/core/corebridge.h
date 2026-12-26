#ifndef COREBRIDGE_H
#define COREBRIDGE_H

#include "frontend.h"
#include "protocol.h"

#include <OmniSpoolCore.h>
#include <OscReaderJson.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMessageAuthenticationCode>
#include <QString>
#include <QStringDecoder>
#include <QStringList>
#include <QVariant>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

// Qt types to OmniSpoolCore and back
namespace corebridge {

inline osc::Bytes toBytes(const QByteArray &data)
{
    return osc::Bytes(data.constData(), size_t(data.size()));
}

inline QByteArray toQByteArray(const osc::Bytes &bytes)
{
    return QByteArray(bytes.data(), qsizetype(bytes.size()));
}

// Null when empty, as QByteArray::fromHex gave it
inline QByteArray orNullBytes(const osc::Bytes &bytes)
{
    return bytes.empty() ? QByteArray() : toQByteArray(bytes);
}

// UTF-8; lone surrogates become U+FFFD, not dropped
inline std::string toStd(const QString &text)
{
    if (text.isValidUtf16())
        return text.toStdString();
    QString fixed = text;
    for (qsizetype i = 0; i < fixed.size(); ++i) {
        if (fixed.at(i).isHighSurrogate() && i + 1 < fixed.size() && fixed.at(i + 1).isLowSurrogate())
            ++i;
        else if (fixed.at(i).isSurrogate())
            fixed[i] = QChar::ReplacementCharacter;
    }
    return fixed.toStdString();
}

// UTF-8 to QString; a leading U+FEFF stays
inline QString fromStd(const std::string &text)
{
    QStringDecoder decode(QStringDecoder::Utf8, QStringConverter::Flag::ConvertInitialBom);
    return decode(QByteArrayView(text.data(), qsizetype(text.size())));
}

// The app's translations, for osc::Text
inline std::string translate(const char *context, const char *source)
{
    return toStd(QCoreApplication::translate(context, source));
}

// Translated with the app's translations, then filled
inline QString toQString(const osc::Text &text)
{
    return fromStd(text.render(translate));
}

// Text that is already translated
inline osc::Text shown(const QString &text)
{
    return text.isEmpty() ? osc::Text() : osc::Text("", "%1").arg(toStd(text));
}

inline std::vector<osc::Text> shown(const QStringList &texts)
{
    std::vector<osc::Text> out;
    for (const QString &text : texts)
        out.push_back(shown(text));
    return out;
}

// Null when empty, as before returned {}
inline QString orNull(const std::string &text)
{
    return text.empty() ? QString() : fromStd(text);
}

inline QString orNull(const osc::Text &text)
{
    return text.isEmpty() ? QString() : toQString(text);
}

inline std::vector<std::string> toStrings(const QStringList &list)
{
    std::vector<std::string> out;
    out.reserve(size_t(list.size()));
    for (const QString &s : list)
        out.push_back(toStd(s));
    return out;
}

inline QStringList toQStringList(const std::vector<std::string> &list)
{
    QStringList out;
    out.reserve(qsizetype(list.size()));
    for (const std::string &s : list)
        out.append(fromStd(s));
    return out;
}

inline QStringList toQStringList(const std::vector<osc::Text> &list)
{
    QStringList out;
    out.reserve(qsizetype(list.size()));
    for (const osc::Text &t : list)
        out.append(toQString(t));
    return out;
}

// Strings, numbers, booleans as QJsonValue gives them
inline osc::JsonObject toJsonObject(const QJsonObject &object)
{
    osc::JsonObject out;
    for (auto it = object.begin(); it != object.end(); ++it) {
        osc::JsonValue v;
        if (it.value().isString()) {
            v.kind = osc::JsonValue::Kind::String;
            v.text = toStd(it.value().toString());
        } else if (it.value().isDouble()) {
            v.kind = osc::JsonValue::Kind::Number;
            v.text = toStd(it.value().toVariant().toString());
        } else if (it.value().isBool()) {
            v.kind = osc::JsonValue::Kind::Bool;
            v.text = it.value().toBool() ? "true" : "false";
        } else {
            v.kind = osc::JsonValue::Kind::Other;
        }
        out.emplace_back(toStd(it.key()), std::move(v));
    }
    return out;
}

// Back to Qt: strings, integers, numbers, booleans
inline QJsonObject toQJsonObject(const osc::JsonObject &object)
{
    QJsonObject out;
    for (const auto &[key, v] : object) {
        const QString k = fromStd(key);
        if (v.kind == osc::JsonValue::Kind::String) {
            out.insert(k, fromStd(v.text));
        } else if (v.kind == osc::JsonValue::Kind::Bool) {
            out.insert(k, v.text == "true");
        } else if (v.kind == osc::JsonValue::Kind::Number) {
            bool whole = false;
            const qint64 n = QByteArray::fromStdString(v.text).toLongLong(&whole);
            out.insert(k, whole ? QJsonValue(n) : QJsonValue(QByteArray::fromStdString(v.text).toDouble()));
        }
    }
    return out;
}

// Question of a flow, translated
inline Question toQuestion(const osc::Question &q)
{
    const Question::Kind kind = q.kind == osc::Question::Kind::Warning ? Question::Kind::Warning
                                                                       : Question::Kind::Question;
    return {fromStd(q.id), kind, toQString(q.title), toQString(q.text), orNull(q.acceptText), orNull(q.checkText)};
}

// JSON parser hook for OmniSpoolCore
inline bool parseJsonObject(const osc::Bytes &json, osc::JsonObject *object)
{
    const QJsonDocument doc = QJsonDocument::fromJson(toQByteArray(json));
    if (!doc.isObject())
        return false;
    *object = toJsonObject(doc.object());
    return true;
}

// For the Osc...Json.h templates
class Value
{
public:
    explicit Value(QJsonValue value) : m_value(std::move(value)) {}

    bool isAbsent() const { return m_value.isUndefined() || m_value.isNull(); }
    bool isObject() const { return m_value.isObject(); }
    bool isArray() const { return m_value.isArray(); }
    bool isString() const { return m_value.isString(); }
    bool isNumber() const { return m_value.isDouble(); }
    bool isBool() const { return m_value.isBool(); }
    Value at(const char *key) const { return Value(m_value[QLatin1StringView(key)]); }
    std::string text() const { return toStd(m_value.toString()); }
    double number() const { return m_value.toDouble(); }
    bool boolean() const { return m_value.toBool(); }
    osc::JsonObject flat() const { return toJsonObject(m_value.toObject()); }
    template <typename Each>
    bool each(Each each) const
    {
        const QJsonArray values = m_value.toArray();
        return std::all_of(values.begin(), values.end(), [&each](const QJsonValue &v) { return each(Value(v)); });
    }
    template <typename Use>
    void members(Use use) const
    {
        const QJsonObject object = m_value.toObject();
        for (auto it = object.begin(); it != object.end(); ++it)
            use(toStd(it.key()), Value(it.value()));
    }

private:
    QJsonValue m_value;
};

// Reader reply with its lists
inline osc::Reply toReply(const QJsonObject &message)
{
    return osc::json::readReply(Value(message));
}

// Finished reply of osc::Splitter, translated
inline QJsonObject toQJsonObject(const osc::Reply &reply, const osc::Text &error)
{
    QJsonObject out = toQJsonObject(reply.message);
    if (!error.isEmpty())
        out.insert(proto::str(SP_KEY_ERROR), toQString(error));
    if (!reply.tags.empty()) {
        QJsonArray tags;
        for (const osc::JsonObject &tag : reply.tags)
            tags.append(toQJsonObject(tag));
        out.insert(proto::str(SP_KEY_TAGS), tags);
    }
    if (reply.hasMagic)
        out.insert(proto::str(SP_KEY_MAGIC), QJsonArray::fromStringList(toQStringList(reply.magic)));
    if (!reply.blocks.empty())
        out.insert(QLatin1StringView(osc::KeyBlocks), QJsonArray::fromStringList(toQStringList(reply.blocks)));
    return out;
}

// HMAC-SHA256 hook for OmniSpoolCore
inline osc::Bytes hmacSha256(const osc::Bytes &key, const osc::Bytes &message)
{
    return toBytes(QMessageAuthenticationCode::hash(toQByteArray(message), toQByteArray(key),
                                                    QCryptographicHash::Sha256));
}

} // namespace corebridge

#endif // COREBRIDGE_H

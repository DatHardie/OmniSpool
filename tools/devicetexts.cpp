#include "devicetexts.h"

#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QXmlStreamReader>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace devicetexts {

namespace {

bool onDevice(const QString &location)
{
    return location.contains("firmware/libraries/OmniSpoolCore/"_L1)
        || location.contains("firmware/libraries/OmniSpoolDevice/"_L1);
}

// C string literal; octal escapes always end
QByteArray literal(const QByteArray &text)
{
    QByteArray out = "\"";
    char last = 0;
    for (const char c : text) {
        const auto u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\' || (c == '?' && last == '?')) // ?? starts a trigraph
            out += '\\' + QByteArray(1, c);
        else if (c == '\n')
            out += "\\n";
        else if (u < 0x20 || u >= 0x7F)
            out += '\\' + QByteArray::number(u, 8).rightJustified(3, '0');
        else
            out += c;
        last = c;
    }
    return out + '"';
}

} // namespace

QList<Entry> read(const QString &tsFile, QString *error)
{
    error->clear();
    QFile file(tsFile);
    if (!file.open(QIODevice::ReadOnly)) {
        *error = u"cannot open %1"_s.arg(tsFile);
        return {};
    }
    QList<Entry> entries;
    QSet<QPair<QByteArray, QByteArray>> keys;
    QXmlStreamReader xml(&file);
    if (xml.readNextStartElement() && xml.name() != "TS"_L1)
        xml.raiseError(u"not a .ts file"_s);
    while (!xml.hasError() && xml.readNextStartElement()) {
        if (xml.name() != "context"_L1) {
            xml.skipCurrentElement();
            continue;
        }
        QByteArray context;
        while (xml.readNextStartElement()) {
            if (xml.name() == "name"_L1) {
                context = xml.readElementText().toUtf8();
                continue;
            }
            if (xml.name() != "message"_L1) {
                xml.skipCurrentElement();
                continue;
            }
            const bool numerus = xml.attributes().value("numerus"_L1) == "yes"_L1;
            bool device = false, finished = false, hasComment = false;
            QString source, translation;
            while (xml.readNextStartElement()) {
                const auto child = xml.name();
                if (child == "location"_L1) {
                    device = device || onDevice(xml.attributes().value("filename"_L1).toString());
                    xml.skipCurrentElement();
                } else if (child == "source"_L1) {
                    source = xml.readElementText();
                } else if (child == "comment"_L1) {
                    hasComment = !xml.readElementText().isEmpty();
                } else if (child == "translation"_L1) {
                    finished = xml.attributes().value("type"_L1).isEmpty();
                    if (numerus)
                        xml.skipCurrentElement();
                    else
                        translation = xml.readElementText();
                } else {
                    xml.skipCurrentElement();
                }
            }
            if (xml.hasError() || !device)
                continue;
            if (numerus || hasComment) {
                *error = u"%1 \"%2\": plural forms and comments are not supported on the device"_s
                             .arg(QString::fromUtf8(context), source);
                return {};
            }
            if (!finished || translation.isEmpty())
                continue; // shown in English
            Entry e{context, source.toUtf8(), translation.toUtf8()};
            if (keys.contains({e.context, e.source})) {
                *error = u"%1 \"%2\" appears twice"_s.arg(QString::fromUtf8(context), source);
                return {};
            }
            keys.insert({e.context, e.source});
            entries.append(e);
        }
    }
    while (!xml.hasError() && !xml.atEnd())
        xml.readNext(); // reports a truncated file
    if (xml.hasError()) {
        *error = u"%1:%2: %3"_s.arg(tsFile).arg(xml.lineNumber()).arg(xml.errorString());
        return {};
    }
    // Byte order as strcmp on the device
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.context != b.context ? a.context < b.context : a.source < b.source;
    });
    return entries;
}

QByteArray generate(const QString &tsFile, const char *table, QString *error)
{
    const QList<Entry> entries = read(tsFile, error);
    if (!error->isEmpty())
        return {};
    if (entries.isEmpty()) {
        *error = u"%1 has no translated device texts"_s.arg(tsFile);
        return {};
    }
    QByteArray out = "// Generated from " + QFileInfo(tsFile).fileName().toUtf8()
                     + " by update_device_texts, do not edit\n"
                       "#include \"OsdTexts.h\"\n\n"
                       "namespace osd::texts {\n\n"
                       "const Entry "
                     + table + "[] = {\n";
    for (const Entry &e : entries)
        out += "    {" + literal(e.context) + ", " + literal(e.source) + ", " + literal(e.translation)
               + "},\n";
    out += "};\nconst std::size_t " + QByteArray(table) + "Count = sizeof " + table + " / sizeof "
           + table + "[0];\n\n} // namespace osd::texts\n";
    return out;
}

} // namespace devicetexts

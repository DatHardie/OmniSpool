#include "devicetexts.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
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

// C string literal content, common escapes only
QByteArray unescape(const QByteArray &in)
{
    QByteArray out;
    for (qsizetype i = 0; i < in.size(); ++i) {
        if (in[i] != '\\' || i + 1 == in.size()) {
            out += in[i];
            continue;
        }
        const char c = in[++i];
        if (c >= '0' && c <= '7') {
            int v = 0, n = 0;
            for (; n < 3 && i < in.size() && in[i] >= '0' && in[i] <= '7'; ++n, ++i)
                v = v * 8 + (in[i] - '0');
            --i;
            out += char(v);
        } else {
            out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
        }
    }
    return out;
}

// Feature guard per line, by end offset
struct Line
{
    qsizetype end;
    QByteArray guard;
};

QList<Line> guards(const QString &text, QString *error)
{
    static const QRegularExpression directive(uR"(^\s*#\s*(if|ifdef|ifndef|else|elif|endif)\b\s*(\w*)\s*(.*))"_s);
    QList<Line> lines;
    QList<QByteArray> open; // feature, or empty for another condition
    qsizetype at = 0, number = 0;
    while (at < text.size()) {
        qsizetype end = text.indexOf(u'\n', at);
        end = end < 0 ? text.size() : end + 1;
        ++number;
        const auto m = directive.matchView(QStringView(text).mid(at, end - at));
        const QStringView word = m.capturedView(1);
        if (word == u"endif") {
            if (open.isEmpty()) {
                *error = u"line %1: #endif without #if"_s.arg(number);
                return {};
            }
            open.removeLast();
        } else if (word == u"else" || word == u"elif") {
            if (!open.isEmpty())
                open.last().clear(); // the other branch is built without it
        } else if (m.hasMatch()) {
            // Only "#if OSC_FEATURE_X" alone counts
            const QStringView name = m.capturedView(2), rest = m.capturedView(3);
            const bool feature = word == u"if" && name.startsWith(u"OSC_FEATURE_")
                                 && (rest.isEmpty() || rest.startsWith(u"//"));
            open.append(feature ? name.toUtf8() : QByteArray());
        }
        QByteArrayList features;
        for (const QByteArray &f : open) {
            if (!f.isEmpty() && !features.contains(f))
                features.append(f);
        }
        lines.append({end, features.join(" && ")});
        at = end;
    }
    if (!open.isEmpty()) {
        *error = u"#if without #endif"_s;
        return {};
    }
    return lines;
}

} // namespace

QList<Use> scan(const QByteArray &code, QString *error)
{
    static const char StepFeature[] = "OSC_FEATURE_STEP_TEXTS";
    static const QRegularExpression call(
        uR"re(OSC_(TR|STEP)\(\s*"((?:[^"\\]|\\.)*)"\s*,((?:\s*"(?:[^"\\]|\\.)*")+)\s*\))re"_s);
    static const QRegularExpression piece(uR"re("((?:[^"\\]|\\.)*)")re"_s);
    error->clear();
    const QString text = QString::fromUtf8(code);
    const QList<Line> lines = guards(text, error);
    QList<Use> uses;
    qsizetype line = 0;
    for (auto m = call.globalMatch(text); error->isEmpty() && m.hasNext();) {
        const auto match = m.next();
        while (line < lines.size() && lines[line].end <= match.capturedStart())
            ++line;
        QByteArray source;
        for (auto p = piece.globalMatch(match.captured(3)); p.hasNext();)
            source += unescape(p.next().captured(1).toUtf8());
        QByteArray guard = line < lines.size() ? lines[line].guard : QByteArray();
        // OSC_STEP is empty without its feature
        if (match.capturedView(1) == u"STEP" && !guard.split(' ').contains(StepFeature))
            guard += (guard.isEmpty() ? "" : " && ") + QByteArray(StepFeature);
        uses.append({unescape(match.captured(2).toUtf8()), source, guard});
    }
    return uses;
}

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
    QSet<QString> sources; // files with device texts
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
                    const QString name = xml.attributes().value("filename"_L1).toString();
                    if (onDevice(name)) {
                        device = true;
                        sources.insert(name);
                    }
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
            Entry e{context, source.toUtf8(), translation.toUtf8(), {}};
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
    // Left out only with all its uses
    QHash<QPair<QByteArray, QByteArray>, QSet<QByteArray>> guards;
    // All library files: locations may be stale
    QSet<QString> folders;
    for (const QString &name : std::as_const(sources)) {
        for (const QLatin1StringView library : {"/OmniSpoolCore/"_L1, "/OmniSpoolDevice/"_L1}) {
            if (const qsizetype at = name.indexOf(library); at >= 0)
                folders.insert(QFileInfo(tsFile).dir().filePath(name.left(at + library.size())));
        }
    }
    QStringList files;
    for (const QString &folder : std::as_const(folders)) {
        QDirIterator it(folder, {u"*.cpp"_s, u"*.h"_s, u"*.inc"_s}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext())
            files << it.next();
    }
    files.sort();
    for (const QString &name : std::as_const(files)) {
        QFile code(name);
        if (!code.open(QIODevice::ReadOnly)) {
            *error = u"cannot open %1"_s.arg(QFileInfo(tsFile).dir().relativeFilePath(name));
            return {};
        }
        const QList<Use> uses = scan(code.readAll(), error);
        if (!error->isEmpty()) {
            *error = QFileInfo(tsFile).dir().relativeFilePath(name) + u": "_s + *error;
            return {};
        }
        for (const Use &use : uses)
            guards[{use.context, use.source}].insert(use.guard);
    }
    for (Entry &e : entries) {
        QByteArrayList all = guards.value({e.context, e.source}).values();
        if (all.isEmpty() || all.contains(QByteArray()))
            continue;
        std::sort(all.begin(), all.end());
        e.guard = all.size() == 1 ? all.first() : '(' + all.join(") || (") + ')';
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
                       "#include <OscFeatures.h>\n\n"
                       "namespace osd::texts {\n\n"
                       "const Entry "
                     + table + "[] = {\n";
    QByteArray guard;
    for (const Entry &e : entries) {
        if (e.guard != guard) {
            out += guard.isEmpty() ? QByteArray() : "#endif\n"_ba;
            out += e.guard.isEmpty() ? QByteArray() : "#if " + e.guard + '\n';
            guard = e.guard;
        }
        out += "    {" + literal(e.context) + ", " + literal(e.source) + ", " + literal(e.translation)
               + "},\n";
    }
    out += guard.isEmpty() ? QByteArray() : "#endif\n"_ba;
    out += "};\nconst std::size_t " + QByteArray(table) + "Count = sizeof " + table + " / sizeof "
           + table + "[0];\n\n} // namespace osd::texts\n";
    return out;
}

} // namespace devicetexts

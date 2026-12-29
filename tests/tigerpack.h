#ifndef TIGERPACK_H
#define TIGERPACK_H

#include <QByteArray>
#include <QFile>
#include <QList>
#include <QString>

#include <utility>

// TigerTag in branch "data", as tools/pack_data.py packs it
namespace tigerpack {

using Files = QList<std::pair<QByteArray, QByteArray>>;

// tests/tigertag/expected in this order
inline Files files(const QString &folder)
{
    Files out;
    for (const char *name : {"1.tsv", "2.tsv", "index.tsv"}) {
        QFile f(folder + QLatin1Char('/') + QLatin1String(name));
        if (!f.open(QIODevice::ReadOnly))
            qFatal("not readable: %s", qPrintable(f.fileName()));
        out.append({name, f.readAll()});
    }
    return out;
}

inline QByteArray build(const Files &files, const QByteArray &date = "2026-01-02T03:04:05Z")
{
    QByteArray out = "OSTIGER1" + date;
    for (const auto &[name, content] : files)
        out += name + '\t' + QByteArray::number(content.size()) + '\n' + content;
    return out;
}

} // namespace tigerpack

#endif // TIGERPACK_H

#ifndef BAMBUPACK_H
#define BAMBUPACK_H

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QtEndian>

#include <algorithm>

// A collection file as tools/parsers/bambu.py writes it
namespace bambupack {

struct Dump
{
    QString material, variant, uid;
    QByteArray data; // empty: only listed
};

inline QByteArray build(QList<Dump> dumps, const QByteArray &date = "2026-01-02T03:04:05Z")
{
    std::stable_sort(dumps.begin(), dumps.end(), [](const Dump &a, const Dump &b) { return a.uid < b.uid; });
    QJsonObject materials;
    QByteArray content;
    quint32 count = 0;
    for (const Dump &d : std::as_const(dumps)) {
        QJsonObject variants = materials.value(d.material).toObject();
        QJsonArray uids = variants.value(d.variant).toArray();
        uids.append(d.uid);
        variants[d.variant] = uids;
        materials[d.material] = variants;
        if (d.data.isEmpty())
            continue;
        content += QByteArray::fromHex(d.uid.toLatin1()) + d.data.sliced(4);
        ++count;
    }
    const QByteArray index =
        QJsonDocument(QJsonObject{{QStringLiteral("materials"), materials}}).toJson(QJsonDocument::Compact);
    const auto number = [](quint32 n) {
        QByteArray out(4, '\0');
        qToLittleEndian(n, out.data());
        return out;
    };
    return "OSBAMBU1" + date + number(quint32(index.size())) + number(count) + index + content;
}

inline bool write(const QString &path, const QList<Dump> &dumps, const QByteArray &date = "2026-01-02T03:04:05Z")
{
    const QByteArray pack = build(dumps, date);
    QFile f(path);
    return QDir().mkpath(QFileInfo(path).absolutePath()) && f.open(QIODevice::WriteOnly)
           && f.write(pack) == pack.size();
}

} // namespace bambupack

#endif // BAMBUPACK_H

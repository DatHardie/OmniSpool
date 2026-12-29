#ifndef FAKEARCHIVE_H
#define FAKEARCHIVE_H

#include <QByteArray>
#include <QDirIterator>
#include <QFile>
#include <QMap>
#include <QString>

// Archive of a project as codeload.github.com sends it
class FakeArchive
{
public:
    qint64 time = 1767323045; // 2026-01-02T03:04:05Z
    QByteArray commit = "0123456789abcdef0123456789abcdef01234567";
    QByteArray folder = "Project-main/";
    // Git's order: a folder counts as "name/"
    QMap<QByteArray, QByteArray> files;

    FakeArchive() = default;
    explicit FakeArchive(const QString &dir)
    {
        QDirIterator it(dir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile f(it.next());
            if (!f.open(QIODevice::ReadOnly))
                qFatal("not readable: %s", qPrintable(f.fileName()));
            files.insert(QDir(dir).relativeFilePath(f.fileName()).toUtf8(), f.readAll());
        }
    }

    QByteArray tar() const
    {
        QByteArray out = entry("pax_global_header", 'g', pax("comment", commit)) + entry(folder, '5');
        for (auto it = files.begin(); it != files.end(); ++it) {
            const QByteArray path = folder + it.key();
            if (path.size() > 100)
                out += entry("0123.paxheader", 'x', pax("path", path)) + entry("0123.data", '0', it.value());
            else
                out += entry(path, '0', it.value());
        }
        return out + end();
    }
    static QByteArray end() { return QByteArray(1024, '\0'); }

    // '0' file, '2' link, '5' folder, 'x'/'g' pax
    QByteArray entry(const QByteArray &path, char type, const QByteArray &content = {}) const
    {
        const auto octal = [](qint64 n, int digits) { return QByteArray::number(n, 8).rightJustified(digits, '0') + '\0'; };
        QByteArray head(512, '\0');
        head.replace(0, path.size(), path);
        head.replace(100, 8, octal(0664, 7));
        head.replace(108, 8, octal(0, 7));
        head.replace(116, 8, octal(0, 7));
        head.replace(124, 12, octal(content.size(), 11));
        head.replace(136, 12, octal(time, 11));
        head.replace(148, 8, QByteArray(8, ' '));
        head[156] = type;
        head.replace(257, 8, QByteArray("ustar\00000", 8));
        qint64 sum = 0;
        for (const char c : std::as_const(head))
            sum += uchar(c);
        head.replace(148, 8, octal(sum, 7));
        return head + content + QByteArray((512 - content.size() % 512) % 512, '\0');
    }

    static QByteArray pax(const QByteArray &key, const QByteArray &value)
    {
        const QByteArray line = ' ' + key + '=' + value + '\n';
        qsizetype size = line.size();
        while (QByteArray::number(size).size() + line.size() != size)
            size = QByteArray::number(size).size() + line.size();
        return QByteArray::number(size) + line;
    }

    // Its check sum stays 0, nobody reads it
    static QByteArray gzip(const QByteArray &data)
    {
        return QByteArray("\x1F\x8B\x08\0\0\0\0\0\0\x03", 10) + qCompress(data).sliced(6).chopped(4) + QByteArray(8, '\0');
    }
};

#endif // FAKEARCHIVE_H

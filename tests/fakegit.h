#ifndef FAKEGIT_H
#define FAKEGIT_H

#include "fakearchive.h"

#include <QByteArray>
#include <QByteArrayList>
#include <QCryptographicHash>
#include <QMap>
#include <QStringList>

// A project as github.com serves it, made up
// gitprotocol-v2, gitprotocol-pack, gitformat-pack of git-scm.com
class FakeGit
{
public:
    enum Type { Commit = 1, Tree = 2, Blob = 3, Delta = 7 };

    QMap<QByteArray, QByteArray> files; // of branch main
    qint64 time = 1767323045;           // 2026-01-02T03:04:05Z

    // How the server behaves
    int piece = 1000;         // of a side band packet
    bool blobDeltas = false;  // all but the first
    bool treeDeltas = false;  // the last one, if several
    bool reversed = false;    // order of the objects
    QByteArray lost;          // an id it never sends
    QByteArray wrong;         // an id it sends with other content
    QByteArrayList asked;     // ids of blobs, since the last clear()
    int requests = 0, trees = 0; // trees: sent
    static inline int level = -1; // of zlib; 0: stored blocks
    QMap<QByteArray, QMap<QByteArray, QByteArray>> versions; // files by commit

    // Hex; stores all objects
    QByteArray commit()
    {
        const QByteArray who = "Someone <someone@example.org> " + QByteArray::number(time) + " +0100";
        const QByteArray id = keep(Commit, "tree " + tree({}) + "\nauthor Other <other@example.org> 1 +0000\ncommitter " + who + "\n\nMade up\n");
        versions.insert(id, files);
        return id;
    }

    // To a POST; empty: not understood
    QByteArray answer(const QByteArray &body)
    {
        ++requests;
        const QByteArray main = commit();
        const QByteArrayList lines = linesOf(body);
        if (lines.contains("command=ls-refs"))
            return packet(main + " refs/heads/main\n") + packet(main + " refs/heads/main-other\n") + "0000";
        if (!lines.contains("command=fetch") || !lines.contains("done"))
            return {};
        QByteArrayList ids;
        for (const QByteArray &line : lines) {
            if (line.startsWith("want ") && !add(line.sliced(5), lines.contains("filter blob:none"), &ids))
                return packet("ERR upload-pack: not our ref " + line.sliced(5));
        }
        ids.removeAll(lost);
        return "000dpackfile\n" + sideBand(pack(ids)) + "0000";
    }

    QByteArray archive() const
    {
        FakeArchive archive;
        archive.time = time;
        archive.commit = const_cast<FakeGit *>(this)->commit();
        archive.files = files;
        return archive.tar();
    }

    static QByteArray idOf(Type type, const QByteArray &content)
    {
        static const char *const names[] = {"", "commit", "tree", "blob"};
        const QByteArray head = names[type] + (' ' + QByteArray::number(content.size()));
        return QCryptographicHash::hash(head + '\0' + content, QCryptographicHash::Sha1).toHex();
    }
    static QByteArray packet(const QByteArray &text)
    {
        return QByteArray::number(text.size() + 4, 16).rightJustified(4, '0') + text;
    }
    // Type and size, 7 bits each
    static QByteArray objectHead(int type, quint64 size)
    {
        QByteArray out(1, char(type << 4 | int(size & 15)));
        for (size >>= 4; size > 0; size >>= 7) {
            out.back() = char(out.back() | 0x80);
            out += char(size & 127);
        }
        return out;
    }
    static QByteArray packHead(quint32 objects)
    {
        QByteArray out("PACK\0\0\0\2", 8);
        for (int shift = 24; shift >= 0; shift -= 8)
            out += char(objects >> shift & 0xFF);
        return out;
    }
    static QByteArray zlib(const QByteArray &data)
    {
        // Qt makes no stream of nothing
        return data.isEmpty() ? QByteArray("\x78\x9C\x03\0\0\0\0\x01", 8) : qCompress(data, level).sliced(4);
    }

    QByteArray sideBand(const QByteArray &pack) const
    {
        QByteArray out = packet("\x02" "Counting objects\n");
        for (qsizetype at = 0; at < pack.size(); at += piece)
            out += packet('\x01' + pack.mid(at, piece));
        return out;
    }

    // Copies the start of base, adds the rest
    static QByteArray delta(const QByteArray &base, const QByteArray &content)
    {
        qsizetype same = 0;
        while (same < base.size() && same < content.size() && same < 0xFFFF && base[same] == content[same])
            ++same;
        QByteArray out = number(base.size()) + number(content.size());
        if (same > 0)
            out += QByteArray("\xB0", 1) + char(same & 0xFF) + char(same >> 8); // from 0
        for (qsizetype at = same; at < content.size(); at += 100) {
            const QByteArray piece = content.mid(at, 100);
            out += char(piece.size()) + piece;
        }
        return out;
    }

private:
    struct Object
    {
        Type type = Blob;
        QByteArray content;
    };

    static QByteArray number(qsizetype value)
    {
        QByteArray out;
        for (; value > 127; value >>= 7)
            out += char(value & 127 | 128);
        return out + char(value);
    }

    static QByteArrayList linesOf(QByteArray body)
    {
        QByteArrayList lines;
        while (body.size() >= 4) {
            const int size = body.first(4).toInt(nullptr, 16);
            if (size > 4)
                lines << body.sliced(4, size - 4).trimmed();
            body.remove(0, qMax(size, 4));
        }
        return lines;
    }

    QByteArray keep(Type type, const QByteArray &content)
    {
        const QByteArray id = idOf(type, content);
        m_objects.insert(id, {type, content});
        return id;
    }

    // Of a folder "a/b/", with all below
    QByteArray tree(const QByteArray &folder)
    {
        QMap<QByteArray, QByteArray> entries; // by git's order
        for (auto it = files.lowerBound(folder); it != files.end() && it.key().startsWith(folder); ++it) {
            const QByteArray name = it.key().sliced(folder.size());
            const qsizetype slash = name.indexOf('/');
            if (slash < 0)
                entries.insert(name, "100644 " + name + '\0' + QByteArray::fromHex(keep(Blob, it.value())));
            else if (const QByteArray below = name.first(slash + 1); !entries.contains(below))
                entries.insert(below, "40000 " + name.first(slash) + '\0' + QByteArray::fromHex(tree(folder + below)));
        }
        return keep(Tree, entries.values().join());
    }

    bool add(const QByteArray &id, bool allTrees, QByteArrayList *ids)
    {
        if (!m_objects.contains(id))
            return false;
        const Object object = m_objects.value(id);
        if (!ids->contains(id))
            *ids << id;
        asked << (object.type == Blob ? QByteArrayList{id} : QByteArrayList());
        if (!allTrees)
            return true;
        if (object.type == Commit)
            return add(object.content.sliced(5, 40), true, ids);
        for (qsizetype at = 0; at < object.content.size();) {
            const qsizetype end = object.content.indexOf('\0', at);
            if (object.content.sliced(at).startsWith("40000 ") && !add(object.content.sliced(end + 1, 20).toHex(), true, ids))
                return false;
            at = end + 21;
        }
        return true;
    }

    QByteArray pack(QByteArrayList ids)
    {
        if (reversed)
            std::reverse(ids.begin(), ids.end());
        QByteArray out = packHead(quint32(ids.size()));
        for (qsizetype i = 0; i < ids.size(); ++i) {
            Object object = m_objects.value(ids[i]);
            if (ids[i] == wrong)
                object.content.replace(0, 1, "?");
            trees += object.type == Tree;
            const QByteArray before = i > 0 ? ids[i - 1] : QByteArray();
            const bool same = i > 0 && m_objects.value(before).type == object.type;
            if (same && (object.type == Blob ? blobDeltas : treeDeltas && i == ids.size() - 1)) {
                const QByteArray changes = delta(m_objects.value(before).content, object.content);
                out += objectHead(Delta, quint64(changes.size())) + QByteArray::fromHex(before) + zlib(changes);
            } else {
                out += objectHead(object.type, quint64(object.content.size())) + zlib(object.content);
            }
        }
        return out + QCryptographicHash::hash(out, QCryptographicHash::Sha1);
    }

    QMap<QByteArray, Object> m_objects; // of all versions
};

#endif // FAKEGIT_H

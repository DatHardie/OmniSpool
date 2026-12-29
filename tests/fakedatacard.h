#ifndef FAKEDATACARD_H
#define FAKEDATACARD_H

#include "core/corebridge.h"
#include "core/protocol.h"

#include <OscDatabase.h>
#include <OscOriginals.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QtEndian>

#include <utility>

// Card of a display, takes data as OsdDataInbox
class FakeDataCard
{
public:
    QMap<QString, QByteArray> files;
    QStringList saved;     // in this order
    bool there = true;
    bool full = false;     // from the first block on
    bool busy = false;
    bool damaged = false;  // nothing passes the check
    int maxLine = 4236;
    int wrongOffset = -1;  // answered to every block
    QSet<int> lost, garbled, replyLost; // blocks, counted from 1
    int blocks = 0, starts = 0, stops = 0;
    QJsonArray unused; // tag types off the start screen

    // Empty: no answer
    QJsonObject handle(const QJsonObject &request)
    {
        namespace database = osc::database;
        if (request.value(u"cmd").toString() == u"dataget") {
            if (!there)
                return fail(SP_ERR_NO_STORAGE);
            QJsonObject out = ok();
            for (const database::Kind kind : database::Kinds)
                out.insert(QLatin1StringView(database::name(kind)), corebridge::fromStd(dateOf(kind)));
            if (!unused.isEmpty())
                out.insert(QStringLiteral("unused"), unused);
            return out;
        }
        if (!request.contains(u"data"))
            return start(request);
        ++blocks;
        if (lost.contains(blocks))
            return {};
        if (garbled.contains(blocks))
            return fail(SP_ERR_INVALID_JSON);
        if (m_name.isEmpty())
            return fail(SP_ERR_INVALID_ARGUMENT);
        const QByteArray block = QByteArray::fromHex(request.value(u"data").toString().toLatin1());
        if (full)
            return end(SP_ERR_WRITE_FAILED);
        if (request.value(u"offset").toInt(-1) == m_got.size()) {
            if (block.isEmpty() || block.size() > 2048 || block.size() > m_packed - m_got.size())
                return fail(SP_ERR_INVALID_ARGUMENT);
            m_got += block;
        }
        const qsizetype offset = wrongOffset >= 0 ? wrongOffset : m_got.size();
        if (m_got.size() == m_packed) {
            QByteArray hint(4, '\0');
            qToBigEndian(quint32(m_size), hint.data());
            const QByteArray data = qUncompress(hint + m_got);
            if (damaged || data.size() != m_size
                || QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() != m_sha256)
                return end(SP_ERR_VERIFY_FAILED);
            saved << m_name;
            files.insert(std::exchange(m_name, {}), data);
        }
        if (replyLost.contains(blocks))
            return {};
        QJsonObject out = ok();
        out.insert(u"offset", offset);
        return out;
    }

    // Those of both files, as OsdDatabases reads them
    osc::originals::ReadPart reader() const
    {
        return [this](const std::string &name, std::size_t at, std::size_t size, osc::Bytes *out) {
            const QByteArray content = files.value(QString::fromStdString(name));
            if (at > std::size_t(content.size()) || size > std::size_t(content.size()) - at)
                return false;
            *out = content.sliced(qsizetype(at), qsizetype(size)).toStdString();
            return true;
        };
    }
    std::string dateOf(osc::database::Kind kind) const
    {
        osc::originals::Index index(kind, reader());
        return index.open() ? index.head().date : std::string();
    }

private:
    static QJsonObject ok() { return {{QStringLiteral("status"), QStringLiteral("ok")}}; }
    static QJsonObject fail(const char *code)
    {
        return {{QStringLiteral("status"), QStringLiteral("error")},
                {QStringLiteral("code"), QString(proto::str(code))},
                {QStringLiteral("message"), QStringLiteral("Test: ") + proto::str(code)}};
    }
    QJsonObject end(const char *code)
    {
        m_name.clear();
        return fail(code);
    }
    QJsonObject start(const QJsonObject &request)
    {
        m_name.clear();
        if (request.value(u"packed").toInt(-1) == 0) {
            ++stops;
            return ok();
        }
        ++starts;
        const QString name = request.value(u"name").toString();
        m_size = request.value(u"size").toInt();
        m_packed = request.value(u"packed").toInt();
        m_sha256 = request.value(u"sha256").toString().toLatin1();
        if (!osc::database::isDataFile(name.toStdString()) || m_size <= 0 || m_packed <= 0 || m_sha256.size() != 64)
            return fail(SP_ERR_INVALID_ARGUMENT);
        if (busy)
            return fail(SP_ERR_BUSY);
        if (!there)
            return fail(SP_ERR_NO_STORAGE);
        m_name = name;
        m_got.clear();
        QJsonObject out = ok();
        out.insert(u"offset", 0);
        out.insert(u"maxline", maxLine);
        return out;
    }

    QString m_name;
    int m_size = 0, m_packed = 0;
    QByteArray m_sha256, m_got;
};

#endif // FAKEDATACARD_H

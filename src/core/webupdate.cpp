#include "webupdate.h"

#include "corebridge.h"
#include "webfetch.h"

#include <OscInflate.h>
#include <OscOriginalsUpdate.h>

#include <QNetworkAccessManager>
#include <QTimer>
#include <QtEndian>

#include <utility>

using namespace Qt::StringLiterals;
namespace database = osc::database;
using Packed = database::Loader::Next::Packed;

namespace {

constexpr std::size_t Ahead = 15; // single files, besides the current one

// zlib stream; empty: damaged
QByteArray unpacked(const QByteArray &packed)
{
    // Qt wants the size first, as a hint
    QByteArray data(4, '\0');
    qToBigEndian(quint32(packed.size()) * 4, data.data());
    return packed.isEmpty() ? QByteArray() : qUncompress(data + packed);
}

} // namespace

WebUpdate::WebUpdate(QObject *parent)
    : DatabaseTransfer(parent)
    , m_network(new QNetworkAccessManager(this))
    , m_fetch(new WebFetch(m_network, this))
    , m_work(new QTimer(this))
{
    m_work->setSingleShot(true);
    connect(m_work, &QTimer::timeout, this, &WebUpdate::step);
}

WebUpdate::~WebUpdate()
{
    if (m_loader)
        m_loader->keep();
}

void WebUpdate::setServer(const QString &baseUrl, int timeoutMs)
{
    m_baseUrl = baseUrl;
    m_timeoutMs = timeoutMs;
}

QString WebUpdate::partName(Kind kind) const
{
    return QLatin1StringView(database::title(kind));
}

void WebUpdate::start(const QList<Kind> &kinds)
{
    if (isRunning())
        return;
    m_waiting = kinds;
    m_failures.clear();
    m_several = kinds.size() > 1;
    begin();
    next();
}

void WebUpdate::cancel()
{
    if (!isRunning())
        return;
    breakOff();
    failCancelled();
    end();
}

void WebUpdate::next()
{
    if (!isRunning())
        return; // ended by who heard of it
    if (m_waiting.isEmpty())
        end();
    else
        load(m_waiting.takeFirst());
}

void WebUpdate::load(Kind kind)
{
    m_kind = kind;
    beginPart(partName(kind));
    if (!isRunning())
        return;
    QString error;
    m_loader = newLoader(kind, &error);
    if (!m_loader)
        return done(false, u"save_failed"_s, error);
    run(m_loader->start());
}

void WebUpdate::run(const Loader::Next &next)
{
    using What = Loader::Next::Kind;
    if (next.total > 0)
        setProgress(qint64(next.done), qint64(next.total), qint64(next.work));
    if (!m_loader)
        return; // ended by who heard of it
    switch (next.kind) {
    case What::Fetch:
        return next.asSent ? fetchSingles(next) : fetch(next);
    case What::Work:
        return m_work->start(); // cancel() comes in between
    case What::Failed:
        return done(false, corebridge::fromStd(next.code), corebridge::toQString(next.message));
    case What::Finished:
        break;
    }
    const bool changed = m_loader->changed();
    done(changed, {}, ended(m_kind, *m_loader));
}

QNetworkRequest WebUpdate::request(const Loader::Next &next, QString *address) const
{
    QString url = corebridge::fromStd(next.url);
    if (!m_baseUrl.isEmpty()) {
        // The longer addresses first
        for (const char *source : {database::SourceUrl, database::ProjectsUrl, osc::tigerdb::SourceUrl,
                                   osc::originals::GitUrl, osc::originals::FilesUrl})
            url.replace(QLatin1StringView(source), m_baseUrl);
    }
    if (address)
        *address = url;
    QNetworkRequest request{QUrl(url)};
    if (!next.body.empty()) {
        for (const auto &header : database::GitHeaders)
            request.setRawHeader(header[0], header[1]);
    }
    if (next.asSent) // else Qt unpacks it
        request.setRawHeader("Accept-Encoding", "gzip");
    return request;
}

void WebUpdate::fetch(const Loader::Next &next)
{
    m_got = 0;
    m_packed.clear();
    m_gunzip = std::make_unique<osc::Inflate>([this](const char *data, std::size_t size) { return m_loader->data(data, size); });
    m_fetch->start(request(next), QByteArray::fromStdString(next.body), m_timeoutMs,
                   [this, next](const QByteArray &data) { return take(next, data); },
                   [this, next](const QString &code, const QString &message) {
                       if (!m_loader)
                           return;
                       if (!code.isEmpty())
                           return done(false, code, message);
                       if (next.packed == Packed::Zlib) {
                           const QByteArray data = unpacked(std::exchange(m_packed, {}));
                           m_loader->data(data.constData(), std::size_t(data.size()));
                       }
                       run(m_loader->fetched());
                   });
}

// This one, and some more meanwhile
void WebUpdate::fetchSingles(const Loader::Next &next)
{
    std::vector<Loader::Next> files = m_loader->ahead(Ahead);
    files.insert(files.begin(), next);
    m_single.clear();
    for (const Loader::Next &file : files) {
        QString address;
        const QNetworkRequest from = request(file, &address);
        if (m_single.isEmpty())
            m_single = address;
        if (m_singles.count(address))
            continue;
        Single &single = m_singles[address];
        single.fetch = std::make_unique<WebFetch>(m_network);
        single.fetch->start(from, {}, m_timeoutMs,
                            [&single](const QByteArray &data) {
                                single.content += data;
                                return std::size_t(single.content.size()) <= database::MaxFile;
                            },
                            [this, &single, address](const QString &code, const QString &message) {
                                single.ended = true;
                                single.code = code;
                                single.message = message;
                                if (address == m_single)
                                    m_work->start();
                            });
    }
    if (m_singles.at(m_single).ended)
        m_work->start();
}

void WebUpdate::step()
{
    if (const auto it = m_singles.find(std::exchange(m_single, {})); it != m_singles.end()) {
        const Single file = std::move(it->second);
        m_singles.erase(it);
        if (!file.code.isEmpty())
            return done(false, file.code, file.message);
        m_loader->data(file.content.constData(), std::size_t(file.content.size()));
    }
    run(m_loader->fetched());
}

// false: enough
bool WebUpdate::take(const Loader::Next &next, const QByteArray &data)
{
    const auto size = std::size_t(data.size());
    m_got += size;
    if (next.total > 0)
        setProgress(qint64(next.doneAt(m_got)), qint64(next.total), qint64(next.work));
    if (!m_loader)
        return false;
    if (next.packed == Packed::Gzip)
        return m_gunzip->feed(data.constData(), size);
    if (next.packed == Packed::None)
        return m_loader->data(data.constData(), size);
    // Unpacked at its end, so nothing comes halfway
    if (m_got > next.bytes) {
        m_packed.clear(); // not what was promised
        return false;
    }
    m_packed += data;
    return true;
}

void WebUpdate::done(bool changed, const QString &code, const QString &message)
{
    if (code.isEmpty()) {
        m_loader.reset();
        m_singles.clear();
        if (changed)
            m_result.changed << m_kind;
        if (!message.isEmpty())
            emit logMessage(message);
        return next();
    }
    breakOff();
    Failure failure{{m_kind}, code, m_several ? QLatin1StringView(database::title(m_kind)) + u": "_s + message : message};
    fail(failure.code, failure.message);
    // No connection: the others would fail, too
    if (code == "network"_L1 || code == "timeout"_L1)
        failure.kinds << std::exchange(m_waiting, {});
    m_failures << failure;
    next();
}

// The old data stays, with new TigerTag brands
void WebUpdate::breakOff()
{
    m_fetch->cancel();
    m_singles.clear();
    m_single.clear();
    m_work->stop();
    if (m_loader)
        m_loader->keep();
    m_loader.reset();
    brokenOff(m_kind);
}

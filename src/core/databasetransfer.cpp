#include "databasetransfer.h"

#include "corebridge.h"
#include "language.h"

#include <QLocale>

#include <algorithm>

using namespace Qt::StringLiterals;

DatabaseTransfer::DatabaseTransfer(QObject *parent)
    : QObject(parent)
{
}

QString DatabaseTransfer::progressText() const
{
    if (m_total <= 0)
        return m_part.isEmpty() ? tr("Preparing ...") : m_part + u" ..."_s;
    const QLocale locale(language::effective());
    const auto mb = [&locale](qint64 bytes) { return locale.toString(double(bytes) / 1e6, 'f', 1); };
    const qint64 size = m_total - m_work;
    //: %1 = moved, %2 = all, in megabytes
    QString text = tr("%1 of %2 MB").arg(mb(std::min(m_done, size)), mb(size));
    if (!m_part.isEmpty())
        text = m_part + u": "_s + text;
    if (const osc::Text left = m_left.text(); !left.isEmpty())
        text += u", "_s + corebridge::toQString(left);
    return text;
}

void DatabaseTransfer::begin()
{
    m_running = true;
    m_result = {};
    beginPart({});
}

void DatabaseTransfer::beginPart(const QString &name)
{
    m_part = name;
    m_clock.invalidate();
    setProgress(0, 0);
}

void DatabaseTransfer::setProgress(qint64 done, qint64 total, qint64 work)
{
    m_done = done;
    m_total = total;
    m_work = work;
    if (total > 0) {
        if (!m_clock.isValid()) {
            m_clock.start();
            m_left.start(0);
        }
        m_left.update(std::size_t(done), std::size_t(total), m_clock.elapsed());
    }
    emit progress(done, total);
}

void DatabaseTransfer::fail(const QString &code, const QString &message, bool logged)
{
    if (!m_result.code.isEmpty())
        return;
    m_result.code = code;
    m_result.message = message;
    m_result.logged = logged;
}

void DatabaseTransfer::failCancelled()
{
    fail(proto::str(SP_ERR_CANCELLED), tr("Cancelled."));
}

void DatabaseTransfer::end()
{
    m_running = false;
    emit finished(m_result.code.isEmpty());
}

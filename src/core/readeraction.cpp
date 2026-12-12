#include "readeraction.h"

#include "readerconnection.h"

#include <QTimer>

using namespace Qt::StringLiterals;

ReaderAction::ReaderAction(ReaderConnection *connection, const QString &name, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    // Unique, so parallel users never mix replies
    , m_id(name + u'-' + QString::number(quintptr(this), 16))
{
    connect(m_connection, &ReaderConnection::actionFinished, this, &ReaderAction::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &ReaderAction::onBusyChanged);
}

bool ReaderAction::start(const QString &description, const QJsonObject &command, int timeoutMs,
                         const QStringList &quietErrors)
{
    if (m_running)
        return false;
    if (!m_connection->startAction(m_id, description, command, timeoutMs, quietErrors))
        return false;
    m_running = true;
    ++m_sent;
    return true;
}

void ReaderAction::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != m_id || !m_running)
        return;
    finish(response);
}

void ReaderAction::onBusyChanged(bool busy)
{
    if (busy || !m_running)
        return;
    // Timeout or close: no reply follows
    const int sent = m_sent;
    QTimer::singleShot(0, this, [this, sent] {
        if (m_running && m_sent == sent)
            finish({});
    });
}

void ReaderAction::finish(const QJsonObject &response)
{
    m_running = false;
    emit finished(response);
}

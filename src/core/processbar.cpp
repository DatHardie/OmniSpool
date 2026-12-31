#include "processbar.h"

#include "processtracker.h"
#include "protocol.h"
#include "readerconnection.h"

#include <QJsonObject>

ProcessBar::ProcessBar(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
{
    connect(connection, &ReaderConnection::readerEvent, this, [this](const QJsonObject &event) {
        // Without a count another process may run
        if (m_bar.total() == 0 || event.value(proto::str(SP_KEY_EVENT)).toString() != proto::str(SP_EV_PROGRESS))
            return;
        m_bar.command(event.value(proto::str(SP_KEY_DONE)).toInt(-1), event.value(proto::str(SP_KEY_TOTAL)).toInt(-1));
        show();
    });
}

void ProcessBar::start(int token)
{
    m_token = token;
    m_bar = {};
}

void ProcessBar::stage(int done, int total)
{
    m_bar.stage(done, total);
    show();
}

void ProcessBar::step(int done, int total, int part)
{
    m_bar.step(done, total, part);
    show();
}

void ProcessBar::show()
{
    if (m_bar.total() > 0)
        m_connection->processes()->progress(m_token, m_bar.done(), m_bar.total());
}

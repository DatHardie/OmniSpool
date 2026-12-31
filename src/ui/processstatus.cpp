#include "processstatus.h"

#include "core/processtracker.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "widgets.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>

using namespace Qt::StringLiterals;

ProcessStatus::ProcessStatus(ReaderConnection *connection, QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
{
    setObjectName(u"processStatus"_s);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    m_label = new QLabel(this);
    m_label->setObjectName(u"processLabel"_s);
    m_step = new ui::ElidedLabel(this);
    m_step->setObjectName(u"processStep"_s);
    m_bar = new QProgressBar(this);
    m_bar->setObjectName(u"processBar"_s);
    m_bar->setFixedWidth(180);
    row->setSpacing(12);
    row->addWidget(m_label);
    row->addWidget(m_step);
    row->addWidget(m_bar);
    m_idle.setSingleShot(true);
    m_idle.setInterval(IdleDelayMs);
    connect(&m_idle, &QTimer::timeout, this, &ProcessStatus::showIdle);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &ProcessStatus::refresh);
    connect(m_connection, &ReaderConnection::busyChanged, this, [this](bool) {
        m_eventDone = -1; // events belong to one command
        m_eventTotal = 0;
        refresh();
    });
    connect(m_connection, &ReaderConnection::readerEvent, this, &ProcessStatus::onEvent);
    showIdle();
}

QString ProcessStatus::text() const
{
    return m_label->text();
}

QString ProcessStatus::step() const
{
    return m_step->fullText();
}

int ProcessStatus::percent() const
{
    if (m_bar->isHidden())
        return -1;
    if (m_bar->maximum() <= 0)
        return 0;
    return m_bar->value() * 100 / m_bar->maximum();
}

void ProcessStatus::onEvent(const QJsonObject &e)
{
    if (e.value(proto::str(SP_KEY_EVENT)).toString() != proto::str(SP_EV_PROGRESS))
        return;
    const int done = e.value(proto::str(SP_KEY_DONE)).toInt(-1);
    const int total = e.value(proto::str(SP_KEY_TOTAL)).toInt(-1);
    if (!m_connection->isBusy() || total <= 0 || done < 0 || done > total)
        return;
    m_eventDone = done;
    m_eventTotal = total;
    refresh();
}

void ProcessStatus::refresh()
{
    const ProcessTracker *p = m_connection->processes();
    QString text;
    QString step;
    int done = 0;
    int total = 0;
    if (p->isShown()) {
        text = p->name();
        step = p->step() == text ? QString() : p->step();
        done = p->done();
        total = p->total();
    } else if (m_connection->isBusy()) {
        text = m_connection->currentAction();
        if (m_eventDone >= 0) {
            done = m_eventDone;
            total = m_eventTotal;
        }
    } else {
        // Keep the last view briefly
        if (!m_bar->isHidden() && !m_idle.isActive())
            m_idle.start();
        return;
    }
    m_idle.stop();
    m_label->setText(text);
    m_step->setFullText(step);
    m_step->setHidden(step.isEmpty()); // no double gap
    m_bar->setRange(0, total);
    m_bar->setValue(total > 0 ? done : 0);
    m_bar->show();
    show();
    emit changed();
}

void ProcessStatus::showIdle()
{
    m_label->clear();
    m_step->setFullText({});
    m_step->hide();
    m_bar->hide();
    hide(); // no gap
    emit changed();
}

#include "spoolbanner.h"

#include "theme.h"
#include "widgets.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>

#include <utility>

using namespace Qt::StringLiterals;

SpoolBanner::SpoolBanner(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(u"spoolBanner"_s);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(16, 6, 8, 6);
    row->setSpacing(12);
    row->addWidget(new ui::IconLabel(ui::Icon::Spool, this));
    m_text = new QLabel(this);
    m_text->setWordWrap(true);
    row->addWidget(m_text, 1);
    QPushButton *close = ui::iconButton(ui::Icon::Close, tr("Do not link the tag"), this);
    close->setObjectName(u"spoolBannerClose"_s);
    close->setFlat(true);
    row->addWidget(close);
    connect(close, &QPushButton::clicked, this, [this] {
        if (m_writing == m_spool)
            m_writing = 0;
        show(0);
    });
    hide();
}

void SpoolBanner::setSpool(int id, const QStringList &names)
{
    m_names = names;
    show(id);
}

void SpoolBanner::end()
{
    m_writing = 0;
    show(0);
}

bool SpoolBanner::replacedBy(const QStringList &names)
{
    for (qsizetype i = 0; i < m_names.size(); ++i) {
        const QString &before = m_names.at(i), now = names.value(i);
        if (before.isEmpty() || now.isEmpty() || before.compare(now, Qt::CaseInsensitive) == 0)
            continue;
        setSpool(0, {});
        return true;
    }
    return false;
}

int SpoolBanner::writeEnded(bool ok)
{
    const int spool = std::exchange(m_writing, 0);
    if (!ok)
        return 0;
    if (spool == m_spool) // else the next one waits
        show(0);
    return spool;
}

void SpoolBanner::show(int id)
{
    m_text->setText(tr("For spool %1. The tag is linked to it after writing.").arg(id));
    setVisible(id > 0);
    if (std::exchange(m_spool, id) != id)
        emit changed();
    // Last: the page may scroll to its color
    QTimer::singleShot(0, this, [this] {
        for (QWidget *w = parentWidget(); w && m_spool; w = w->parentWidget()) {
            if (auto *area = qobject_cast<QScrollArea *>(w))
                return area->ensureWidgetVisible(this, 0, 0);
        }
    });
}

void SpoolBanner::paintEvent(QPaintEvent *)
{
    const theme::Colors &c = theme::colors();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(c.accent, 1));
    painter.setBrush(c.selected);
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 11, 11);
}

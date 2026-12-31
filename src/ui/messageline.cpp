#include "messageline.h"

#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "logview.h"
#include "processstatus.h"
#include "theme.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// Check mark, cross, or a plain dot
class Dot : public QWidget
{
public:
    explicit Dot(QWidget *parent)
        : QWidget(parent)
    {
        setFixedSize(18, 18);
    }
    void setState(ui::Outcome outcome, bool running)
    {
        m_outcome = outcome;
        m_running = running;
        setAccessibleName(ui::outcomeName(outcome));
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        if (m_outcome != ui::Outcome::None)
            return ui::paintOutcome(&painter, rect(), m_outcome);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_running ? theme::colors().accent : theme::colors().muted);
        painter.drawEllipse(rect().adjusted(4, 4, -4, -4));
    }

private:
    ui::Outcome m_outcome = ui::Outcome::None;
    bool m_running = false;
};

} // namespace

MessageLine::MessageLine(ReaderConnection *connection, QWidget *area, QWidget *parent)
    : Card(parent)
    , m_connection(connection)
    , m_area(area)
    , m_history(new Card(area))
{
    setObjectName(u"messageLine"_s);
    setContentsMargins(14, 5, 10, 5);
    auto *row = new QHBoxLayout(this);
    row->setSpacing(12);
    m_dot = new Dot(this);
    m_text = new ui::ElidedLabel(this);
    m_text->setObjectName(u"lastMessage"_s);
    m_text->setTextFormat(Qt::PlainText); // names from outside
    m_link = new QLabel(this);
    m_link->setObjectName(u"lastLink"_s);
    m_link->setTextFormat(Qt::RichText);
    m_link->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    m_link->hide();
    m_bar = new QProgressBar(this);
    m_bar->setObjectName(u"taskBar"_s);
    m_bar->setFixedWidth(180);
    m_bar->hide();
    m_processRoom = new QWidget(this);
    auto *room = new QHBoxLayout(m_processRoom);
    room->setContentsMargins(0, 0, 0, 0);
    m_process = new ProcessStatus(connection, m_processRoom);
    room->addWidget(m_process);
    m_cancel = ui::button(tr("Cancel"), this);
    m_cancel->setObjectName(u"cancelButton"_s);
    m_cancel->hide();
    m_open = ui::linkButton(tr("History"), this);
    m_open->setIcon(ui::icon(ui::Icon::Up));
    m_open->setObjectName(u"historyButton"_s);
    m_open->setCheckable(true);
    row->addWidget(m_dot);
    row->addWidget(m_text, 1);
    row->addWidget(m_link);
    row->addWidget(m_bar);
    row->addWidget(m_processRoom);
    row->addWidget(m_cancel);
    row->addWidget(m_open);
    setMinimumHeight(m_cancel->sizeHint().height() + 10);

    m_history->setObjectName(u"history"_s);
    m_history->setContentsMargins(8, 8, 8, 8);
    auto *lines = new QVBoxLayout(m_history);
    m_log = new LogView(m_history);
    m_log->setObjectName(u"log"_s);
    lines->addWidget(m_log);
    m_history->hide();
    m_area->installEventFilter(this);
    m_log->installEventFilter(this);

    connect(m_log, &LogView::linkActivated, this, &MessageLine::linkActivated);
    connect(m_link, &QLabel::linkActivated, this, &MessageLine::linkActivated);
    connect(m_open, &QPushButton::toggled, this, &MessageLine::showHistory);
    connect(m_process, &ProcessStatus::changed, this, &MessageLine::showLine);
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        m_cancel->setEnabled(false); // it may take a moment
        if (const std::function<void()> *shown = shownStop()) {
            const std::function<void()> stop = *shown; // the list may change
            stop();
        }
    });
    showLine();
}

QString MessageLine::stamp() const
{
    return QDateTime::currentDateTime().toString(u"HH:mm:ss"_s) + u"  "_s;
}

void MessageLine::add(const QString &text)
{
    m_log->appendLine(stamp() + text);
    if (m_quiet && m_fresh && m_outcome == ui::Outcome::Done)
        return;
    m_newer = !m_task.isEmpty();
    m_last = text;
    m_linked = false;
    m_state = m_fresh ? m_outcome : ui::Outcome::None;
    m_told = true;
    // Low priority: a timeout ends its action first
    QCoreApplication::postEvent(this, new QEvent(QEvent::User), Qt::LowEventPriority);
    showLine();
}

void MessageLine::addGood(const QString &text)
{
    add(text);
    m_state = ui::Outcome::Done;
    m_told = false; // belongs to no action
    showDot();
}

void MessageLine::addStep(const QString &text)
{
    m_log->appendLine(stamp() + text);
}

// Stands beside the message it belongs to
void MessageLine::add(const ui::LogLink &link)
{
    const QString time = stamp();
    m_log->appendLine(time + link.text, link.start < 0 ? -1 : time.size() + link.start, link.length, link.href);
    if (link.start < 0)
        return;
    m_link->setText(link.text.left(link.start).toHtmlEscaped()
                    + u"<a href=\"%1\">%2</a>"_s.arg(link.href.toHtmlEscaped(),
                                                     link.text.mid(link.start, link.length).toHtmlEscaped())
                    + link.text.mid(link.start + link.length).toHtmlEscaped());
    m_linked = true;
    showLine();
}

void MessageLine::setOutcome(bool ok)
{
    m_outcome = ok ? ui::Outcome::Done : ui::Outcome::Failed;
    if (m_told)
        m_state = m_outcome;
    m_fresh = true;
    QTimer::singleShot(0, this, [this] { m_fresh = false; });
    showDot();
}

void MessageLine::setTask(const QString &text, int done, int total, bool web)
{
    // Its end hides no result of the reader
    m_quiet = text.isEmpty() && m_web && (m_newer || isReaderFirst());
    if (m_quiet)
        QTimer::singleShot(0, this, [this] { m_quiet = false; });
    if (text.isEmpty() || m_task.isEmpty())
        m_newer = false;
    m_task = text;
    m_web = web && !text.isEmpty();
    m_bar->setRange(0, total);
    m_bar->setValue(done);
    m_bar->setToolTip(text);
    showLine();
}

void MessageLine::offerCancel(const QObject *owner, std::function<void()> cancel, bool web)
{
    const auto known = std::find_if(m_stops.begin(), m_stops.end(), [owner](const Stop &s) { return s.owner == owner; });
    if (bool(cancel) == (known != m_stops.end()))
        return; // pressed or not, it stays so
    if (cancel)
        m_stops.append({owner, std::move(cancel), web});
    else
        m_stops.erase(known);
    m_cancel->setEnabled(true);
    showLine();
}

// A process of the reader beside a download
bool MessageLine::isReaderFirst() const
{
    return !m_process->isHidden() && (m_task.isEmpty() || m_web);
}

const std::function<void()> *MessageLine::shownStop() const
{
    for (auto it = m_stops.crbegin(); it != m_stops.crend(); ++it) {
        if (!it->web || !isReaderFirst())
            return &it->cancel;
    }
    return nullptr;
}

void MessageLine::showLine()
{
    const bool reader = isReaderFirst(), task = !m_task.isEmpty() && !reader;
    const bool progress = task && !m_newer;
    QString text = progress ? m_task : m_last;
    m_text->setFullText(text.replace(u'\n', u' '));
    m_link->setVisible(m_linked && !progress);
    m_bar->setVisible(task);
    m_processRoom->setVisible(!task);
    m_cancel->setVisible(shownStop());
    showDot();
}

void MessageLine::showDot()
{
    const bool running = (!m_task.isEmpty() && !m_newer) || m_process->percent() >= 0;
    static_cast<Dot *>(m_dot)->setState(running ? ui::Outcome::None : m_state, running);
}

void MessageLine::showHistory(bool show)
{
    m_open->setChecked(show);
    m_open->setIcon(ui::icon(show ? ui::Icon::Down : ui::Icon::Up));
    m_history->setVisible(show);
    if (!show)
        return;
    placeHistory();
    m_history->raise();
    m_log->setFocus();
}

void MessageLine::placeHistory()
{
    const QRect line(mapTo(m_area, QPoint()), size());
    const int height = qMin(line.top() - 16, qMax(200, m_area->height() / 2));
    m_history->setGeometry(line.left(), line.top() - 8 - height, line.width(), height);
}

bool MessageLine::eventFilter(QObject *object, QEvent *event)
{
    if (object == m_area && (event->type() == QEvent::Resize || event->type() == QEvent::LayoutRequest)
        && m_history->isVisible())
        QTimer::singleShot(0, this, &MessageLine::placeHistory); // after the layout
    if (object == m_log && event->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Escape) {
        showHistory(false);
        return true;
    }
    return Card::eventFilter(object, event);
}

void MessageLine::customEvent(QEvent *)
{
    m_told = false;
}

void MessageLine::changeEvent(QEvent *event)
{
    Card::changeEvent(event);
    // The link takes its color only once
    if (event->type() == QEvent::PaletteChange) {
        const QString link = m_link->text();
        m_link->clear();
        m_link->setText(link);
    }
}

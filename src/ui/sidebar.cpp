#include "sidebar.h"

#include "theme.h"
#include "widgets.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QPainter>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

class PageButton : public QAbstractButton
{
public:
    explicit PageButton(QWidget *parent)
        : QAbstractButton(parent)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        ui::scaleFont(this, 1.07);
    }
    QSize sizeHint() const override
    {
        return {14 + 20 + 12 + fontMetrics().horizontalAdvance(text()) + 14, fontMetrics().height() + 24};
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const theme::Colors &c = theme::colors();
        QPainter painter(this);
        drawBack(&painter, isChecked() ? c.primary : underMouse() ? theme::mixed(c.side, c.text, 0.07) : Qt::transparent);
        if (isRingShown())
            ui::paintRing(&painter, rect(), 10, isChecked());
        painter.setPen(isChecked() ? QColor(Qt::white) : c.accent);
        icon().paint(&painter, QRect(14, (height() - 20) / 2, 20, 20));
        painter.setPen(isChecked() ? QColor(Qt::white) : c.text);
        painter.drawText(rect().adjusted(46, 0, -8, 0), Qt::AlignLeft | Qt::AlignVCenter, text());
    }
    void enterEvent(QEnterEvent *) override { update(); }
    void leaveEvent(QEvent *) override { update(); }

    bool isRingShown() const { return hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange); }

    void drawBack(QPainter *painter, const QColor &fill)
    {
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        painter->setBrush(fill);
        painter->drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 10, 10);
    }
};

} // namespace

// State of the reader, opens its page
class ReaderButton : public PageButton
{
public:
    using PageButton::PageButton;

    void show(SideBar::Reader state, const QString &title, const QString &detail)
    {
        m_state = state;
        m_detail = detail;
        setText(title);
        setAccessibleDescription(detail);
        setToolTip(detail);
        update();
    }
    QSize sizeHint() const override { return {180, 2 * fontMetrics().height() + 24}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const theme::Colors &c = theme::colors();
        QPainter painter(this);
        drawBack(&painter, underMouse() ? theme::mixed(c.card, c.text, 0.05) : c.card);
        if (isChecked()) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(c.primary, 2));
            painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 10, 10);
        }
        if (isRingShown())
            ui::paintRing(&painter, isChecked() ? rect().adjusted(4, 4, -4, -4) : rect(), isChecked() ? 7 : 10);
        const int line = fontMetrics().height();
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_state == SideBar::Reader::Ready  ? c.ok
                         : m_state == SideBar::Reader::Busy ? c.accent
                                                            : c.warning);
        painter.drawEllipse(QRectF(14, 11 + (line - 9) / 2.0, 9, 9));
        const QRect room = rect().adjusted(35, 11, -8, 0);
        painter.setPen(c.text);
        painter.drawText(QRect(room.left(), 11, room.width(), line), Qt::AlignLeft | Qt::AlignVCenter,
                         fontMetrics().elidedText(text(), Qt::ElideRight, room.width()));
        QFont small = font();
        small.setPointSizeF(small.pointSizeF() * 0.82);
        painter.setFont(small);
        painter.setPen(c.muted);
        painter.drawText(QRect(room.left(), 13 + line, room.width(), line), Qt::AlignLeft | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(m_detail, Qt::ElideRight, room.width()));
    }

private:
    SideBar::Reader m_state = SideBar::Reader::Off;
    QString m_detail;
};

SideBar::SideBar(QWidget *parent)
    : QWidget(parent)
    , m_group(new QButtonGroup(this))
    , m_layout(new QVBoxLayout(this))
{
    m_layout->setContentsMargins(12, 14, 12, 14);
    m_layout->setSpacing(4);
    setMinimumWidth(222);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    connect(m_group, &QButtonGroup::idClicked, this, &SideBar::chosen);
}

void SideBar::addPage(int id, ui::Icon icon, const QString &name)
{
    auto *button = new PageButton(this);
    button->setText(name);
    button->setIcon(ui::icon(icon));
    m_group->addButton(button, id);
    m_layout->addWidget(button);
    m_order << id;
}

void SideBar::addLine()
{
    auto *line = new QFrame(this);
    line->setFixedHeight(1);
    line->setAutoFillBackground(true);
    line->setBackgroundRole(QPalette::Light);
    m_layout->addSpacing(10);
    m_layout->addWidget(line);
    m_layout->addSpacing(10);
}

void SideBar::addReader(int id)
{
    m_layout->addStretch(1);
    m_reader = new ReaderButton(this);
    m_reader->setObjectName(u"readerButton"_s);
    m_group->addButton(m_reader, id);
    m_layout->addWidget(m_reader);
    m_order << id;
}

void SideBar::showReader(Reader state, const QString &title, const QString &detail)
{
    m_reader->show(state, title, detail);
}

void SideBar::setPageVisible(int id, bool visible)
{
    m_group->button(id)->setVisible(visible);
}

bool SideBar::isPageVisible(int id) const
{
    return !m_group->button(id)->isHidden();
}

void SideBar::setCurrent(int id)
{
    m_group->button(id)->setChecked(true);
}

int SideBar::current() const
{
    return m_group->checkedId();
}

QList<int> SideBar::pages() const
{
    QList<int> out = m_order;
    out.removeIf([this](int id) { return !isPageVisible(id); });
    return out;
}

void SideBar::paintEvent(QPaintEvent *)
{
    QPainter(this).fillRect(rect(), theme::colors().side);
}

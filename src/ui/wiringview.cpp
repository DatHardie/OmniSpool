#include "wiringview.h"

#include "theme.h"

#include <QPainter>

using namespace Qt::StringLiterals;

namespace {

// Readable on dark and light boxes
constexpr QRgb WireColors[] = {0xffe5a50a, 0xff57a64a, 0xff3d9be9, 0xff9b7fd4, 0xffe8708f, 0xffe8803a, 0xff2aa79b, 0xff8a929b};
constexpr int Margin = 14;
constexpr int Space = 70; // between both boxes, at least

} // namespace

WiringView::WiringView(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void WiringView::show(const QString &board, const QString &reader, const QList<Wire> &wires)
{
    m_board = board;
    m_reader = reader;
    m_wires = wires;
    QStringList lines;
    for (const Wire &wire : wires)
        lines << wire.pin + u" – "_s + wire.role;
    setAccessibleName(lines.join(u", "_s));
    setVisible(!wires.isEmpty());
    updateGeometry();
    update();
}

int WiringView::rowHeight() const
{
    return fontMetrics().height() + 13;
}

int WiringView::headHeight() const
{
    return fontMetrics().height() + 24;
}

QSize WiringView::sizeHint() const
{
    int pins = 0, roles = 0;
    for (const Wire &wire : m_wires) {
        pins = qMax(pins, fontMetrics().horizontalAdvance(wire.pin));
        roles = qMax(roles, fontMetrics().horizontalAdvance(wire.role));
    }
    return {2 * (qMax(pins, roles) + 2 * Margin + 6) + Space, headHeight() + rowHeight() * int(m_wires.size()) + 8};
}

void WiringView::paintEvent(QPaintEvent *)
{
    const theme::Colors &c = theme::colors();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const int box = qMax((sizeHint().width() - Space) / 2, width() * 35 / 100);
    const QRect left(0, 0, box, height()), right(width() - box, 0, box, height());
    painter.setPen(Qt::NoPen);
    painter.setBrush(c.raised);
    painter.drawRoundedRect(left, 9, 9);
    painter.drawRoundedRect(right, 9, 9);

    QFont strong = font();
    strong.setWeight(QFont::DemiBold);
    painter.setFont(strong);
    painter.setPen(c.text);
    const auto head = [&painter, this](const QRect &rect, const QString &text) {
        painter.drawText(rect.adjusted(Margin, 0, -Margin, 0).adjusted(0, 0, 0, headHeight() - rect.height()),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(text, Qt::ElideRight, rect.width() - 2 * Margin));
    };
    head(left, m_board);
    head(right, m_reader);
    painter.setFont(font());
    for (int i = 0; i < int(m_wires.size()); ++i) {
        const int top = headHeight() + rowHeight() * i;
        const qreal y = top + rowHeight() / 2.0;
        const QColor color = QColor::fromRgb(WireColors[std::size_t(i) % std::size(WireColors)]);
        painter.setPen(QPen(color, 3, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(left.right() - 8, y), QPointF(right.left() + 8, y));
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QPointF(left.right() - 8, y), 5, 5);
        painter.drawEllipse(QPointF(right.left() + 8, y), 5, 5);
        painter.setPen(c.text);
        painter.drawText(QRect(Margin, top, box - Margin - 20, rowHeight()), Qt::AlignRight | Qt::AlignVCenter,
                         m_wires.at(i).pin);
        painter.drawText(QRect(right.left() + 21, top, box - 21, rowHeight()), Qt::AlignLeft | Qt::AlignVCenter,
                         m_wires.at(i).role);
    }
}

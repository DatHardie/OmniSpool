#include "colorboard.h"

#include "theme.h"
#include "widgets.h"

#include <QAbstractItemModel>
#include <QComboBox>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QTextLayout>
#include <QTimer>
#include <QToolTip>

#include <algorithm>
#include <array>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

constexpr int Gap = 7;
constexpr int LeastWidth = 148;
constexpr int Circle = 37;
constexpr int Inset = 11;

// Similar colors stand together
std::array<int, 3> sortKey(const ColorBoard::Tile &tile)
{
    if (!tile.note.isEmpty())
        return {3, 0, 0};
    if (tile.colors.isEmpty())
        return {2, 0, 0};
    const QColor color = tile.colors.first().toHsv();
    if (color.hsvSaturation() < 36 || color.value() < 13)
        return {0, -color.value(), 0};
    // Red wraps around
    return {1, (color.hsvHue() + 14) % 360 / 26, -color.value()};
}

// Parts of the detail on two lines
QStringList detailLines(const QFontMetrics &metrics, const ColorBoard::Tile &tile, int width)
{
    QStringList lines;
    QString detail = tile.detail;
    if (!tile.shortDetail.isEmpty()) {
        const QStringList parts = detail.split(u", "_s);
        if (std::any_of(parts.begin(), parts.end(), [&](const QString &part) { return metrics.horizontalAdvance(part) > width; }))
            detail = tile.shortDetail;
    }
    for (const QString &part : detail.split(u", "_s, Qt::SkipEmptyParts)) {
        const QString longer = lines.isEmpty() ? QString() : lines.last() + u", "_s + part;
        if (!longer.isEmpty() && metrics.horizontalAdvance(longer) <= width)
            lines.last() = longer;
        else
            lines << part;
    }
    while (lines.size() > 2)
        lines = QStringList{lines.at(0) + u", "_s + lines.at(1)} + lines.mid(2);
    for (QString &line : lines)
        line = metrics.elidedText(line, Qt::ElideMiddle, width);
    return lines;
}

// Two lines, three with the detail
void drawName(QPainter *painter, const QRect &rect, const QString &text, const ColorBoard::Tile &tile)
{
    QTextLayout layout(text, painter->font());
    QTextOption option;
    option.setWrapMode(QTextOption::WordWrap);
    layout.setTextOption(option);
    layout.beginLayout();
    const QFontMetrics metrics = painter->fontMetrics();
    const QStringList below = detailLines(metrics, tile, rect.width());
    const qsizetype most = below.size() > 1 ? 1 : 2;
    QStringList lines;
    for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
        line.setLineWidth(rect.width());
        if (lines.size() == most - 1) {
            lines << text.mid(line.textStart());
            break;
        }
        lines << text.mid(line.textStart(), line.textLength()).trimmed();
    }
    layout.endLayout();
    lines << below;
    int y = rect.center().y() - int(lines.size()) * metrics.height() / 2 + 1;
    for (const QString &line : std::as_const(lines)) {
        painter->drawText(QRect(rect.left(), y, rect.width(), metrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
                          metrics.elidedText(line, Qt::ElideRight, rect.width()));
        y += metrics.height();
    }
}

} // namespace

ColorBoard::ColorBoard(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    ui::scaleFont(this, 0.95);
}

void ColorBoard::setTiles(QList<Tile> tiles)
{
    std::stable_sort(tiles.begin(), tiles.end(), [](const Tile &a, const Tile &b) { return sortKey(a) < sortKey(b); });
    m_tiles = tiles;
    m_current = m_marked = m_hovered = -1;
    setAccessibleDescription(nameOf(marked()));
    updateGeometry();
    update();
}

void ColorBoard::setExtra(const QString &text)
{
    m_extra = text;
    updateGeometry();
    update();
}

void ColorBoard::setPrefix(const QString &prefix)
{
    m_prefix = prefix.isEmpty() ? prefix : prefix + u' ';
    update();
}

QString ColorBoard::shownName(const QString &name) const
{
    const bool same = !m_prefix.isEmpty() && name.size() > m_prefix.size()
                      && name.startsWith(m_prefix, Qt::CaseInsensitive);
    return same ? name.mid(m_prefix.size()) : name;
}

void ColorBoard::setCurrent(int index)
{
    if (index == m_current)
        return;
    m_current = index;
    m_marked = -1;
    setAccessibleDescription(nameOf(marked()));
    update();
}

void ColorBoard::follow(QComboBox *combo)
{
    m_combo = combo;
    // Often filled with blocked signals
    const auto changed = [this] {
        if (!std::exchange(m_changed, true))
            QTimer::singleShot(0, this, &ColorBoard::readCombo);
    };
    const QAbstractItemModel *model = combo->model();
    connect(model, &QAbstractItemModel::rowsInserted, this, changed);
    connect(model, &QAbstractItemModel::rowsRemoved, this, changed);
    connect(model, &QAbstractItemModel::modelReset, this, changed);
    connect(model, &QAbstractItemModel::dataChanged, this, changed);
    changed();
}

void ColorBoard::readCombo()
{
    if (!std::exchange(m_changed, false))
        return;
    QList<Tile> tiles;
    for (int i = 0; i < m_combo->count(); ++i) {
        if (m_combo->itemText(i).isEmpty())
            continue; // separator
        const QColor color = m_combo->itemData(i, Qt::DecorationRole).value<QColor>();
        tiles.append({m_combo->itemText(i), color.isValid() ? QList<QColor>{color} : QList<QColor>(),
                      m_combo->itemData(i, Qt::ToolTipRole).toString()});
    }
    setTiles(tiles);
}

int ColorBoard::indexOf(const QString &name)
{
    if (m_combo)
        readCombo();
    for (qsizetype i = 0; i < m_tiles.size() && !name.isEmpty(); ++i) {
        if (m_tiles.at(i).name.compare(name, Qt::CaseInsensitive) == 0)
            return int(i);
    }
    return -1;
}

void ColorBoard::reveal(int index)
{
    // After the layout has its new size
    QTimer::singleShot(0, this, [this, index] {
        for (QWidget *w = parentWidget(); w && index >= 0; w = w->parentWidget()) {
            if (auto *area = qobject_cast<QScrollArea *>(w)) {
                const QRect tile = tileRect(index);
                area->ensureVisible(mapTo(area->widget(), tile.center()).x(), mapTo(area->widget(), tile.center()).y(), 0,
                                    tile.height());
                return;
            }
        }
    });
}

int ColorBoard::columns(int width) const
{
    const int least = qMax(LeastWidth, fontMetrics().averageCharWidth() * 11 + Circle + 3 * Inset);
    return qMax(1, (width + Gap) / (least + Gap));
}

int ColorBoard::tileHeight() const
{
    const bool details = std::any_of(m_tiles.begin(), m_tiles.end(), [](const Tile &t) { return !t.detail.isEmpty(); });
    return qMax(Circle + 23, details ? 3 * fontMetrics().height() + 9 : 2 * fontMetrics().height() + 16);
}

// Where the keyboard is
int ColorBoard::marked() const
{
    return m_marked >= 0 ? m_marked : qMax(0, m_current);
}

int ColorBoard::heightForWidth(int width) const
{
    const int across = columns(width);
    const int rows = (count() + across - 1) / across;
    return rows ? rows * (tileHeight() + Gap) - Gap : 0;
}

QSize ColorBoard::sizeHint() const
{
    const int width = 4 * LeastWidth + 3 * Gap;
    // Also the most, so of the real width
    const int real = testAttribute(Qt::WA_Resized) ? qMax(this->width(), minimumSizeHint().width()) : width;
    return {width, heightForWidth(real)};
}

QSize ColorBoard::minimumSizeHint() const
{
    return {2 * LeastWidth + Gap, count() ? tileHeight() : 0};
}

QRect ColorBoard::tileRect(int index) const
{
    if (index < 0 || index >= count())
        return {};
    const int across = columns(width());
    const int column = index % across;
    // Rounding never leaves a rest at the right
    const int left = column * (width() + Gap) / across;
    const int right = (column + 1) * (width() + Gap) / across - Gap;
    const QRect rect(left, index / across * (tileHeight() + Gap), right - left, tileHeight());
    return QStyle::visualRect(layoutDirection(), this->rect(), rect);
}

int ColorBoard::tileAt(const QPoint &pos) const
{
    for (int i = 0; i < count(); ++i) {
        if (tileRect(i).contains(pos))
            return i;
    }
    return -1;
}

QString ColorBoard::nameOf(int index) const
{
    if (index == extra())
        return m_extra;
    const Tile tile = m_tiles.value(index);
    return tile.detail.isEmpty() ? tile.name : tile.name + u", "_s + tile.detail;
}

void ColorBoard::pick(int index)
{
    if (index < 0 || index >= count())
        return;
    setCurrent(index);
    m_marked = -1; // also if chosen before
    setAccessibleDescription(nameOf(marked()));
    update();
    reveal(index);
    if (m_combo && index != extra()) {
        const int entry = m_combo->findText(m_tiles.at(index).name, Qt::MatchFixedString);
        m_combo->setCurrentIndex(entry);
        emit m_combo->activated(entry);
    }
    emit picked(index);
}

bool ColorBoard::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip) {
        auto *help = static_cast<QHelpEvent *>(event);
        const int index = tileAt(help->pos());
        const QString note = m_tiles.value(index).note;
        if (index >= 0 && index != extra())
            QToolTip::showText(help->globalPos(), nameOf(index) + (note.isEmpty() ? QString() : u'\n' + note), this,
                               tileRect(index));
        else
            QToolTip::hideText();
        return true;
    }
    return QWidget::event(event);
}

void ColorBoard::paintEvent(QPaintEvent *event)
{
    const theme::Colors &c = theme::colors();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    for (int i = 0; i < count(); ++i) {
        const QRect rect = tileRect(i);
        if (!rect.intersects(event->rect()))
            continue;
        const bool chosen = i == m_current;
        const bool own = i == extra();
        painter.setPen(chosen ? QPen(c.accent, 2) : QPen(Qt::NoPen));
        painter.setBrush(chosen ? c.selected : i == m_hovered && isEnabled() ? theme::mixed(c.card, c.text, 0.07) : c.card);
        painter.drawRoundedRect(chosen ? QRectF(rect).adjusted(1, 1, -1, -1) : QRectF(rect), 11, 11);
        const QRectF circle(rect.left() + Inset, rect.center().y() - Circle / 2.0 + 0.5, Circle, Circle);
        if (own) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(c.rim, 2, Qt::DashLine));
            painter.drawEllipse(circle);
            ui::paintIcon(&painter, chosen ? ui::Icon::Check : ui::Icon::Add, circle.adjusted(9, 9, -9, -9), c.accent, 2.4);
        } else {
            ui::paintColors(&painter, circle, m_tiles.at(i).colors, chosen);
        }
        painter.setPen(own ? c.accent : isEnabled() ? c.text : c.muted);
        drawName(&painter, rect.adjusted(2 * Inset + Circle, 4, -6, -4), own ? m_extra : shownName(m_tiles.at(i).name),
                 m_tiles.value(i));
    }
    // Arrow keys alone do not set the attribute
    if (count() && hasFocus() && (m_marked >= 0 || window()->testAttribute(Qt::WA_KeyboardFocusChange))) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(c.text, 1.5));
        painter.drawRoundedRect(QRectF(tileRect(marked())).adjusted(3, 3, -3, -3), 9, 9);
    }
}

void ColorBoard::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (event->size().width() != event->oldSize().width())
        updateGeometry();
}

void ColorBoard::mouseMoveEvent(QMouseEvent *event)
{
    const int index = tileAt(event->position().toPoint());
    if (index == m_hovered)
        return;
    m_hovered = index;
    setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

void ColorBoard::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        m_pressed = tileAt(event->position().toPoint());
}

void ColorBoard::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    const int pressed = std::exchange(m_pressed, -1);
    if (pressed == tileAt(event->position().toPoint()))
        pick(pressed);
}

void ColorBoard::leaveEvent(QEvent *event)
{
    m_hovered = -1;
    update();
    QWidget::leaveEvent(event);
}

// Arrows move the mark, Space and Enter pick
void ColorBoard::keyPressEvent(QKeyEvent *event)
{
    const int across = columns(width());
    int to = marked();
    switch (event->key()) {
    case Qt::Key_Right:
        to += 1;
        break;
    case Qt::Key_Left:
        to -= 1;
        break;
    case Qt::Key_Down:
        to += across;
        break;
    case Qt::Key_Up:
        to -= across;
        break;
    case Qt::Key_Home:
        to = 0;
        break;
    case Qt::Key_End:
        to = count() - 1;
        break;
    case Qt::Key_Space:
    case Qt::Key_Return:
    case Qt::Key_Enter:
        pick(to);
        return;
    default:
        QWidget::keyPressEvent(event);
        return;
    }
    if (to < 0 || to >= count())
        return;
    m_marked = to;
    setAccessibleDescription(nameOf(to));
    reveal(to);
    update();
}

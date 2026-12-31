#include "widgets.h"

#include "core/protocol.h"
#include "theme.h"
#include "uihelpers.h"

#include <OscReply.h>

#include <QAbstractButton>
#include <QButtonGroup>
#include <QCoreApplication>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QtMath>

using namespace Qt::StringLiterals;

namespace ui {

namespace {

constexpr QSize SwitchSize{42, 24};
constexpr int SwitchGap = 10;

// Title, summary and arrow of a Fold
class FoldHead : public QAbstractButton
{
public:
    explicit FoldHead(QWidget *parent)
        : QAbstractButton(parent)
    {
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }
    void setSummary(const QString &text)
    {
        m_summary = text;
        setAccessibleDescription(text);
        update();
    }
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(text()) + 120, fontMetrics().height() + 27}; }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const theme::Colors &c = theme::colors();
        QPainter painter(this);
        painter.setPen(isEnabled() ? c.text : c.muted);
        const QRect line = rect().adjusted(0, 0, -30, 0);
        const int title = fontMetrics().horizontalAdvance(text());
        painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, text());
        paintIcon(&painter, isChecked() ? Icon::Down : Icon::Right, QRectF(width() - 18, (height() - 18) / 2.0, 18, 18),
                  underMouse() ? c.accent : c.muted);
        painter.setPen(c.muted);
        const QRect rest = line.adjusted(title + 20, 0, 0, 0);
        painter.drawText(rest, Qt::AlignRight | Qt::AlignVCenter,
                         fontMetrics().elidedText(m_summary, Qt::ElideRight, rest.width()));
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(QPen(c.accent, 1.5));
            painter.drawRoundedRect(QRectF(rect()).adjusted(1, 4, -1, -4), 6, 6);
        }
    }
    void enterEvent(QEnterEvent *) override { update(); }
    void leaveEvent(QEvent *) override { update(); }

private:
    QString m_summary;
};

} // namespace

Card::Card(QWidget *parent)
    : QWidget(parent)
{
    setContentsMargins(18, 15, 18, 16);
}

void Card::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme::colors().card);
    painter.drawRoundedRect(rect(), 14, 14);
}

IconLabel::IconLabel(Icon icon, QWidget *parent)
    : QWidget(parent)
    , m_icon(icon)
{
    setFixedSize(22, 22);
}

void IconLabel::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    paintIcon(&painter, m_icon, rect(), theme::colors().accent);
}

void ElidedLabel::setFullText(const QString &text)
{
    m_full = text;
    elide();
    updateGeometry();
}

QSize ElidedLabel::sizeHint() const
{
    const QMargins m = contentsMargins();
    // Exact width rounded up: no false elision
    const int advance = qCeil(QFontMetricsF(font()).horizontalAdvance(m_full));
    return {advance + m.left() + m.right() + 2 * margin(),
            qMax(QLabel::sizeHint().height(), fontMetrics().height() + m.top() + m.bottom() + 2 * margin())};
}

void ElidedLabel::resizeEvent(QResizeEvent *event)
{
    QLabel::resizeEvent(event);
    elide();
}

void ElidedLabel::changeEvent(QEvent *event)
{
    QLabel::changeEvent(event);
    if (event->type() == QEvent::FontChange)
        elide();
}

void ElidedLabel::elide()
{
    const QString shown = fontMetrics().elidedText(m_full, Qt::ElideRight, contentsRect().width());
    setText(shown);
    setToolTip(shown == m_full ? QString() : m_full);
}

Switch::Switch(const QString &text, QWidget *parent)
    : QCheckBox(text, parent)
{
    setCursor(Qt::PointingHandCursor);
}

QSize Switch::sizeHint() const
{
    const int text = this->text().isEmpty() ? 0 : fontMetrics().size(Qt::TextShowMnemonic, this->text()).width() + SwitchGap;
    return {text + SwitchSize.width(), qMax(SwitchSize.height(), fontMetrics().height()) + 2};
}

void Switch::paintEvent(QPaintEvent *)
{
    const theme::Colors &c = theme::colors();
    QPainter painter(this);
    painter.setPen(isEnabled() ? c.muted : palette().color(QPalette::Disabled, QPalette::Text));
    painter.drawText(rect().adjusted(0, 0, -SwitchSize.width() - SwitchGap, 0),
                     Qt::AlignLeft | Qt::AlignVCenter | Qt::TextShowMnemonic, text());
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF track(QPointF(width() - SwitchSize.width(), (height() - SwitchSize.height()) / 2.0), SwitchSize);
    QColor fill = isChecked() ? c.primary : c.line;
    if (!isEnabled())
        fill = theme::mixed(fill, c.card, 0.5);
    else if (underMouse())
        fill = theme::mixed(fill, c.text, 0.1);
    painter.setPen(hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange) ? QPen(c.text, 2) : QPen(Qt::NoPen));
    painter.setBrush(fill);
    painter.drawRoundedRect(track.adjusted(1, 1, -1, -1), 11, 11);
    painter.setPen(Qt::NoPen);
    painter.setBrush(isEnabled() || theme::isDark() ? QColor(Qt::white) : c.raised);
    const qreal knob = track.height() - 8;
    painter.drawEllipse(QRectF(isChecked() ? track.right() - knob - 4 : track.left() + 4, track.top() + 4, knob, knob));
}

void Switch::enterEvent(QEnterEvent *event)
{
    QCheckBox::enterEvent(event);
    update();
}

void Switch::leaveEvent(QEvent *event)
{
    QCheckBox::leaveEvent(event);
    update();
}

Segments::Segments(const QStringList &texts, QWidget *parent)
    : QWidget(parent)
    , m_group(new QButtonGroup(this))
{
    setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(3, 3, 3, 3);
    row->setSpacing(0);
    int width = 0;
    for (const QString &text : texts) {
        QPushButton *b = button(text, this);
        b->setCheckable(true);
        width = qMax(width, b->sizeHint().width());
        m_group->addButton(b, int(m_group->buttons().size()));
        row->addWidget(b);
    }
    const QList<QAbstractButton *> buttons = m_group->buttons();
    for (QAbstractButton *b : buttons)
        b->setFixedSize(width, b->fontMetrics().height() + 12);
    connect(m_group, &QButtonGroup::idClicked, this, &Segments::chosen);
}

int Segments::current() const
{
    return m_group->checkedId();
}

void Segments::setCurrent(int index)
{
    m_group->button(index)->setChecked(true);
}

void Segments::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme::fieldColor(this));
    painter.drawRoundedRect(rect(), 9, 9);
}

Fold::Fold(const QString &title, const QString &name, QWidget *parent)
    : QWidget(parent)
    , m_head(new FoldHead(this))
    , m_body(new QWidget(this))
{
    m_head->setText(title);
    m_head->setObjectName(name);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(m_head);
    root->addWidget(m_body);
    m_body->setContentsMargins(0, 2, 0, 14);
    m_body->hide();
    connect(m_head, &QAbstractButton::toggled, m_body, &QWidget::setVisible);
}

void Fold::setSummary(const QString &text)
{
    m_summary = text;
    static_cast<FoldHead *>(m_head)->setSummary(text);
}

bool Fold::isOpen() const
{
    return m_head->isChecked();
}

void Fold::setOpen(bool open)
{
    m_head->setChecked(open);
}

Outcome outcomeOf(bool ok, const QString &code)
{
    return ok ? Outcome::Done : code == proto::str(osc::code::Declined) ? Outcome::None : Outcome::Failed;
}

QString outcomeName(Outcome outcome)
{
    return outcome == Outcome::None   ? QString()
           : outcome == Outcome::Done ? QCoreApplication::translate("OsdUi", "Done")
                                      : QCoreApplication::translate("OsdUi", "Not done");
}

void OutcomeMark::setOutcome(Outcome outcome)
{
    m_outcome = outcome;
    setAccessibleName(outcomeName(outcome));
    update();
}

void OutcomeMark::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    paintOutcome(&painter, rect(), m_outcome);
}

void OutcomeMark::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    if (!event->spontaneous()) // not just minimized
        setOutcome(Outcome::None);
}

PageLayout pageLayout(QWidget *page, const QString &title)
{
    auto *root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);
    auto *head = new QHBoxLayout;
    head->setSpacing(16);
    auto *label = new QLabel(title, page);
    label->setObjectName(u"pageTitle"_s);
    scaleFont(label, 1.7, QFont::Medium);
    label->setMinimumHeight(label->fontMetrics().height() + 8);
    head->addWidget(label);
    head->addStretch(1);
    root->addLayout(head);
    auto *content = new QVBoxLayout;
    content->setSpacing(12);
    root->addLayout(content, 1);
    return {head, content};
}

void scaleFont(QWidget *widget, qreal factor, QFont::Weight weight)
{
    QFont font = widget->font();
    if (font.pointSizeF() > 0)
        font.setPointSizeF(font.pointSizeF() * factor);
    else
        font.setPixelSize(qRound(font.pixelSize() * factor));
    font.setWeight(weight);
    widget->setFont(font);
}

QLabel *headLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    scaleFont(label, 1, QFont::DemiBold);
    return label;
}

QLabel *mutedLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setForegroundRole(QPalette::PlaceholderText);
    scaleFont(label, 0.93);
    return label;
}

QWidget *labelled(const QString &label, QWidget *field, QWidget *parent)
{
    auto *row = new QHBoxLayout;
    row->addWidget(field, 1);
    QWidget *box = labelled(label, row, parent);
    labelOf(field)->setBuddy(field);
    if (field->accessibleName().isEmpty())
        field->setAccessibleName(label);
    return box;
}

QWidget *labelled(const QString &label, QLayout *fields, QWidget *parent)
{
    auto *box = new QWidget(parent);
    auto *root = new QVBoxLayout(box);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(5);
    root->addWidget(mutedLabel(label, box));
    root->addLayout(fields);
    return box;
}

QLabel *labelOf(const QWidget *field)
{
    return field->parentWidget()->findChild<QLabel *>(Qt::FindDirectChildrenOnly);
}

QGridLayout *fieldGrid(int columns)
{
    auto *grid = new QGridLayout;
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(15);
    grid->setVerticalSpacing(12);
    for (int i = 0; i < columns; ++i)
        grid->setColumnStretch(i, 1);
    return grid;
}

QPushButton *button(const QString &text, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    return button;
}

QPushButton *button(const QString &text, Icon icon, QWidget *parent)
{
    QPushButton *b = button(text, parent);
    b->setIcon(ui::icon(icon));
    return b;
}

QPushButton *iconButton(Icon icon, const QString &name, QWidget *parent)
{
    QPushButton *b = button({}, icon, parent);
    b->setToolTip(name);
    b->setAccessibleName(name);
    return b;
}

QPushButton *linkButton(const QString &text, QWidget *parent)
{
    QPushButton *b = button(text, parent);
    b->setFlat(true);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QPushButton *makeBig(QPushButton *button, bool primary)
{
    button->setProperty("big", true);
    return primary ? makePrimary(button) : button;
}

QPushButton *makePrimary(QPushButton *button)
{
    button->setProperty("primary", true);
    return button;
}

QScrollArea *pageScroll(QWidget *content)
{
    scrollWithWheel(content);
    auto *area = new QScrollArea(content->parentWidget());
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidgetResizable(true);
    area->setWidget(content);
    content->setAutoFillBackground(false);
    area->viewport()->setAutoFillBackground(false);
    return area;
}

void paintRing(QPainter *painter, const QRectF &rect, qreal radius, bool filled)
{
    const qreal inset = filled ? 3 : 0.75;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(filled ? QColor(Qt::white) : theme::colors().accent, 1.5));
    painter->drawRoundedRect(rect.adjusted(inset, inset, -inset, -inset), radius - inset, radius - inset);
    painter->restore();
}

void paintColors(QPainter *painter, const QRectF &rect, const QList<QColor> &colors, bool checked)
{
    const theme::Colors &c = theme::colors();
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    QPainterPath circle;
    circle.addEllipse(rect);
    painter->setPen(Qt::NoPen);
    if (colors.isEmpty()) {
        painter->setPen(QPen(c.rim, 2));
        painter->drawLine(rect.center() + QPointF(-rect.width() * 0.3, rect.height() * 0.3),
                          rect.center() + QPointF(rect.width() * 0.3, -rect.height() * 0.3));
    }
    painter->save();
    painter->setClipPath(circle, Qt::IntersectClip);
    const qreal part = rect.width() / qMax<qsizetype>(1, colors.size());
    for (qsizetype i = 0; i < colors.size(); ++i)
        painter->fillRect(QRectF(rect.left() + part * i, rect.top(), part + 1, rect.height()), colors.at(i));
    painter->restore();
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(c.rim, 2));
    painter->drawEllipse(rect);
    painter->restore();
    if (checked) {
        const qreal inset = rect.width() * 0.26;
        const QRectF check = rect.adjusted(inset, inset, -inset, -inset);
        // The chosen tile shows through
        const QColor front = colors.value(colors.size() / 2);
        const QColor color = front.isValid() ? theme::readableOn(theme::mixed(c.selected, front, front.alphaF())) : c.text;
        if (colors.size() > 1) // it lies on several
            paintIcon(painter, Icon::Check, check, theme::readableOn(color), 7);
        paintIcon(painter, Icon::Check, check, color, 3);
    }
}

void paintOutcome(QPainter *painter, const QRectF &rect, Outcome outcome)
{
    if (outcome == Outcome::None)
        return;
    const bool done = outcome == Outcome::Done;
    const QColor color = done ? theme::colors().ok : theme::colors().danger;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    painter->setBrush(color);
    painter->drawEllipse(rect);
    painter->restore();
    const qreal inset = rect.width() * 0.18;
    paintIcon(painter, done ? Icon::Check : Icon::Close, rect.adjusted(inset, inset, -inset, -inset),
              theme::readableOn(color), 2.8);
}

} // namespace ui

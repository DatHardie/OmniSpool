#include "spoolcard.h"

#include "theme.h"
#include "uihelpers.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QtMath>

#include <algorithm>

using namespace Qt::StringLiterals;

// Side view; smaller in low windows
class SpoolPicture : public ui::OutcomeMark
{
public:
    explicit SpoolPicture(QWidget *parent)
        : OutcomeMark(parent)
    {
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    }
    const QList<QColor> &colors() const { return m_colors; }
    void setColors(const QList<QColor> &colors)
    {
        m_colors = colors;
        update();
    }
    QSize sizeHint() const override { return {112, 112}; }
    QSize minimumSizeHint() const override { return {56, 36}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const theme::Colors &c = theme::colors();
        const qreal side = qMin(qMin(width(), height()), 112);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate((width() - side) / 2, (height() - side) / 2);
        painter.scale(side / 100, side / 100);
        const QPointF center(50, 50);
        const QColor hub = theme::isDark() ? c.page : c.card;
        painter.setPen(Qt::NoPen);
        painter.setBrush(c.rim);
        painter.drawEllipse(center, 49, 49);
        painter.setBrush(hub);
        for (int i = 0; i < 6; ++i) {
            const qreal angle = qDegreesToRadians(60.0 * i);
            painter.drawEllipse(center + QPointF(qCos(angle), qSin(angle)) * 44.5, 1.7, 1.7);
        }
        // The wound filament, one ring per color
        const QList<QColor> colors = m_colors.isEmpty() ? QList<QColor>{c.raised} : m_colors;
        QPainterPath filament;
        filament.addEllipse(center, 40, 40);
        painter.setClipPath(filament);
        const qreal part = 80.0 / colors.size();
        for (qsizetype i = 0; i < colors.size(); ++i)
            painter.fillRect(QRectF(10 + part * i, 10, part + 1, 80), colors.at(i));
        painter.setClipping(false);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 0, 0, 50), 0.9));
        for (int radius = 23; radius < 40 && !m_colors.isEmpty(); radius += 3)
            painter.drawEllipse(center, radius, radius);
        painter.setPen(Qt::NoPen);
        painter.setBrush(c.rim);
        painter.drawEllipse(center, 19, 19);
        painter.setBrush(hub);
        painter.drawEllipse(center, 9.5, 9.5);
        if (outcome() == ui::Outcome::None)
            return;
        painter.setBrush(c.card); // a ring, seen on every color
        painter.drawEllipse(center, 32, 32);
        ui::paintOutcome(&painter, QRectF(22, 22, 56, 56), outcome());
    }

private:
    QList<QColor> m_colors;
};

SpoolCard::SpoolCard(QWidget *parent)
    : Card(parent)
    , m_picture(new SpoolPicture(this))
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    auto *root = new QVBoxLayout(this);
    root->setSpacing(10);
    root->addWidget(m_picture, 1);
    auto *who = new QVBoxLayout;
    who->setSpacing(1);
    const auto line = [this, who](const QString &name) {
        auto *label = new QLabel(this);
        label->setObjectName(name);
        label->setTextFormat(Qt::PlainText); // names from outside
        label->setAlignment(Qt::AlignCenter);
        label->setWordWrap(true);
        who->addWidget(label);
        return label;
    };
    m_brand = line(u"spoolBrand"_s);
    m_brand->setForegroundRole(QPalette::PlaceholderText);
    m_material = line(u"spoolMaterial"_s);
    ui::scaleFont(m_material, 1.6, QFont::Medium);
    m_name = line(u"spoolName"_s);
    ui::scaleFont(m_name, 1.1);
    root->addLayout(who);

    auto *middle = new QWidget(this);
    m_middle = new QVBoxLayout(middle);
    m_middle->setSpacing(10);
    m_factBox = new QWidget(middle);
    m_facts = new QGridLayout(m_factBox);
    m_facts->setSpacing(0);
    m_facts->setColumnStretch(1, 1);
    m_middle->addWidget(m_factBox);
    m_middle->addStretch(1);
    root->addWidget(ui::scrollArea(middle));
    root->addStretch(1);
    m_buttons = new QVBoxLayout;
    m_buttons->setSpacing(9);
    root->addLayout(m_buttons);
    showSpool({}, {}, {}, {});
    showFacts({});
}

void SpoolCard::showSpool(const QString &brand, const QString &material, const QString &name,
                          const QList<QColor> &colors)
{
    bool same = m_picture->colors() == colors;
    m_picture->setColors(colors);
    const auto show = [&same](QLabel *label, const QString &text) {
        const QString shown = ui::breakable(text);
        same = same && label->text() == shown;
        label->setText(shown);
        label->setVisible(!text.isEmpty());
    };
    show(m_brand, brand);
    show(m_material, material);
    show(m_name, name);
    if (!same)
        startOver();
}

void SpoolCard::beginAction()
{
    m_replaced = false;
    m_picture->setOutcome(ui::Outcome::None);
}

void SpoolCard::startOver()
{
    m_replaced = true;
    m_picture->setOutcome(ui::Outcome::None);
}

void SpoolCard::setOutcome(ui::Outcome outcome)
{
    if (!m_replaced)
        m_picture->setOutcome(outcome);
}

void SpoolCard::showFacts(const Facts &facts)
{
    Facts shown = facts;
    shown.removeIf([](const auto &fact) { return fact.second.isEmpty(); });
    m_factBox->setVisible(!shown.isEmpty());
    if (shown == m_shown)
        return;
    m_shown = shown;
    while (QLayoutItem *item = m_facts->takeAt(0)) {
        if (item->widget() != m_factButton)
            delete item->widget();
        delete item;
    }
    bool buttonShown = false;
    int row = 0;
    for (const auto &[label, value] : std::as_const(m_shown)) {
        auto *line = new QFrame(m_factBox);
        line->setFixedHeight(1);
        line->setAutoFillBackground(true);
        line->setBackgroundRole(QPalette::Button);
        m_facts->addWidget(line, row++, 0, 1, 3);
        auto *left = new QLabel(label, m_factBox);
        left->setForegroundRole(QPalette::PlaceholderText);
        auto *right = new QLabel(ui::breakable(value), m_factBox);
        right->setTextFormat(Qt::PlainText);
        right->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        right->setWordWrap(true);
        for (QLabel *part : {left, right})
            part->setContentsMargins(0, 6, 0, 6);
        const bool hasButton = m_factButton && label == m_buttonFact;
        m_facts->addWidget(left, row, 0);
        m_facts->addWidget(right, row, 1, 1, hasButton ? 1 : 2);
        if (hasButton) {
            right->setContentsMargins(0, 6, 8, 6);
            m_facts->addWidget(m_factButton, row, 2);
            buttonShown = true;
        }
        ++row;
    }
    if (m_factButton)
        m_factButton->setVisible(buttonShown);
}

void SpoolCard::setFactButton(const QString &label, QPushButton *button)
{
    m_buttonFact = label;
    m_factButton = button;
    button->setParent(m_factBox);
}

void SpoolCard::addSection(QWidget *widget)
{
    m_middle->insertWidget(m_middle->count() - 1, widget); // before the stretch
}

void SpoolCard::addButton(QPushButton *button, bool primary)
{
    ui::makeBig(button, primary);
    button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_buttons->addWidget(button);
}

void SpoolCard::addButtons(QPushButton *left, QPushButton *right)
{
    auto *row = new QHBoxLayout;
    row->setSpacing(9);
    for (QPushButton *button : {left, right}) {
        ui::makeBig(button)->setProperty("half", true); // two in a row
        button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        row->addWidget(button, 1);
    }
    m_buttons->addLayout(row);
}

void SpoolCard::addButtonLine()
{
    auto *line = new QFrame(this);
    line->setFixedHeight(1);
    line->setAutoFillBackground(true);
    line->setBackgroundRole(QPalette::Button);
    m_buttons->addWidget(line);
}

QString SpoolCard::text() const
{
    QStringList lines{m_brand->text(), m_material->text(), m_name->text()};
    for (const auto &[label, value] : m_shown)
        lines << label + u": "_s + value;
    lines.removeAll(QString());
    return lines.join(u'\n').remove(u'\u200B');
}

QSize SpoolCard::sizeHint() const
{
    const QSize size = Card::sizeHint();
    return {qMax(286, minimumSizeHint().width()), size.height()};
}

TagPage tagPage(QWidget *page, const QString &title, bool whole)
{
    auto *columns = new QHBoxLayout;
    columns->setSpacing(16);
    ui::pageLayout(page, title).content->addLayout(columns, 1);
    auto *left = new QVBoxLayout;
    left->setSpacing(12);
    auto *content = new QWidget(page);
    auto *choice = new QVBoxLayout(content);
    choice->setSpacing(12);
    left->addWidget(whole ? ui::pageScroll(content) : ui::scrollArea(content), whole ? 1 : 0);
    columns->addLayout(left, 1);
    auto *card = new SpoolCard(page);
    columns->addWidget(card);
    ui::scrollWithWheel(page); // also beside the scrolling part
    return {choice, left, card};
}

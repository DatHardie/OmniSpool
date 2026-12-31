#ifndef WIDGETS_H
#define WIDGETS_H

#include "icons.h"

#include <QCheckBox>
#include <QFont>
#include <QLabel>
#include <QPair>

class QAbstractButton;
class QButtonGroup;
class QGridLayout;
class QHBoxLayout;
class QLayout;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

// Building blocks of the pages
namespace ui {

// Rounded box; its fields are raised
class Card : public QWidget
{
    Q_OBJECT

public:
    explicit Card(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

class IconLabel : public QWidget
{
    Q_OBJECT

public:
    explicit IconLabel(Icon icon, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    Icon m_icon;
};

// Cuts its text; hint of full text
class ElidedLabel : public QLabel
{
    Q_OBJECT

public:
    using QLabel::QLabel;

    QString fullText() const { return m_full; }
    void setFullText(const QString &text);
    QSize sizeHint() const override;
    // May shrink to nothing, never widens window
    QSize minimumSizeHint() const override { return {0, sizeHint().height()}; }

protected:
    void resizeEvent(QResizeEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void elide();

    QString m_full;
};

// Check box, drawn as a switch
class Switch : public QCheckBox
{
    Q_OBJECT

public:
    explicit Switch(const QString &text, QWidget *parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *event) override;
    bool hitButton(const QPoint &pos) const override { return rect().contains(pos); }
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
};

// One of a few choices, side by side
class Segments : public QWidget
{
    Q_OBJECT

public:
    explicit Segments(const QStringList &texts, QWidget *parent = nullptr);
    int current() const;
    void setCurrent(int index); // silent

signals:
    void chosen(int index); // by the user

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QButtonGroup *m_group;
};

// Row that opens to show its fields
class Fold : public QWidget
{
    Q_OBJECT

public:
    // name: object name of the row's button
    Fold(const QString &title, const QString &name, QWidget *parent);

    QWidget *body() const { return m_body; }
    // What the closed row tells
    void setSummary(const QString &text);
    QString summary() const { return m_summary; }
    bool isOpen() const;
    void setOpen(bool open);

private:
    QAbstractButton *m_head;
    QWidget *m_body;
    QString m_summary;
};

// How an action ended; none: open or declined
enum class Outcome { None, Done, Failed };
// code: of its result
Outcome outcomeOf(bool ok, const QString &code);
QString outcomeName(Outcome outcome); // for screen readers

// Check mark or cross; gone with its page
class OutcomeMark : public QWidget
{
    Q_OBJECT

public:
    using QWidget::QWidget;

    Outcome outcome() const { return m_outcome; }
    void setOutcome(Outcome outcome);

protected:
    void paintEvent(QPaintEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    Outcome m_outcome = Outcome::None;
};

// Head line with space for buttons, content
struct PageLayout
{
    QHBoxLayout *head;
    QVBoxLayout *content;
};
PageLayout pageLayout(QWidget *page, const QString &title);

// Text in another size, 1: usual
void scaleFont(QWidget *widget, qreal factor, QFont::Weight weight = QFont::Normal);
QLabel *headLabel(const QString &text, QWidget *parent); // of a box
QLabel *mutedLabel(const QString &text, QWidget *parent);
// Label above its field; hidden together
QWidget *labelled(const QString &label, QWidget *field, QWidget *parent);
QWidget *labelled(const QString &label, QLayout *fields, QWidget *parent);
QLabel *labelOf(const QWidget *field);
// Equally wide columns
QGridLayout *fieldGrid(int columns);

QPushButton *button(const QString &text, QWidget *parent);
QPushButton *button(const QString &text, Icon icon, QWidget *parent);
QPushButton *iconButton(Icon icon, const QString &name, QWidget *parent); // name for screen readers
QPushButton *linkButton(const QString &text, QWidget *parent);
QPushButton *makeBig(QPushButton *button, bool primary = false);
QPushButton *makePrimary(QPushButton *button);

// Scrolls; scroll bar in the gap beside it
QScrollArea *pageScroll(QWidget *content);

// Keyboard focus; filled: on the primary color
void paintRing(QPainter *painter, const QRectF &rect, qreal radius, bool filled = false);
// Circle in its colors; none: crossed out
void paintColors(QPainter *painter, const QRectF &rect, const QList<QColor> &colors, bool checked = false);
// Filled circle with its check mark or cross
void paintOutcome(QPainter *painter, const QRectF &rect, Outcome outcome);

} // namespace ui

#endif // WIDGETS_H

#ifndef SPOOLCARD_H
#define SPOOLCARD_H

#include "widgets.h"

#include <QColor>
#include <QList>

class SpoolPicture;

// The chosen spool: picture, name, values, buttons
class SpoolCard : public ui::Card
{
    Q_OBJECT

public:
    using Facts = QList<QPair<QString, QString>>; // label, value; empty values are left out

    explicit SpoolCard(QWidget *parent = nullptr);

    void showSpool(const QString &brand, const QString &material, const QString &name, const QList<QColor> &colors);
    void showFacts(const Facts &facts);
    // Between the values and the buttons
    void addSection(QWidget *widget);
    void addButton(QPushButton *button, bool primary = false);
    void addButtons(QPushButton *left, QPushButton *right);
    void addButtonLine(); // the next ones are apart
    // All texts, one per line
    QString text() const;

    QSize sizeHint() const override;

private:
    SpoolPicture *m_picture;
    QLabel *m_brand;
    QLabel *m_material;
    QLabel *m_name;
    QGridLayout *m_facts;
    QWidget *m_factBox;
    Facts m_shown;
    QVBoxLayout *m_middle;
    QVBoxLayout *m_buttons;
};

// Page of a tag type
struct TagPage
{
    QVBoxLayout *choice; // scrolls if needed
    QVBoxLayout *left;   // below it, always in view
    SpoolCard *card;     // at the right
};
// whole: the choice takes all the height
TagPage tagPage(QWidget *page, const QString &title, bool whole = false);

#endif // SPOOLCARD_H

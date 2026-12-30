#include "databaserow.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

using namespace Qt::StringLiterals;

DatabaseRow::DatabaseRow(const QString &name, QWidget *parent)
    : Card(parent)
{
    setObjectName(name + u"DbMissing"_s);
    auto *text = new QLabel(tr("Without its database there are no filaments to choose from."), this);
    text->setWordWrap(true);
    QPushButton *load = ui::makePrimary(ui::button(tr("Load database"), this));
    load->setObjectName(name + u"DbLoad"_s);
    auto *layout = new QHBoxLayout(this);
    layout->addWidget(text, 1);
    layout->addWidget(load);
    connect(load, &QPushButton::clicked, this, &DatabaseRow::wanted);
}

void DatabaseRow::showDate(const QString &date)
{
    setVisible(date.isEmpty());
}

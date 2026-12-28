#include "databaserow.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>

using namespace Qt::StringLiterals;

DatabaseRow::DatabaseRow(const QString &name, QWidget *parent)
    : QWidget(parent)
    , m_info(new QLabel(this))
{
    m_info->setObjectName(name + u"DbInfo"_s);
    auto *open = new QPushButton(tr("Databases..."), this);
    open->setObjectName(name + u"Databases"_s);
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_info);
    layout->addWidget(open);
    layout->addStretch(1);
    connect(open, &QPushButton::clicked, this, &DatabaseRow::opened);
}

void DatabaseRow::showDate(const QString &date)
{
    //: %1 = date
    m_info->setText(date.isEmpty() ? tr("Filament database not loaded.") : tr("Filament database as of %1").arg(date));
}

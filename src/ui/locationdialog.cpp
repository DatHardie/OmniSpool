#include "locationdialog.h"

#include "core/corebridge.h"
#include "widgets.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

LocationDialog::LocationDialog(const SpoolmanSpool &spool, const QStringList &places, QWidget *parent)
    : QDialog(parent)
    , m_place(new QComboBox(this))
{
    setObjectName(u"locationDialog"_s);
    setWindowTitle(tr("Location of spool %1").arg(spool.id));
    setMinimumWidth(440);
    m_place->setObjectName(u"locationPlace"_s);
    m_place->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_place->setMinimumContentsLength(6);
    m_place->setEditable(true);
    m_place->setInsertPolicy(QComboBox::NoInsert);
    m_place->setCompleter(nullptr); // a new name stays as typed
    m_place->lineEdit()->setMaxLength(int(osc::spoolman::MaxLocation));
    //: no location
    m_place->lineEdit()->setPlaceholderText(tr("none"));
    m_place->addItems(places);
    m_place->setCurrentIndex(int(places.indexOf(corebridge::fromStd(spool.core.location))));
    auto *root = new QVBoxLayout(this);
    root->setSpacing(14);
    root->addWidget(ui::labelled(tr("Location"), m_place, this));
    root->addWidget(ui::mutedLabel(tr("Choose one or type a new name."), this));
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Save, this);
    ui::makePrimary(buttons->button(QDialogButtonBox::Save));
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    m_place->setFocus();
    m_place->lineEdit()->selectAll();
}

QString LocationDialog::location() const
{
    return m_place->currentText();
}

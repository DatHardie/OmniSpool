#include "weighdialog.h"

#include "core/corebridge.h"
#include "uihelpers.h"
#include "widgets.h"

#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

constexpr double Unset = -1;

// Grams, without ",0"
class GramBox : public QDoubleSpinBox
{
public:
    explicit GramBox(QWidget *parent)
        : QDoubleSpinBox(parent)
    {
        setDecimals(1);
        setRange(Unset, 99999);
        setSpecialValueText(u" "_s);
        setValue(Unset);
        setSuffix(u" g"_s);
        setButtonSymbols(QAbstractSpinBox::NoButtons);
    }
    QString textFromValue(double value) const override
    {
        QString text = QDoubleSpinBox::textFromValue(value);
        if (text.endsWith(locale().decimalPoint() + u'0'))
            text.chop(2);
        return text;
    }
};

} // namespace

WeighDialog::WeighDialog(const SpoolmanSpool &spool, QWidget *parent)
    : QDialog(parent)
    , m_spool(spool)
    , m_scale(new GramBox(this))
    , m_empty(new GramBox(this))
    , m_left(new QLabel(this))
    , m_note(new QLabel(this))
{
    setObjectName(u"weighDialog"_s);
    setWindowTitle(tr("Weigh spool %1").arg(spool.id));
    setMinimumWidth(440);
    m_scale->setObjectName(u"weighScale"_s);
    m_empty->setObjectName(u"weighEmpty"_s);
    m_left->setObjectName(u"weighLeft"_s);
    m_note->setObjectName(u"weighNote"_s);
    if (spool.core.values.emptySpool)
        m_empty->setValue(*spool.core.values.emptySpool);
    m_shownEmpty = m_empty->value();
    auto *root = new QVBoxLayout(this);
    root->setSpacing(14);
    QGridLayout *fields = ui::fieldGrid(2);
    fields->addWidget(ui::labelled(tr("Weight on the scale"), m_scale, this), 0, 0);
    fields->addWidget(ui::labelled(tr("Empty spool"), m_empty, this), 0, 1);
    root->addLayout(fields);
    ui::scaleFont(m_left, 1.35);
    m_note->setForegroundRole(QPalette::PlaceholderText);
    auto *left = new QHBoxLayout;
    left->setSpacing(8);
    left->addWidget(m_left);
    left->addWidget(m_note, 1);
    root->addLayout(left);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Save, this);
    m_save = ui::makePrimary(buttons->button(QDialogButtonBox::Save));
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    for (QDoubleSpinBox *box : {m_scale, m_empty})
        connect(box, &QDoubleSpinBox::valueChanged, this, &WeighDialog::updateLeft);
    updateLeft();
    m_scale->setFocus();
    m_scale->selectAll();
}

double WeighDialog::scale() const
{
    return m_scale->value();
}

double WeighDialog::emptySpool() const
{
    // Not touched: no change for Spoolman
    const bool same = m_spool.core.values.emptySpool && m_empty->value() == m_shownEmpty;
    return same ? *m_spool.core.values.emptySpool : m_empty->value();
}

void WeighDialog::updateLeft()
{
    const auto grams = [this](double value) { return locale().toString(value, 'f', 0); };
    const bool given = scale() >= 0 && emptySpool() >= 0;
    const QString problem = given ? corebridge::toQString(osc::spoolman::weighProblem(m_spool.core, scale(), emptySpool()))
                                  : QString();
    const bool valid = given && problem.isEmpty();
    const std::optional<double> &before = m_spool.remainingWeight;
    //: %1 = grams
    m_left->setText(tr("Remaining: %1 g").arg(valid ? grams(osc::spoolman::netWeight(scale(), emptySpool())) : u"–"_s));
    m_note->setText(!problem.isEmpty() ? problem : before ? tr("before: %1 g").arg(grams(*before)) : QString());
    m_save->setEnabled(valid);
}

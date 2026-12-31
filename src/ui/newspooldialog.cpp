#include "newspooldialog.h"

#include "core/corebridge.h"
#include "theme.h"
#include "uihelpers.h"
#include "widgets.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;
namespace spoolman = osc::spoolman;
using spoolman::Choice;

namespace {

constexpr int RowExtra = 18; // height beyond the text
constexpr int RowGap = 7;
constexpr int RowsInView = 5;
constexpr int Side = 11;

class ColorCircle : public QWidget
{
public:
    ColorCircle(const QColor &color, QWidget *parent)
        : QWidget(parent)
        , m_color(color)
    {
        setFixedSize(42, 42);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        ui::paintColors(&painter, QRectF(rect()).adjusted(1, 1, -1, -1),
                        m_color.isValid() ? QList<QColor>{m_color} : QList<QColor>());
    }

private:
    QColor m_color;
};

// Name left, what happens right
class ChoiceRow : public QAbstractButton
{
public:
    ChoiceRow(const QString &name, const QString &note, const QString &detail, QWidget *parent)
        : QAbstractButton(parent)
        , m_detail(detail)
    {
        setAccessibleName(name); // no text(): "&" would underline
        setAccessibleDescription(note);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }
    // Long names are cut
    QSize sizeHint() const override
    {
        return {noteWidth() + 160, fontMetrics().height() * (m_detail.isEmpty() ? 1 : 2) + RowExtra};
    }
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        // Else Enter would create; a checked row may
        if (!isCheckable() && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter))
            click();
        else
            QAbstractButton::keyPressEvent(event);
    }
    void resizeEvent(QResizeEvent *) override
    {
        const int room = width() - 2 * Side - noteWidth();
        m_shown = fontMetrics().elidedText(accessibleName(), Qt::ElideMiddle, room);
        m_shownDetail = fontMetrics().elidedText(m_detail, Qt::ElideMiddle, room);
        const bool whole = m_shown == accessibleName() && m_shownDetail == m_detail;
        setToolTip(whole ? QString() : m_detail.isEmpty() ? accessibleName() : accessibleName() + u'\n' + m_detail);
    }
    void paintEvent(QPaintEvent *) override
    {
        const theme::Colors &c = theme::colors();
        const QRectF box(rect());
        QColor fill = isChecked() ? c.selected : theme::fieldColor(this);
        if (isEnabled() && underMouse())
            fill = theme::mixed(fill, c.text, 0.07);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(isChecked() ? QPen(c.accent, 2) : QPen(Qt::NoPen));
        painter.setBrush(fill);
        painter.drawRoundedRect(isChecked() ? box.adjusted(1, 1, -1, -1) : box, 9, 9);
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange))
            ui::paintRing(&painter, isChecked() ? box.adjusted(4, 4, -4, -4) : box, isChecked() ? 6 : 9);
        const QRect line = rect().adjusted(Side, 0, -Side, 0);
        painter.setPen(c.muted);
        painter.drawText(line, Qt::AlignRight | Qt::AlignVCenter, accessibleDescription());
        const int height = fontMetrics().height();
        if (!m_detail.isEmpty())
            painter.drawText(line.adjusted(0, line.center().y() + 1, 0, 0), Qt::AlignLeft | Qt::AlignTop,
                             m_shownDetail);
        painter.setPen(isEnabled() ? c.text : c.muted);
        const QRect upper(line.left(), line.center().y() - height + 1, line.width(), height);
        painter.drawText(m_detail.isEmpty() ? line : upper, Qt::AlignLeft | Qt::AlignVCenter, m_shown);
    }

private:
    int noteWidth() const
    {
        const int width = fontMetrics().horizontalAdvance(accessibleDescription());
        return width > 0 ? width + 12 : 0;
    }

    QString m_detail; // below the name
    QString m_shown, m_shownDetail;
};

QString grams(double value)
{
    return QString::number(qRound(value));
}

// Empty: unknown
class WeightBox : public QSpinBox
{
public:
    using QSpinBox::QSpinBox;

protected:
    QValidator::State validate(QString &text, int &pos) const override
    {
        return isBare(text) ? QValidator::Acceptable : QSpinBox::validate(text, pos);
    }
    int valueFromText(const QString &text) const override { return isBare(text) ? 0 : QSpinBox::valueFromText(text); }

private:
    bool isBare(QString text) const { return text.remove(suffix().trimmed()).trimmed().isEmpty(); }
};

} // namespace

NewSpoolDialog::NewSpoolDialog(const spoolman::Offer &offer, QWidget *parent)
    : QDialog(parent)
    , m_offer(offer)
    , m_rows(new QWidget(this))
    , m_group(new QButtonGroup(this))
    , m_weight(new WeightBox(this))
    , m_note(new QLabel(this))
{
    setObjectName(u"newSpoolDialog"_s);
    setWindowTitle(tr("New spool"));
    auto *root = new QVBoxLayout(this);
    root->setSpacing(14);

    const osc::filamenttag::TagValues &tag = m_offer.tag;
    auto *head = new QHBoxLayout;
    head->setSpacing(12);
    head->addWidget(new ColorCircle(ui::codeColor(corebridge::fromStd(tag.hex)), this));
    auto *lines = new QVBoxLayout;
    lines->setSpacing(1);
    const auto line = [lines](QLabel *label, const QString &name) {
        label->setObjectName(name);
        label->setTextFormat(Qt::PlainText); // names from outside
        label->setWordWrap(true);
        lines->addWidget(label);
        return label;
    };
    const QString product = corebridge::fromStd(spoolman::productName(tag.brand, tag.product(), {}));
    const QString color = corebridge::fromStd(tag.color);
    const QString name = !color.isEmpty()     ? color
                         : !product.isEmpty() ? product
                                              : u'#' + corebridge::fromStd(tag.rgb());
    ui::scaleFont(line(new QLabel(ui::breakable(name), this), u"newSpoolName"_s), 1.1);
    if (!color.isEmpty() && !product.isEmpty())
        //: %1 = "Prusament PETG"
        line(ui::mutedLabel(ui::breakable(tr("%1, from the tag on the reader").arg(product)), this),
             u"newSpoolProduct"_s);
    lines->insertStretch(0); // spare height around both lines
    lines->addStretch();
    head->addLayout(lines, 1);
    root->addLayout(head);

    m_rowsLayout = new QVBoxLayout(m_rows);
    m_rowsLayout->setContentsMargins(0, 0, 0, 0);
    m_rowsLayout->setSpacing(RowGap);
    m_area = ui::scrollArea(m_rows);
    m_area->setFocusPolicy(Qt::NoFocus); // its rows have it
    m_area->setMinimumWidth(404); // of the dialog, unless a name needs more
    root->addWidget(ui::labelled(tr("Filament in Spoolman"), m_area, this));

    m_weight->setObjectName(u"newSpoolWeight"_s);
    m_weight->setRange(0, spoolman::MaxWeight);
    m_weight->setSpecialValueText(u" "_s); // unknown
    m_weight->setSuffix(u" g"_s);
    m_weight->setButtonSymbols(QAbstractSpinBox::NoButtons);
    QGridLayout *fields = ui::fieldGrid(2);
    fields->addWidget(ui::labelled(tr("Weight"), m_weight, this), 0, 0);
    root->addLayout(fields);

    m_note->setObjectName(u"newSpoolNote"_s);
    m_note->setTextFormat(Qt::PlainText);
    m_note->setWordWrap(true);
    root->addWidget(m_note);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Close, this);
    m_cancel = buttons->button(QDialogButtonBox::Cancel);
    m_close = buttons->button(QDialogButtonBox::Close);
    m_create = ui::makePrimary(buttons->addButton(QString(), QDialogButtonBox::AcceptRole));
    m_create->setObjectName(u"newSpoolCreate"_s);
    root->addWidget(buttons);
    ui::fitHeight(this);

    connect(buttons, &QDialogButtonBox::accepted, this, &NewSpoolDialog::createWanted);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_weight, &QSpinBox::valueChanged, this, &NewSpoolDialog::updateState);
    connect(m_group, &QButtonGroup::idToggled, this, [this](int id, bool on) {
        if (!on)
            return;
        m_area->ensureWidgetVisible(m_group->button(id), 0, 0); // chosen with the arrow keys
        showStart();
        updateState();
    });
    showChoices(m_offer.choices, m_offer.chosen);
}

const Choice &NewSpoolDialog::choice() const
{
    return m_choices[size_t(m_group->checkedId())];
}

int NewSpoolDialog::weight() const
{
    return m_weight->value();
}

void NewSpoolDialog::showChoices(std::vector<Choice> choices, int chosen)
{
    qDeleteAll(m_rows->findChildren<QAbstractButton *>(Qt::FindDirectChildrenOnly));
    m_choices = std::move(choices);
    const auto add = [this](const QString &name, const QString &note, const QString &detail = {}) {
        auto *row = new ChoiceRow(name, note, detail, m_rows);
        m_rowsLayout->addWidget(row);
        row->show(); // counts for the height below
        return row;
    };
    const bool several = std::count_if(m_choices.begin(), m_choices.end(), [](const Choice &c) {
        return c.kind == Choice::Kind::Filament;
    }) > 1;
    for (size_t i = 0; i < m_choices.size(); ++i) {
        const Choice &c = m_choices[i];
        const QString name = corebridge::fromStd(spoolman::choiceName(c, true));
        ChoiceRow *row = nullptr;
        switch (c.kind) {
        case Choice::Kind::Filament:
            //: the filament
            row = add(name, tr("in Spoolman"));
            break;
        case Choice::Kind::Spool: {
            const std::optional<double> &left = c.spool.remainingWeight;
            const QString weight = left ? grams(*left) : QString();
            if (c.spool.isTagged())
                //: %1 = spool number, %2 = grams
                row = add(left ? tr("Spool %1, %2 g left").arg(c.spool.id).arg(weight) : tr("Spool %1").arg(c.spool.id),
                          //: the spool gets this one, too
                          tr("second tag"), several ? name : QString());
            else
                //: %1 = spool number, %2 = grams
                row = add(left ? tr("Spool %1 without a tag, %2 g left").arg(c.spool.id).arg(weight)
                               : tr("Spool %1 without a tag").arg(c.spool.id),
                          //: the spool to the tag
                          tr("only link"), several ? name : QString());
            break;
        }
        case Choice::Kind::New:
            //: the filament
            row = add(name, tr("new"));
            break;
        }
        row->setObjectName(u"newSpoolChoice"_s);
        row->setCheckable(true);
        m_group->addButton(row, int(i));
    }
    if (!m_offer.filaments.empty()) {
        ChoiceRow *other = add(tr("Other filament in Spoolman..."), {});
        other->setObjectName(u"newSpoolOther"_s);
        connect(other, &QAbstractButton::clicked, this, &NewSpoolDialog::chooseOther);
    }
    m_area->setFixedHeight(std::min(m_rowsLayout->sizeHint().height(),
                                    RowsInView * (fontMetrics().height() + RowExtra + RowGap) - RowGap));
    m_area->parentWidget()->setVisible(m_rowsLayout->count() > 0);
    // With the Tab key before the weight
    QWidget *before = m_area;
    for (int i = 0; i < m_rowsLayout->count(); ++i) {
        setTabOrder(before, m_rowsLayout->itemAt(i)->widget());
        before = m_rowsLayout->itemAt(i)->widget();
    }
    setTabOrder(before, m_weight);
    if (QAbstractButton *row = m_group->button(chosen)) {
        row->setChecked(true);
        row->setFocus();
        // After the layout has its new size
        QTimer::singleShot(0, row, [this, row] { m_area->ensureWidgetVisible(row, 0, 0); });
    } else if (m_rowsLayout->count() > 0) {
        m_rowsLayout->itemAt(0)->widget()->setFocus(); // choosing comes first
    }
    updateState();
}

// A typed weight stays
void NewSpoolDialog::showStart()
{
    const bool links = choice().kind == Choice::Kind::Spool;
    const int start = links ? 0 : qRound(spoolman::startWeight(m_offer, choice()));
    if (m_weight->value() == m_start)
        m_weight->setValue(start);
    m_start = start;
}

void NewSpoolDialog::updateState()
{
    const bool chosen = m_group->checkedId() >= 0;
    const bool links = chosen && choice().kind == Choice::Kind::Spool;
    const bool open = !m_saving && !m_failed;
    m_rows->setEnabled(open);
    m_weight->setEnabled(open && !links); // the spool has its own
    m_create->setEnabled(chosen && !m_saving);
    m_create->setText(m_failed ? tr("Try again") : links ? tr("Link") : tr("Create"));
    m_create->setToolTip(chosen ? QString() : tr("Choose a filament first."));
    m_cancel->setVisible(!m_failed);
    m_close->setVisible(m_failed);
    for (QPushButton *leave : {m_cancel, m_close})
        leave->setEnabled(!m_saving);
    QString note;
    if (m_saving)
        note = tr("Saving in Spoolman ...");
    else if (m_failed)
        note = ui::breakable(m_failure);
    else if (!chosen)
        note = corebridge::toQString(m_offer.problem);
    else if (const auto left = osc::filamenttag::gramsLeft(std::to_string(weight()), m_offer.tag.remaining);
             left && !links)
        //: %1 = grams
        note = tr("%1 g left, from the tag").arg(*left);
    m_note->setText(note);
}

void NewSpoolDialog::chooseOther()
{
    auto *dialog = new QDialog(this);
    dialog->setObjectName(u"filamentDialog"_s);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Other filament"));
    dialog->setMinimumSize(440, 440);
    auto *search = new QLineEdit(dialog);
    search->setObjectName(u"filamentSearch"_s);
    search->setPlaceholderText(tr("Search"));
    search->setClearButtonEnabled(true);
    auto *list = new QListWidget(dialog);
    list->setObjectName(u"filamentList"_s);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, dialog);
    QPushButton *choose = ui::makePrimary(buttons->addButton(tr("Choose"), QDialogButtonBox::AcceptRole));
    choose->setObjectName(u"filamentChoose"_s);
    auto *root = new QVBoxLayout(dialog);
    root->setSpacing(14);
    root->addWidget(search);
    root->addWidget(list, 1);
    root->addWidget(buttons);

    const auto update = [list, choose] { choose->setEnabled(!list->selectedItems().isEmpty()); };
    const auto fill = [this, search, list, update] {
        list->clear();
        const std::vector<int> found = spoolman::searchFilaments(m_offer.filaments, corebridge::toStd(search->text()));
        for (const int i : found) {
            const spoolman::Filament &f = m_offer.filaments[size_t(i)];
            const QString name = corebridge::fromStd(spoolman::productName(f.vendor, f.material, f.name));
            QString text = u'#' + QString::number(f.id) + (name.isEmpty() ? QString() : u' ' + name);
            if (f.values.weight > 0)
                text += ", "_L1 + grams(f.values.weight) + " g"_L1;
            (new QListWidgetItem(text, list))->setData(Qt::UserRole, f.id);
        }
        if (found.empty())
            (new QListWidgetItem(tr("No filament found"), list))->setFlags(Qt::NoItemFlags);
        if (found.size() == 1) // Enter takes it
            list->setCurrentRow(0);
        update(); // no signal after clear()
    };
    connect(search, &QLineEdit::textChanged, list, fill);
    connect(list, &QListWidget::itemSelectionChanged, choose, update);
    connect(list, &QListWidget::itemDoubleClicked, choose, &QPushButton::click); // off: nothing chosen
    connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    connect(dialog, &QDialog::accepted, this,
            [this, list] { takeFilament(list->selectedItems().constFirst()->data(Qt::UserRole).toInt()); });
    fill();
    search->setFocus();
    dialog->open();
}

void NewSpoolDialog::takeFilament(int id)
{
    std::vector<Choice> rows = m_offer.choices;
    auto row = std::find_if(rows.begin(), rows.end(), [id](const Choice &c) {
        return c.kind == Choice::Kind::Filament && c.filament.id == id;
    });
    if (row == rows.end()) {
        const auto filament = std::find_if(m_offer.filaments.begin(), m_offer.filaments.end(),
                                           [id](const spoolman::Filament &f) { return f.id == id; });
        const std::vector<Choice> more = spoolman::choicesOf(m_offer, *filament);
        row = rows.insert(rows.end(), more.begin(), more.end());
    }
    const int chosen = int(row - rows.begin());
    showChoices(std::move(rows), chosen);
}

void NewSpoolDialog::begin()
{
    m_saving = true;
    updateState();
}

void NewSpoolDialog::end(const SpoolmanLink::Result &result, int spoolId)
{
    m_saving = false;
    m_changed = m_changed || result.sent || result.spoolId > 0;
    if (spoolId > 0)
        m_spoolId = spoolId;
    if (result.ok())
        return accept();
    if (ui::outcomeOf(false, result.code) == ui::Outcome::Failed) { // else declined
        m_failed = true;
        m_failure = result.message;
    }
    updateState();
}

void NewSpoolDialog::reject()
{
    if (!m_saving)
        QDialog::reject();
}

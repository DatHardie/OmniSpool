#include "filamentchecks.h"

#include "core/filamentcheck.h"
#include "core/filamentcolors.h"
#include "core/openspool.h"
#include "uihelpers.h"

#include <QColor>
#include <QComboBox>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// Full opacity like the lists: 6 digits
QString opaqueHex(const QString &text)
{
    const QString hex = openspool::normalizeHex(text);
    return hex.size() == 8 && hex.endsWith("FF"_L1) ? hex.first(6) : hex;
}

QList<FilamentChecks *> s_forms; // all open ones

} // namespace

FilamentChecks::FilamentChecks(FilamentDb *db, const Fields &fields, QWidget *dialogParent)
    : QObject(dialogParent), m_db(db), m_fields(fields), m_dialogParent(dialogParent),
      m_hexPause(new QTimer(this))
{
    s_forms << this;
    // Checks choices, not keystrokes
    // Focus leaves on press: dialogs await the release
    // Combos with matching text emit activated on blur
    if (QComboBox *type = m_fields.type) {
        connect(type, &QComboBox::activated, this, [this] { later([this] { checkType(true); }); });
        connect(type->lineEdit(), &QLineEdit::editingFinished, this,
                [this] { later([this] { checkType(false); }); });
    }
    if (QComboBox *material = m_fields.material) {
        connect(material, &QComboBox::activated, this,
                [this] { later([this] { checkMaterial(true); }); });
        connect(material->lineEdit(), &QLineEdit::editingFinished, this,
                [this] { later([this] { checkMaterial(false); }); });
        connect(material, &QComboBox::currentTextChanged, this, [this] { m_checkedColor.clear(); });
    }
    if (QComboBox *color = m_fields.color) {
        connect(color, &QComboBox::activated, this, [this] { later([this] { checkColor(true); }); });
        connect(color->lineEdit(), &QLineEdit::editingFinished, this, [this] {
            later([this] {
                takeColorCode();
                checkColor(false);
            });
        });
        connect(color, &QComboBox::currentTextChanged, this, &FilamentChecks::updateDeleteButton);
    }
    if (m_fields.hex) {
        m_hexPause->setSingleShot(true);
        m_hexPause->setInterval(HexPauseMs);
        connect(m_fields.hex, &QLineEdit::textEdited, m_hexPause, qOverload<>(&QTimer::start));
        connect(m_fields.hex, &QLineEdit::textEdited, this, [this] { m_filledHex.clear(); });
        connect(m_hexPause, &QTimer::timeout, this,
                [this] { later([this] { checkHex(); }); });
        connect(m_fields.hex, &QLineEdit::editingFinished, this, [this] {
            m_hexPause->stop();
            later([this] { checkHex(); });
        });
    }
    if (m_fields.brand) {
        connect(m_fields.brand, &QComboBox::currentTextChanged, this, [this] {
            m_checkedMaterial.clear();
            m_checkedColor.clear();
            updateDeleteButton();
        });
    }
    if (m_fields.deleteColor) {
        connect(m_fields.deleteColor, &QAbstractButton::clicked, this,
                &FilamentChecks::deleteOwnColor);
        updateDeleteButton();
    }
}

FilamentChecks::~FilamentChecks()
{
    s_forms.removeOne(this);
}

// Writing checks again anyway
void FilamentChecks::later(std::function<void()> check)
{
    ui::whenInputFree(this, [this, check] {
        const QWidget *form = m_dialogParent;
        if (form && form->window()->isVisible() && !form->isVisible())
            return; // tab switched meanwhile
        check();
    });
}

QString FilamentChecks::text(QComboBox *combo) const
{
    return combo ? combo->currentText().trimmed() : QString();
}

void FilamentChecks::fillColors(const QString &shown)
{
    QComboBox *combo = m_fields.color;
    if (!combo)
        return;
    const QSignalBlocker blocker(combo);
    combo->clear();
    const auto add = [this, combo](const ColorEntry &c, const QString &tip) {
        if (combo->findText(c.name, Qt::MatchFixedString) >= 0)
            return; // the first one counts, see FilamentDb::find()
        combo->addItem(c.name);
        const int index = combo->count() - 1;
        const QColor color(u'#' + codeOf(c).left(6));
        if (color.isValid())
            combo->setItemData(index, color, Qt::DecorationRole);
        if (!tip.isEmpty())
            combo->setItemData(index, tip, Qt::ToolTipRole);
    };
    const QString brand = text(m_fields.brand);
    const QString material = text(m_fields.material);
    // Without a material not all of the brand
    if (!m_fields.material || !material.isEmpty()) {
        for (const ColorEntry &c : m_db->colorsFor(brand, material))
            add(c, {});
    }
    const QList<ColorEntry> own = filamentcolors::ownColors(brand, material);
    if (!own.isEmpty() && combo->count() > 0)
        combo->insertSeparator(combo->count());
    for (const ColorEntry &c : own)
        add(c, tr("Own color, saved on this computer"));
    combo->setCurrentIndex(-1);
    combo->setEditText(shown);
    updateDeleteButton();
}

bool FilamentChecks::checkAll()
{
    takeColorCode();
    const QString color = text(m_fields.color);
    checkType(false);
    checkMaterial(false);
    if (text(m_fields.color) != color) {
        fillColors(color); // a new material emptied it
        emit formChanged();
    }
    if (!checkColor(false))
        return false;
    checkHex();
    return true;
}

void FilamentChecks::accept()
{
    m_checkedType = text(m_fields.type);
    m_checkedMaterial = text(m_fields.material);
    m_checkedColor = text(m_fields.color);
    m_checkedHex = m_fields.hex ? m_fields.hex->text().trimmed() : QString();
    m_filledHex.clear();
    m_readColor.clear();
    m_filledType.clear();
    updateDeleteButton();
}

void FilamentChecks::writing()
{
    m_writtenColor.reset();
    if (!m_fields.hex)
        return;
    const OwnColor color{text(m_fields.brand), text(m_fields.material), text(m_fields.color),
                         opaqueHex(m_fields.hex->text())};
    if (!color.brand.isEmpty() && !color.material.isEmpty() && !color.name.isEmpty()
        && (color.hex.size() == 6 || (m_fields.translucent && color.hex.size() == 8)) && !knownColor(color.name))
        m_writtenColor = color;
}

void FilamentChecks::written(bool ok)
{
    const std::optional<OwnColor> color = std::exchange(m_writtenColor, std::nullopt);
    if (!ok || !color)
        return;
    filamentcolors::saveOwnColor(color->brand, color->material, color->name, color->hex);
    fillColors(text(m_fields.color));
    emit formChanged();
    refreshOthers();
}

void FilamentChecks::refreshOthers()
{
    for (FilamentChecks *form : std::as_const(s_forms)) {
        if (form == this)
            continue;
        form->fillColors(form->text(form->m_fields.color));
        emit form->formChanged();
    }
}

QString FilamentChecks::codeOf(const std::optional<ColorEntry> &color) const
{
    if (!color)
        return {};
    // Transparency in the lists is unclear
    const bool own = m_fields.translucent && ownColor(color->name);
    return own ? openspool::normalizeHex(color->hex) : color->rgb();
}

void FilamentChecks::setType(const QString &type)
{
    m_filledType = type;
    m_fields.type->setEditText(type);
}

QString FilamentChecks::brandAndColor() const
{
    return text(m_fields.brand) + u'\n' + text(m_fields.color);
}

void FilamentChecks::checkRead()
{
    const QString type = text(m_fields.type);
    const QString material = text(m_fields.material);
    // Printers use the type
    if (m_fields.type && m_fields.material && !openspool::typeFitsMaterial(type, material)) {
        {
            const QSignalBlocker blocker(m_fields.material);
            m_fields.material->setEditText(QString());
        }
        fillColors(text(m_fields.color));
        emit formChanged();
        //: %1 = material, %2 = filament type
        emit logMessage(tr("Material %1 left out: it does not fit the filament type %2.")
                            .arg(material, type));
    }
    if (m_fields.color && m_fields.hex) {
        const QString color = text(m_fields.color);
        const QString hex = opaqueHex(m_fields.hex->text());
        const std::optional<ColorEntry> known = knownColor(color);
        const QString knownHex = codeOf(known);
        if (!hex.isEmpty() && !knownHex.isEmpty() && hex != knownHex) {
            //: %1 = color code, %2 = color, %3 = color code in the list
            emit logMessage(tr("The tag has the color code %1 for %2; the color list has %3.")
                                .arg(hex, color, knownHex));
        }
    }
    accept();
    m_filledHex = m_checkedHex;
    m_readColor = brandAndColor();
}

void FilamentChecks::checkType(bool picked)
{
    if (!m_fields.type || !m_fields.material)
        return;
    const QString type = text(m_fields.type);
    const QString material = text(m_fields.material);
    if (m_checking || (!picked && type == m_checkedType))
        return;
    if (type != m_filledType)
        m_filledType.clear();
    // Asked before for this pair
    const bool decided = type == m_checkedType && material == m_checkedMaterial;
    m_checking = true;
    const QString hint = openspool::typeHint(type, material);
    if (hint.isEmpty()) {
        if (!type.isEmpty() && material.isEmpty())
            setMaterialForType(type);
    } else if (!decided) {
        const QString match = openspool::materialForType(type, materialItems());
        QString message = hint;
        if (match.isEmpty())
            message += u"\n\n"_s + noMaterialListText(type);
        message += u"\n\n"_s + tr("Tag readers choose the printer profile by the filament type.");
        //: %1 = material
        if (!keepBoth(tr("Filament type and material"), message,
                      tr("Use material %1").arg(match.isEmpty() ? type : match)))
            setMaterialForType(type);
    }
    m_checkedType = text(m_fields.type);
    m_checkedMaterial = text(m_fields.material);
    m_checking = false;
}

void FilamentChecks::checkMaterial(bool picked)
{
    if (!m_fields.type || !m_fields.material)
        return;
    QString type = text(m_fields.type);
    const QString material = text(m_fields.material);
    if (m_checking || (!picked && material == m_checkedMaterial))
        return;
    // Asked before for this pair
    const bool decided = type == m_checkedType && material == m_checkedMaterial;
    m_checking = true;
    const QString matching = openspool::typeForMaterial(material);
    // Nobody chose the type of the last material
    if (!material.isEmpty() && !type.isEmpty() && type == m_filledType) {
        setType(matching);
        type = matching;
    }
    if (!material.isEmpty() && matching.isEmpty()) {
        if (type.isEmpty() && !decided)
            emit logMessage(tr("No filament type known for \"%1\": choose one.").arg(material));
    } else if (!material.isEmpty() && type.isEmpty()) {
        setType(matching);
    } else if (!decided && !openspool::typeFitsMaterial(type, material)) {
        //: %1 = material, %2 = filament type
        const QString message = tr("The material %1 does not fit the filament type %2.")
                                    .arg(material, type)
                                + u"\n\n"_s
                                + tr("Tag readers choose the printer profile by the filament "
                                     "type.");
        //: %1 = filament type
        if (!keepBoth(tr("Filament type and material"), message,
                      tr("Use filament type %1").arg(matching)))
            setType(matching);
    }
    m_checkedType = text(m_fields.type);
    m_checkedMaterial = text(m_fields.material);
    m_checking = false;
}

// Code of the color picked before, not typed
bool FilamentChecks::isListedCode(const QString &hex) const
{
    const std::optional<ColorEntry> before = knownColor(m_checkedColor);
    return (hex == m_filledHex && m_readColor.isEmpty())
           || (before && !codeOf(before).isEmpty() && codeOf(before) == opaqueHex(hex));
}

// False if it cleared the color code
bool FilamentChecks::checkColor(bool picked)
{
    if (!m_fields.color || !m_fields.hex)
        return true;
    const QString color = text(m_fields.color);
    const QString hexText = m_fields.hex->text().trimmed();
    if (m_checking || (!picked && color == m_checkedColor))
        return true;
    // Asked before for this pair
    const bool decided = color == m_checkedColor && hexText == m_checkedHex;
    m_checking = true;
    bool kept = true;
    const std::optional<ColorEntry> known = knownColor(color);
    const QString knownHex = codeOf(known);
    if (known && knownHex.isEmpty()) {
        // The color of the tag keeps its code
        const bool filled = !m_filledHex.isEmpty() && hexText == m_filledHex && brandAndColor() != m_readColor;
        const bool open = known->hex.isEmpty()
                              ? filled || hexText.isEmpty()
                              : openspool::normalizeHex(hexText) != openspool::normalizeHex(known->hex);
        if (!decided && open) {
            // Not the code of the color picked before
            if (filled) {
                m_fields.hex->clear();
                m_filledHex.clear();
                kept = false;
            }
            if (known->hex.isEmpty())
                //: %1 = color
                emit logMessage(tr("Enter the color code for %1 yourself: the list has none.").arg(color));
            else
                //: %1 = color, %2 = color code with 8 digits
                emit logMessage(tr("Enter the color code for %1 yourself: the list has only %2, with unclear "
                                   "transparency.")
                                    .arg(color, known->hex));
        }
    } else if (!knownHex.isEmpty() && (hexText.isEmpty() || isListedCode(hexText))) {
        m_fields.hex->setText(knownHex);
        m_filledHex = knownHex;
        m_readColor.clear();
    } else if (!knownHex.isEmpty() && !decided && opaqueHex(hexText) != knownHex) {
        if (!keepBoth(tr("Color and color code"), filamentcheck::colorHint(hexText, color, knownHex),
                      tr("Use color code %1").arg(knownHex))) {
            m_fields.hex->setText(knownHex);
            m_filledHex = knownHex;
            m_readColor.clear();
        }
    }
    m_checkedColor = text(m_fields.color);
    m_checkedHex = m_fields.hex->text().trimmed();
    m_checking = false;
    return kept;
}

void FilamentChecks::checkHex()
{
    if (!m_fields.color || !m_fields.hex)
        return;
    const QString hexText = m_fields.hex->text().trimmed();
    if (m_checking || hexText == m_checkedHex)
        return;
    m_checking = true;
    const QString color = text(m_fields.color);
    const QString hex = openspool::normalizeHex(hexText);
    const std::optional<ColorEntry> known = knownColor(color);
    const QString knownHex = codeOf(known);
    // Only codes the tag can take
    if (hex.size() == 6 && !knownHex.isEmpty() && hex != knownHex) {
        const QString name = askColorName(color, knownHex, hex);
        if (!name.isEmpty()) {
            const QString brand = text(m_fields.brand);
            const QString material = text(m_fields.material);
            filamentcolors::saveOwnColor(brand, material, name, hex);
            fillColors();
            {
                // Keep temperatures of the base color
                const QSignalBlocker blocker(m_fields.color);
                m_fields.color->setEditText(name);
            }
            updateDeleteButton();
            emit formChanged();
            refreshOthers();
        }
    }
    m_checkedColor = text(m_fields.color);
    m_checkedHex = m_fields.hex->text().trimmed();
    m_checking = false;
}

// A code typed as color name moves over
void FilamentChecks::takeColorCode()
{
    if (!m_fields.color || !m_fields.hex)
        return;
    const QString typed = text(m_fields.color);
    if (m_fields.color->findText(typed, Qt::MatchFixedString) >= 0
        || openspool::normalizeHex(typed).isEmpty())
        return; // list names win
    m_fields.color->setEditText(QString());
    m_fields.hex->setText(openspool::normalizeHex(typed));
    //: %1 = typed text
    emit logMessage(tr("\"%1\" is a color code; it was moved to the color code field.").arg(typed));
}

void FilamentChecks::deleteOwnColor()
{
    const QString name = text(m_fields.color);
    const std::optional<ColorEntry> own = ownColor(name);
    if (!own)
        return;
    const QString brand = text(m_fields.brand);
    const QString material = text(m_fields.material);
    //: %1 = color name, %2 = brand, %3 = material
    QMessageBox box(QMessageBox::Question, tr("Delete own color"),
                    ui::breakable(tr("Delete the own color %1 of %2 %3?").arg(name, brand, material)),
                    QMessageBox::NoButton, m_dialogParent);
    QPushButton *remove = box.addButton(tr("Delete"), QMessageBox::DestructiveRole);
    QPushButton *keep = box.addButton(QMessageBox::Cancel);
    box.setDefaultButton(keep);
    box.setEscapeButton(keep);
    box.exec();
    if (box.clickedButton() != remove)
        return;
    filamentcolors::removeOwnColor(brand, material, name);
    fillColors();
    {
        const QSignalBlocker blocker(m_fields.color);
        m_fields.color->setEditText(name);
    }
    const QString type = m_filledType;
    accept();
    m_filledType = type;
    emit formChanged();
    refreshOthers();
}

void FilamentChecks::updateDeleteButton()
{
    if (!m_fields.deleteColor)
        return;
    const bool own = ownColor(text(m_fields.color)).has_value();
    m_fields.deleteColor->setEnabled(own);
    m_fields.deleteColor->setToolTip(own ? m_fields.deleteColor->accessibleName() : tr("Only own colors can be deleted."));
}

std::optional<ColorEntry> FilamentChecks::ownColor(const QString &name) const
{
    return filamentcolors::ownColor(text(m_fields.brand), text(m_fields.material), name);
}

bool FilamentChecks::keepBoth(const QString &title, const QString &message, const QString &adjust)
{
    QMessageBox box(QMessageBox::Question, title, ui::breakable(message), QMessageBox::NoButton, m_dialogParent);
    QPushButton *keep = box.addButton(tr("Keep both"), QMessageBox::RejectRole);
    QPushButton *use = box.addButton(adjust, QMessageBox::AcceptRole);
    box.setDefaultButton(use);
    box.setEscapeButton(keep);
    box.exec();
    return box.clickedButton() != use;
}

// Empty if the user keeps both
QString FilamentChecks::askColorName(const QString &color, const QString &knownHex,
                                     const QString &hex)
{
    const QString question = filamentcheck::colorHint(hex, color, knownHex)
                             + u"\n\n"_s
                             + tr("Name of the new color:");
    QInputDialog dialog(m_dialogParent);
    dialog.setWindowTitle(tr("New color"));
    dialog.setOkButtonText(tr("Save as own color"));
    dialog.setCancelButtonText(tr("Keep both"));
    dialog.setTextValue(filamentcolors::nearestName(hex));
    QString problem;
    for (;;) {
        dialog.setLabelText(ui::breakable(problem.isEmpty() ? question : question + u"\n\n"_s + problem));
        if (auto *label = dialog.findChild<QLabel *>())
            label->setWordWrap(true); // names of any length
        if (dialog.exec() != QDialog::Accepted)
            return {};
        const QString name = dialog.textValue().trimmed();
        if (name.isEmpty())
            problem = tr("Enter a name.");
        else if (isListed(name))
            problem = tr("%1 is already in the list; choose another name.").arg(name);
        else
            return name;
    }
}

QStringList FilamentChecks::materialItems() const
{
    QStringList items; // materials of the brand
    for (int i = 0; i < m_fields.material->count(); ++i)
        items << m_fields.material->itemText(i);
    return items;
}

void FilamentChecks::setMaterialForType(const QString &type)
{
    QString material = openspool::materialForType(type, materialItems());
    if (material.isEmpty())
        material = type;
    m_fields.material->setEditText(material);
}

QString FilamentChecks::noMaterialListText(const QString &type) const
{
    const QString brand = text(m_fields.brand);
    if (brand.isEmpty())
        return tr("No brand is chosen, so there is no SpoolmanDB material list.");
    //: %1 = brand, %2 = filament type
    return tr("SpoolmanDB lists no material of %1 that fits the filament type %2.").arg(brand, type);
}

std::optional<ColorEntry> FilamentChecks::knownColor(const QString &name) const
{
    return filamentcheck::knownColor(*m_db, text(m_fields.brand), text(m_fields.material), name);
}

bool FilamentChecks::isListed(const QString &name) const
{
    const QList<ColorEntry> colors = m_db->colorsFor(text(m_fields.brand), text(m_fields.material));
    return std::any_of(colors.cbegin(), colors.cend(), [&name](const ColorEntry &c) {
        return c.name.compare(name, Qt::CaseInsensitive) == 0;
    });
}

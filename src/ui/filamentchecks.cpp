#include "filamentchecks.h"

#include "core/filamentcolors.h"
#include "core/openspool.h"
#include "uihelpers.h"

#include <QColor>
#include <QComboBox>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>

#include <algorithm>

using namespace Qt::StringLiterals;

FilamentChecks::FilamentChecks(FilamentDb *db, const Fields &fields, QWidget *dialogParent)
    : QObject(dialogParent), m_db(db), m_fields(fields), m_dialogParent(dialogParent),
      m_hexPause(new QTimer(this))
{
    // Check the user's choice, not every keystroke. Focus leaves on a mouse
    // press, so dialogs wait for the release. Editable combos also emit
    // activated on focus loss when the text matches an item.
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

void FilamentChecks::fillColors()
{
    QComboBox *combo = m_fields.color;
    if (!combo)
        return;
    const QSignalBlocker blocker(combo);
    combo->clear();
    const auto add = [combo](const ColorEntry &c, const QString &tip) {
        combo->addItem(c.name);
        const int index = combo->count() - 1;
        const QColor color(u'#' + c.rgb());
        if (color.isValid())
            combo->setItemData(index, color, Qt::DecorationRole);
        if (!tip.isEmpty())
            combo->setItemData(index, tip, Qt::ToolTipRole);
    };
    const QString brand = text(m_fields.brand);
    const QString material = text(m_fields.material);
    for (const ColorEntry &c : m_db->colorsFor(brand, material))
        add(c, {});
    const QList<ColorEntry> own = filamentcolors::ownColors(brand, material);
    if (!own.isEmpty() && combo->count() > 0)
        combo->insertSeparator(combo->count());
    for (const ColorEntry &c : own)
        add(c, tr("Own color, saved on this computer"));
    combo->setCurrentIndex(-1);
    updateDeleteButton();
}

bool FilamentChecks::checkAll()
{
    takeColorCode();
    return checkType(false) && checkMaterial(false) && checkColor(false) && checkHex();
}

void FilamentChecks::accept()
{
    m_checkedType = text(m_fields.type);
    m_checkedMaterial = text(m_fields.material);
    m_checkedColor = text(m_fields.color);
    m_checkedHex = m_fields.hex ? m_fields.hex->text().trimmed() : QString();
    m_filledHex.clear();
    updateDeleteButton();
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
        emit formChanged();
        //: %1 = material, %2 = filament type
        emit logMessage(tr("The material %1 on the tag does not fit the filament type %2; the "
                           "form keeps the type, which printers use.")
                            .arg(material, type));
    }
    if (m_fields.color && m_fields.hex) {
        const QString color = text(m_fields.color);
        const QString hex = openspool::normalizeHex(m_fields.hex->text());
        const std::optional<ColorEntry> known = knownColor(color);
        const QString knownHex = known ? known->rgb() : QString();
        if (!hex.isEmpty() && !knownHex.isEmpty() && hex != knownHex) {
            //: %1 = color code, %2 = color, %3 = color code in the list
            emit logMessage(tr("The tag has the color code %1 for %2; the color list has %3.")
                                .arg(hex, color, knownHex));
        }
    }
    accept();
}

// False if a dialog changed the other field
bool FilamentChecks::checkType(bool picked)
{
    if (!m_fields.type || !m_fields.material)
        return true;
    const QString type = text(m_fields.type);
    const QString material = text(m_fields.material);
    if (m_checking || (!picked && type == m_checkedType))
        return true;
    // Asked before for this pair
    const bool decided = type == m_checkedType && material == m_checkedMaterial;
    m_checking = true;
    bool kept = true;
    if (type.isEmpty() || openspool::typeFitsMaterial(type, material)) {
        if (!type.isEmpty() && material.isEmpty())
            setMaterialForType(type);
    } else if (!decided) {
        const QString match = openspool::materialForType(type, materialItems());
        //: %1 = filament type, %2 = material
        QString message = tr("The filament type %1 does not fit the material %2.").arg(type, material);
        if (match.isEmpty())
            message += u"\n\n"_s + noMaterialListText(type);
        message += u"\n\n"_s + tr("Tag readers choose the printer profile by the filament type.");
        //: %1 = material
        kept = keepBoth(tr("Filament type and material"), message,
                        tr("Use material %1").arg(match.isEmpty() ? type : match));
        if (!kept)
            setMaterialForType(type);
    }
    m_checkedType = text(m_fields.type);
    m_checkedMaterial = text(m_fields.material);
    m_checking = false;
    return kept;
}

// False if a dialog changed the type
bool FilamentChecks::checkMaterial(bool picked)
{
    if (!m_fields.type || !m_fields.material)
        return true;
    const QString type = text(m_fields.type);
    const QString material = text(m_fields.material);
    if (m_checking || (!picked && material == m_checkedMaterial))
        return true;
    // Asked before for this pair
    const bool decided = type == m_checkedType && material == m_checkedMaterial;
    m_checking = true;
    bool kept = true;
    const QString matching = openspool::typeForMaterial(material);
    if (!material.isEmpty() && matching.isEmpty()) {
        if (type.isEmpty() && !decided)
            emit logMessage(tr("No filament type known for \"%1\": choose one.").arg(material));
    } else if (!material.isEmpty() && type.isEmpty()) {
        m_fields.type->setEditText(matching);
    } else if (!decided && !openspool::typeFitsMaterial(type, material)) {
        //: %1 = material, %2 = filament type
        const QString message = tr("The material %1 does not fit the filament type %2.")
                                    .arg(material, type)
                                + u"\n\n"_s
                                + tr("Tag readers choose the printer profile by the filament "
                                     "type.");
        //: %1 = filament type
        kept = keepBoth(tr("Filament type and material"), message,
                        tr("Use filament type %1").arg(matching));
        if (!kept)
            m_fields.type->setEditText(matching);
    }
    m_checkedType = text(m_fields.type);
    m_checkedMaterial = text(m_fields.material);
    m_checking = false;
    return kept;
}

// False if a dialog changed the color code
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
    const QString knownHex = known ? known->rgb() : QString();
    if (known && knownHex.isEmpty() && !known->hex.isEmpty()) {
        if (!decided && openspool::normalizeHex(hexText) != openspool::normalizeHex(known->hex)) {
            // Not the code of the color picked before
            if (!m_filledHex.isEmpty() && hexText == m_filledHex) {
                m_fields.hex->clear();
                m_filledHex.clear();
                kept = false;
            }
            //: %1 = color, %2 = color code with 8 digits
            emit logMessage(tr("The color list has the code %2 for %1. It does not tell which digits are the "
                               "transparency: enter the color code yourself.")
                                .arg(color, known->hex));
        }
    } else if (!knownHex.isEmpty() && hexText.isEmpty()) {
        m_fields.hex->setText(knownHex);
        m_filledHex = knownHex;
    } else if (!knownHex.isEmpty() && !decided && openspool::normalizeHex(hexText) != knownHex) {
        //: %1 = color code, %2 = color, %3 = its color code
        kept = keepBoth(tr("Color and color code"),
                        tr("The color code %1 does not fit the color %2 (%3).")
                            .arg(hexText, color, knownHex),
                        tr("Use color code %1").arg(knownHex));
        if (!kept) {
            m_fields.hex->setText(knownHex);
            m_filledHex = knownHex;
        }
    }
    m_checkedColor = text(m_fields.color);
    m_checkedHex = m_fields.hex->text().trimmed();
    m_checking = false;
    return kept;
}

// False if a new own color was named
bool FilamentChecks::checkHex()
{
    if (!m_fields.color || !m_fields.hex)
        return true;
    const QString hexText = m_fields.hex->text().trimmed();
    if (m_checking || hexText == m_checkedHex)
        return true;
    m_checking = true;
    bool kept = true;
    const QString color = text(m_fields.color);
    const QString hex = openspool::normalizeHex(hexText);
    const std::optional<ColorEntry> known = knownColor(color);
    const QString knownHex = known ? known->rgb() : QString();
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
            //: %1 = color name, %2 = color code, %3 = brand, %4 = material
            emit logMessage(tr("Color %1 (%2) saved as own color of %3 %4.")
                                .arg(name, hex, brand, material));
            kept = false;
        }
    }
    m_checkedColor = text(m_fields.color);
    m_checkedHex = m_fields.hex->text().trimmed();
    m_checking = false;
    return kept;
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
    //: %1 = color name, %2 = color code, %3 = brand, %4 = material
    QMessageBox box(QMessageBox::Question, tr("Delete own color"),
                    tr("Delete the own color %1 (%2) of %3 %4 from the color list? The form "
                       "keeps its values.")
                        .arg(name, own->hex, brand, material),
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
    accept();
    //: %1 = color name
    emit logMessage(tr("Own color %1 deleted.").arg(name));
}

void FilamentChecks::updateDeleteButton()
{
    if (m_fields.deleteColor)
        m_fields.deleteColor->setEnabled(ownColor(text(m_fields.color)).has_value());
}

std::optional<ColorEntry> FilamentChecks::ownColor(const QString &name) const
{
    if (name.isEmpty())
        return std::nullopt;
    for (const ColorEntry &c :
         filamentcolors::ownColors(text(m_fields.brand), text(m_fields.material))) {
        if (c.name == name)
            return c;
    }
    return std::nullopt;
}

bool FilamentChecks::keepBoth(const QString &title, const QString &message, const QString &adjust)
{
    QMessageBox box(QMessageBox::Question, title, message, QMessageBox::NoButton, m_dialogParent);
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
    //: %1 = color code, %2 = color, %3 = its color code
    const QString question = tr("The color code %1 does not fit the color %2 (%3).")
                                 .arg(hex, color, knownHex)
                             + u"\n\n"_s
                             //: %1 = brand, %2 = material
                             + tr("Name of the new color (saved as own color of %1 %2):")
                                   .arg(text(m_fields.brand), text(m_fields.material));
    QInputDialog dialog(m_dialogParent);
    dialog.setWindowTitle(tr("New color"));
    dialog.setOkButtonText(tr("Save as own color"));
    dialog.setCancelButtonText(tr("Keep both"));
    dialog.setTextValue(filamentcolors::nearestName(hex));
    QString problem;
    for (;;) {
        dialog.setLabelText(problem.isEmpty() ? question : question + u"\n\n"_s + problem);
        if (dialog.exec() != QDialog::Accepted)
            return {};
        const QString name = dialog.textValue().trimmed();
        if (name.isEmpty())
            problem = tr("Enter a name.");
        else if (isSpoolmanColor(name))
            problem = tr("%1 is a SpoolmanDB color; choose another name.").arg(name);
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
    if (material.isEmpty()) {
        material = type;
        //: %1 = reason, %2 = material
        emit logMessage(tr("%1 Material set to %2.").arg(noMaterialListText(type), material));
    }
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

// SpoolmanDB first, then own colors
std::optional<ColorEntry> FilamentChecks::knownColor(const QString &name) const
{
    if (name.isEmpty())
        return std::nullopt;
    const QString brand = text(m_fields.brand);
    const QString material = text(m_fields.material);
    for (const ColorEntry &c : m_db->colorsFor(brand, material)) {
        if (c.name == name)
            return c;
    }
    return ownColor(name);
}

bool FilamentChecks::isSpoolmanColor(const QString &name) const
{
    const QList<ColorEntry> colors = m_db->colorsFor(text(m_fields.brand), text(m_fields.material));
    return std::any_of(colors.cbegin(), colors.cend(), [&name](const ColorEntry &c) {
        return c.name.compare(name, Qt::CaseInsensitive) == 0;
    });
}

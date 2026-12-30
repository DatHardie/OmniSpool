#ifndef FILAMENTCHECKS_H
#define FILAMENTCHECKS_H

#include "core/filamentdb.h"

#include <QObject>
#include <QPointer>

#include <functional>
#include <optional>

class QAbstractButton;
class QComboBox;
class QLineEdit;
class QTimer;
class QWidget;

// Checks of a filament form, for every mode
// Run when a value is committed
// A missing field switches its checks off
class FilamentChecks : public QObject
{
    Q_OBJECT

public:
    struct Fields
    {
        QComboBox *brand = nullptr;
        QComboBox *type = nullptr;     // Bambu Studio filament type
        QComboBox *material = nullptr; // material of the list
        QComboBox *color = nullptr;
        QLineEdit *hex = nullptr;
        QAbstractButton *deleteColor = nullptr; // deletes own colors
        bool translucent = false; // the tag takes 8 digits
    };

    // Typing pause before the color code check
    static constexpr int HexPauseMs = 1000;

    FilamentChecks(FilamentDb *db, const Fields &fields, QWidget *dialogParent);
    ~FilamentChecks() override;

    // Listed and own colors of brand and material
    // shown: text of the field afterwards
    void fillColors(const QString &shown = {});
    // Before writing; false: the color code was cleared
    bool checkAll();
    // Current values count as checked
    void accept();
    // After reading: drop a misfit material, give hints
    void checkRead();
    // A new color is kept once written
    void writing();
    void written(bool ok);

signals:
    void logMessage(const QString &text);
    // Changed a field with its signals blocked
    void formChanged();

private:
    // picked: chosen from the list, checks always
    void checkType(bool picked);
    void checkMaterial(bool picked);
    bool checkColor(bool picked);
    void checkHex();
    bool isListedCode(const QString &hex) const;
    void takeColorCode();
    // After mouse release, only on a visible form
    void later(std::function<void()> check);
    void deleteOwnColor();
    void updateDeleteButton();
    void refreshOthers(); // own colors are the same everywhere
    std::optional<ColorEntry> ownColor(const QString &name) const;
    QString codeOf(const std::optional<ColorEntry> &color) const; // empty: none to fill in
    void setType(const QString &type); // told by the material
    bool keepBoth(const QString &title, const QString &text, const QString &adjust);
    QString askColorName(const QString &color, const QString &knownHex, const QString &hex);
    void setMaterialForType(const QString &type);
    QString noMaterialListText(const QString &type) const;
    QStringList materialItems() const;
    std::optional<ColorEntry> knownColor(const QString &name) const;
    bool isListed(const QString &name) const;
    QString text(QComboBox *combo) const;
    QString brandAndColor() const;

    FilamentDb *m_db;
    Fields m_fields;
    QPointer<QWidget> m_dialogParent;
    QTimer *m_hexPause;
    struct OwnColor
    {
        QString brand, material, name, hex;
    };
    std::optional<OwnColor> m_writtenColor; // new, not saved yet
    QString m_filledType; // by the material, not chosen
    // Last checked values
    QString m_checkedType;
    QString m_checkedMaterial;
    QString m_checkedColor;
    QString m_checkedHex;
    QString m_filledHex; // from list or tag, not edited since
    QString m_readColor; // the tag's, see brandAndColor()
    bool m_checking = false;
};

#endif // FILAMENTCHECKS_H

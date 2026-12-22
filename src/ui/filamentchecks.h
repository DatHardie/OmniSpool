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

/*
 * Consistency checks of a filament form, usable by every tag mode:
 * filament type vs material, color vs color code, own colors. Checks run
 * when the user commits a value, not on every keystroke. A missing field
 * (nullptr) switches its checks off.
 */
class FilamentChecks : public QObject
{
    Q_OBJECT

public:
    struct Fields
    {
        QComboBox *brand = nullptr;
        QComboBox *type = nullptr;     // Bambu Studio filament type
        QComboBox *material = nullptr; // SpoolmanDB material
        QComboBox *color = nullptr;
        QLineEdit *hex = nullptr;
        QAbstractButton *deleteColor = nullptr; // deletes own colors
    };

    // Typing pause before the color code check
    static constexpr int HexPauseMs = 1000;

    FilamentChecks(FilamentDb *db, const Fields &fields, QWidget *dialogParent);

    // SpoolmanDB and own colors of brand and material
    void fillColors();
    // Before writing; false if a dialog changed the form
    bool checkAll();
    // Current values count as checked
    void accept();
    // After reading: drop a misfit material, give hints
    void checkRead();

signals:
    void logMessage(const QString &text);
    // Changed a field with its signals blocked
    void formChanged();

private:
    // picked: chosen from the list, checks always
    bool checkType(bool picked);
    bool checkMaterial(bool picked);
    bool checkColor(bool picked);
    bool checkHex();
    void takeColorCode();
    // After mouse release, only on a visible form
    void later(std::function<void()> check);
    void deleteOwnColor();
    void updateDeleteButton();
    std::optional<ColorEntry> ownColor(const QString &name) const;
    bool keepBoth(const QString &title, const QString &text, const QString &adjust);
    QString askColorName(const QString &color, const QString &knownHex, const QString &hex);
    void setMaterialForType(const QString &type);
    QString noMaterialListText(const QString &type) const;
    QStringList materialItems() const;
    std::optional<ColorEntry> knownColor(const QString &name) const;
    bool isSpoolmanColor(const QString &name) const;
    QString text(QComboBox *combo) const;

    FilamentDb *m_db;
    Fields m_fields;
    QPointer<QWidget> m_dialogParent;
    QTimer *m_hexPause;
    // Last checked values
    QString m_checkedType;
    QString m_checkedMaterial;
    QString m_checkedColor;
    QString m_checkedHex;
    QString m_filledHex; // filled in here, not edited since
    bool m_checking = false;
};

#endif // FILAMENTCHECKS_H

#ifndef OPENPRINTTAGTAB_H
#define OPENPRINTTAGTAB_H

#include "core/openprinttagwrite.h"
#include "core/passwordstore.h"
#include "dialogasker.h"
#include "uihelpers.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QWidget>

class ColorBoard;
class FilamentChecks;
class FilamentDb;
class NtagProtectionBox;
class OpenPrintTagRead;
class ReaderConnection;
class SpoolBanner;
class SpoolCard;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QRadioButton;
class QTableWidget;
struct ColorEntry;
struct SpoolmanSpool;

namespace ui {
class Fold;
}

// OpenPrintTag data on NFC-V tags
class OpenPrintTagTab : public QWidget
{
    Q_OBJECT

public:
    OpenPrintTagTab(FilamentDb *database, ReaderConnection *connection, PasswordStore *store,
                    QWidget *parent = nullptr);

    // The form as a write request
    opt::Request request(QStringList *errors = nullptr) const;
    void setFields(const QJsonObject &main, const QJsonObject &aux);
    // For a Spoolman spool, until written or closed
    void fillFrom(const SpoolmanSpool &spool);
    void endSpool();

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);
    void databaseWanted();
    void finished(bool ok); // a tag was read or written
    void written(int spool, const QString &uid); // for fillFrom()

private:
    QStringList filamentNames() const; // as chosen
    void populateBrands();
    void onBrandChanged();
    void onMaterialChanged();
    void onNameChanged();
    // Of the entered net weight; own values stay
    void fillEmptySpool();
    // Value of the picked product, 0: unknown
    void setFromDb(const QString &field, double value);
    const ColorEntry *selectedEntry() const;
    void addOtherField();
    void setOther(const QString &name, const QJsonValue &value);
    void updateStatus();
    void showChoice(const QJsonObject &main, const QJsonObject &aux);
    void readTag();
    void onReadFinished(bool ok);
    void writeTag();
    void removeProtection();

    FilamentDb *m_db;
    ReaderConnection *m_connection;
    PasswordStore *m_store;
    OpenPrintTagRead *m_reader;
    OpenPrintTagWrite *m_writer;
    DialogAsker m_asker{this};
    FilamentChecks *m_checks;

    SpoolBanner *m_banner;
    QMap<QString, QString> m_fromSpool; // go with its filament
    QString m_usedOfSpool;
    bool m_changeAgain = false; // m_change was chosen before
    ColorBoard *m_board;
    QLabel *m_hint;
    SpoolCard *m_card;
    // Rows that open to show their fields
    ui::Fold *m_materialFold;
    ui::Fold *m_temperatureFold;
    ui::Fold *m_amountFold;
    ui::Fold *m_propertyFold;
    ui::Fold *m_makingFold;
    ui::Fold *m_otherFold;
    ui::Fold *m_writingFold;
    QComboBox *m_brand;
    QComboBox *m_dbMaterial; // only to pick from the database
    QComboBox *m_name;
    QLineEdit *m_hex;
    QComboBox *m_class;
    QComboBox *m_type;
    QListWidget *m_tags;
    QMap<QString, QLineEdit *> m_edits; // main fields by name
    QLineEdit *m_used;                  // aux consumed_weight
    QLabel *m_remaining;
    QTableWidget *m_other;
    QComboBox *m_otherField;
    QStringList m_readOther; // read into the table
    QStringList m_keptRaw;   // known fields with invalid values
    QString m_readUid;       // tag they were read from
    QMap<QString, QString> m_fromDb; // field: text the database set
    QJsonArray m_unknownTags;
    QRadioButton *m_change;
    QRadioButton *m_newSpool;
    NtagProtectionBox *m_protection;
    QPushButton *m_write;
    QPushButton *m_read;
    QLabel *m_status;
};

#endif // OPENPRINTTAGTAB_H

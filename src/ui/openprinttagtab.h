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

class FilamentChecks;
class FilamentDb;
class NtagProtectionBox;
class OpenPrintTagRead;
class ReaderConnection;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QTableWidget;
struct ColorEntry;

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

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);

private:
    void populateBrands();
    void onBrandChanged();
    void onMaterialChanged();
    void onNameChanged();
    // Of the entered net weight; an own value stays
    void fillEmptySpool();
    // Value of the picked product, 0: unknown
    void setFromDb(const QString &field, double value);
    const ColorEntry *selectedEntry() const;
    void addOtherField();
    void setOther(const QString &name, const QJsonValue &value);
    void updatePreview();
    void updateDatabaseInfo();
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
    QPlainTextEdit *m_preview;
    QLabel *m_dbInfo;
};

#endif // OPENPRINTTAGTAB_H

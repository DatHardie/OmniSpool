#ifndef OPENSPOOLTAB_H
#define OPENSPOOLTAB_H

#include "core/mfc.h"
#include "core/openspool.h"
#include "core/passwordstore.h"
#include "dialogasker.h"
#include "ntagprotectionbox.h"
#include "uihelpers.h"

#include <QWidget>

class FilamentChecks;
class FilamentDb;
class OpenSpoolRead;
class OpenSpoolWrite;
class ReaderConnection;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QToolButton;
struct ColorEntry;

// OpenSpool data (NDEF on NTAG or MIFARE Classic)
class OpenSpoolTab : public QWidget
{
    Q_OBJECT

public:
    OpenSpoolTab(FilamentDb *database, ReaderConnection *connection, PasswordStore *store,
                 QWidget *parent = nullptr);

    OpenSpoolData data() const;
    void setData(const OpenSpoolData &data);
    QString payload() const;

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);

private:
    void populateBrands();
    void onBrandChanged();
    void onMaterialChanged();
    void onColorChanged();
    void onTypeChanged();
    void updatePreview();
    void updateDatabaseInfo();
    const ColorEntry *selectedEntry() const;

    void readTag();
    void writeTag();
    void removeProtection();
    void onReadFinished(bool ok, const QString &error);

    FilamentDb *m_db;
    ReaderConnection *m_connection;
    PasswordStore *m_store;
    OpenSpoolRead *m_reader;
    OpenSpoolWrite *m_writer;
    DialogAsker m_asker{this};
    FilamentChecks *m_checks;

    QComboBox *m_brand;
    QComboBox *m_material;
    QComboBox *m_type;
    QComboBox *m_color;
    QToolButton *m_deleteColor;
    QLineEdit *m_hex;
    QSpinBox *m_minTemp;
    QSpinBox *m_maxTemp;
    int m_filledMin = 0; // temperatures the form set
    int m_filledMax = 0;
    QComboBox *m_weight;
    QComboBox *m_diameter;
    QLineEdit *m_note;
    QPlainTextEdit *m_preview;
    QLabel *m_size;
    NtagProtectionBox *m_protection;
    QPushButton *m_write;
    QPushButton *m_read;
    QLabel *m_dbInfo;
    QPushButton *m_dbRefresh;
};

#endif // OPENSPOOLTAB_H

#ifndef OPENSPOOLTAB_H
#define OPENSPOOLTAB_H

#include "core/openspool.h"
#include "core/passwordstore.h"
#include "dialogasker.h"
#include "ntagprotectionbox.h"
#include "uihelpers.h"

#include <QWidget>

class ColorBoard;
class FilamentChecks;
class FilamentDb;
class OpenSpoolRead;
class OpenSpoolWrite;
class ReaderConnection;
class SpoolBanner;
class SpoolCard;
struct SpoolmanSpool;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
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
    void fillLists(const QString &material, const QString &color);
    void onBrandChanged();
    void onMaterialChanged();
    void onColorChanged();
    void onTypeChanged();
    void updateStatus();
    void showChoice();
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

    SpoolBanner *m_banner;
    bool m_ofSpool = false; // still its filament
    bool m_ownTemps = false; // Spoolman knows them
    ColorBoard *m_board;
    QLabel *m_hint;
    QWidget *m_own; // name and code of a color
    bool m_ownOpen = false;
    SpoolCard *m_card;
    QComboBox *m_brand;
    QComboBox *m_material;
    QComboBox *m_type;
    QComboBox *m_color;
    QPushButton *m_deleteColor;
    QLineEdit *m_hex;
    QSpinBox *m_minTemp;
    QSpinBox *m_maxTemp;
    QString m_readUid; // the tag the form was read from
    int m_filledMin = 0; // temperatures the form set
    int m_filledMax = 0;
    QComboBox *m_weight;
    QComboBox *m_diameter;
    QLineEdit *m_note;
    QLabel *m_size;
    QString m_blank; // payload of the empty form
    NtagProtectionBox *m_protection;
    QPushButton *m_write;
    QPushButton *m_read;
};

#endif // OPENSPOOLTAB_H

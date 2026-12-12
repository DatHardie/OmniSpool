#ifndef OPENSPOOLTAB_H
#define OPENSPOOLTAB_H

#include "core/mfc.h"
#include "core/ntag.h"
#include "core/openspool.h"
#include "core/passwordstore.h"
#include "core/tagidentity.h"
#include "dialogasker.h"
#include "ntagprotectionbox.h"
#include "uihelpers.h"

#include <QMap>
#include <QWidget>

class FilamentChecks;
class FilamentDb;
class MfcNdefJob;
class OpenSpoolRead;
class ReaderConnection;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QToolButton;
class WriteGate;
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
    struct Pending
    {
        NtagProtectionBox::Mode mode = NtagProtectionBox::Mode::None;
        QByteArray message;
        ntag::TagInfo tag;
        QByteArray tagPwd;   // aktuelles Passwort des Tags
        QString protectName; // neues Schutzpasswort
        bool removeOnly = false;
    };

    enum class Flow { Write, Remove };
    using KeysFetched = std::function<void(const QMap<QString, QByteArray> &keys)>;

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
    bool startSelect(Flow flow);
    void onSelected(const QJsonObject &response);
    void startMfc();
    void fetchKeys(QStringList names, QMap<QString, QByteArray> keys, KeysFetched done);
    void onMfcFinished(bool ok, const QString &error, const QByteArray &message);
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void onInspected(const ntag::TagInfo &tag);
    void withTagPassword(const ntag::TagInfo &tag, std::function<void()> next);
    void sendWrite();
    void sendProtectionStep();
    void onReadFinished(bool ok, const QString &error);

    FilamentDb *m_db;
    ReaderConnection *m_connection;
    PasswordStore *m_store;
    Pending m_pending;
    MfcNdefJob *m_mfc;
    OpenSpoolRead *m_reader;
    WriteGate *m_gate;
    DialogAsker m_asker{this};
    Flow m_flow = Flow::Write;
    tagid::Identity m_identity;
    FilamentChecks *m_checks;

    QComboBox *m_brand;
    QComboBox *m_material;
    QComboBox *m_type;
    QComboBox *m_color;
    QToolButton *m_deleteColor;
    QLineEdit *m_hex;
    QSpinBox *m_minTemp;
    QSpinBox *m_maxTemp;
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

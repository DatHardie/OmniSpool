#ifndef BAMBUTAB_H
#define BAMBUTAB_H

#include "core/bambudumpstore.h"
#include "dialogasker.h"
#include "uihelpers.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class PasswordStore;
class ReaderConnection;
class BambuClone;
class BambuRead;

// Original-Bambu-Tags lesen und als Vollklon schreiben
class BambuTab : public QWidget
{
    Q_OBJECT

public:
    BambuTab(ReaderConnection *connection, PasswordStore *passwords, QWidget *parent = nullptr);

    const BambuDumpStore &store() const { return m_store; }
    bool pickRandomDump();

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);

private:
    void reloadStore();
    void refreshMaterials();
    void refreshVariants();
    void updateCount();
    void updateDatabaseInfo();
    void showDump();
    void readTag();
    void onReadFinished(bool ok, const QString &error);
    void writeClone();

    ReaderConnection *m_connection;
    BambuDumpStore m_store;
    BambuDump m_dump;
    QComboBox *m_material;
    QComboBox *m_variant;
    QLabel *m_count;
    QLabel *m_dumpInfo;
    QLabel *m_dbInfo;
    QPushButton *m_read;
    QPushButton *m_clone;
    QPushButton *m_amsCheck;
    BambuRead *m_reader;
    BambuClone *m_cloner;
    DialogAsker m_asker{this};
};

#endif // BAMBUTAB_H

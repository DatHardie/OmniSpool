#ifndef BAMBUTAB_H
#define BAMBUTAB_H

#include "core/bambudumpstore.h"
#include "dialogasker.h"
#include "uihelpers.h"

#include <QWidget>

class QComboBox;
class QFormLayout;
class QLabel;
class QPushButton;
class PasswordStore;
class ReaderConnection;
class BambuClone;
class BambuRead;
class DatabaseRow;

// Reads original Bambu tags, writes full clones
class BambuTab : public QWidget
{
    Q_OBJECT

public:
    BambuTab(ReaderConnection *connection, PasswordStore *passwords, QWidget *parent = nullptr);

    const BambuDumpStore &store() const { return m_store; }
    bool pickRandomDump();
    void reloadStore(); // after an update

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);
    void databasesRequested();

private:
    void refreshMaterials();
    void refreshVariants();
    void showDump();
    void readTag();
    void onReadFinished(bool ok, const QString &error);
    void writeClone();

    ReaderConnection *m_connection;
    BambuDumpStore m_store;
    BambuDump m_dump;
    QComboBox *m_material;
    QComboBox *m_variant;
    QFormLayout *m_form;
    QLabel *m_dumpInfo;
    DatabaseRow *m_database;
    QPushButton *m_read;
    QPushButton *m_clone;
    QPushButton *m_amsCheck;
    std::function<void()> m_offerClone; // after another choice
    BambuRead *m_reader;
    BambuClone *m_cloner;
    DialogAsker m_asker{this};
};

#endif // BAMBUTAB_H

#ifndef BAMBUTAB_H
#define BAMBUTAB_H

#include "core/bambudumpstore.h"
#include "dialogasker.h"
#include "uihelpers.h"

#include <QWidget>

class QComboBox;
class QPushButton;
class PasswordStore;
class ReaderConnection;
class BambuClone;
class BambuRead;
class ColorBoard;
class DatabaseRow;
class SpoolCard;

// Reads original Bambu tags, writes full clones
class BambuTab : public QWidget
{
    Q_OBJECT

public:
    BambuTab(ReaderConnection *connection, PasswordStore *passwords, QWidget *parent = nullptr);

    const BambuDumpStore &store() const { return m_store; }
    // "name / color" of the chosen tile, else empty
    QString variant() const;
    bool pickRandomDump();
    void keepDump(const BambuDump &dump);
    void reloadStore(); // after an update

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);
    void databaseWanted();
    void finished(bool ok); // a tag was read or written

private:
    void refreshMaterials();
    void refreshTypes();
    void refreshColors();
    void selectFilament(const BambuDump &dump);
    void showDump();
    void readTag();
    void onReadFinished(bool ok);
    void writeClone();

    ReaderConnection *m_connection;
    BambuDumpStore m_store;
    BambuDump m_dump; // just read or written
    QString m_lastUid; // the next clone takes another
    QStringList m_materials; // in the list
    QString m_shownType;     // of the tiles
    QComboBox *m_material;
    QComboBox *m_type;
    ColorBoard *m_board;
    SpoolCard *m_card;
    DatabaseRow *m_database;
    QPushButton *m_read;
    QPushButton *m_clone;
    QPushButton *m_amsCheck;
    std::function<void()> m_offerClone; // after another choice
    BambuRead *m_reader;
    BambuClone *m_cloner;
    bool m_cloning = false; // else only the AMS check
    DialogAsker m_asker{this};
};

#endif // BAMBUTAB_H

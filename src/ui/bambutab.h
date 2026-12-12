#ifndef BAMBUTAB_H
#define BAMBUTAB_H

#include "core/bambudumpstore.h"
#include "core/tagidentity.h"
#include "dialogasker.h"
#include "uihelpers.h"

#include <QWidget>

class CommandSequence;
class QComboBox;
class QLabel;
class QPushButton;
class ReaderConnection;
class BambuRead;
class WriteGate;

// Original-Bambu-Tags lesen und als Vollklon schreiben
class BambuTab : public QWidget
{
    Q_OBJECT

public:
    explicit BambuTab(ReaderConnection *connection, QWidget *parent = nullptr);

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
    void writeCuid(const QString &targetUid);
    // Asks; logs "Cancelled." on no
    void confirm(const Question &question, std::function<void()> next);
    void onSelected(const QJsonObject &response);
    void onVerified(const QJsonObject &response);
    void onSequenceFinished(bool ok, const QString &error);
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void checkAms();
    void probeBlock0(bool keyB);
    void onAmsProbe(bool keyB, const QJsonObject &response);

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
    CommandSequence *m_sequence;
    WriteGate *m_gate;
    BambuRead *m_reader;
    tagid::ClonePath m_path = tagid::ClonePath::None;
    bool m_sealing = false;
    DialogAsker m_asker{this};
};

#endif // BAMBUTAB_H

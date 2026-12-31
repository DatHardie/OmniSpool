#ifndef DIAGNOSTICSTAB_H
#define DIAGNOSTICSTAB_H

#include "core/tagreset.h"
#include "dialogasker.h"
#include "uihelpers.h"
#include "widgets.h"

#include <QJsonObject>
#include <QWidget>

class PasswordStore;
class QGridLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QVBoxLayout;
class ReaderConnection;
class SectorScan;
class QStackedLayout;
class TagAnalyzer;
class NtagRead;
class TagResetFlow;
class TagCloneFlow;
class Type5Write;

// Tools for every tag, and the raw console
class DiagnosticsTab : public QWidget
{
    Q_OBJECT

public:
    // passwords may be null
    DiagnosticsTab(ReaderConnection *connection, PasswordStore *passwords,
                   QWidget *parent = nullptr);

    // Started from a link in the log
    void analyseFromLink();
    // Resets only the tag with this UID
    void resetFromLink(const QString &uid);

signals:
    void logMessage(const QString &text);
    void logLink(const ui::LogLink &link);
    void finished(bool ok); // a tool ended

private:
    // A box with its fields and buttons
    QVBoxLayout *addTile(ui::Icon icon, const QString &title);
    void buildTiles();
    void buildCloneTile();
    void buildNfcVTile();
    void placeTiles();
    void showConsole(bool show);
    void showNewest();
    void scanSectors();
    void onScanFinished(bool ok);
    void showReadError(const QString &code, const QString &message);
    void ntagDetails();
    void onNtagRead(bool ok);
    void deriveBambuKeys();
    void sendConsoleLine();
    void analyseTag();
    void resetTag();
    void startReset(const QString &uid);
    bool readyForLink();
    bool startAnalysis();
    // marked: it writes; declined: no finished()
    void end(bool ok, const QString &code, bool marked);
    void onAnalysisFinished(bool ok, const QString &error);
    // Analysis text, summary in view, log line
    void showAnalysis(const taganalysis::Report &report, const std::vector<osc::tagreport::Field> &extra);
    void onResetFinished();
    void onCloneFinished();
    void readNfcV();
    void onNfcVRead(bool ok, const QString &error);
    void writeNfcVBlock();
    void showScan(const QJsonObject &response);

    DialogAsker m_asker{this};
    ReaderConnection *m_connection;
    QGridLayout *m_grid;
    QList<QWidget *> m_tiles;
    QStackedLayout *m_outputs; // results, console
    ui::Segments *m_chooser;
    ui::OutcomeMark *m_mark; // of the tools that write
    QPushButton *m_scan;
    QPushButton *m_ntag;
    QPushButton *m_kdf;
    QPushButton *m_consoleSend;
    QPushButton *m_analyse;
    QPushButton *m_reset;
    QPushButton *m_cloneRead;
    QPushButton *m_cloneWrite;
    QLabel *m_cloneSource; // tag kept in memory
    QWidget *m_nfcVBox; // only with a suitable reader
    QPushButton *m_nfcVRead;
    QPushButton *m_nfcVWrite;
    QSpinBox *m_nfcVBlock;
    QLineEdit *m_nfcVHex;
    QLineEdit *m_kdfUid;
    QLineEdit *m_consoleInput;
    QPlainTextEdit *m_out;
    QPlainTextEdit *m_consoleOut;
    bool m_rawAllowed = false; // yes, for this connection
    TagAnalyzer *m_analyzer;
    SectorScan *m_sectorScan;
    NtagRead *m_ntagRead;
    TagResetFlow *m_resetFlow;
    TagCloneFlow *m_cloneFlow;
    bool m_cloning = false; // else it reads the source
    TagAnalyzer *m_nfcVReader;
    Type5Write *m_nfcVWriter;
};

#endif // DIAGNOSTICSTAB_H

#ifndef DIAGNOSTICSTAB_H
#define DIAGNOSTICSTAB_H

#include "core/tagreset.h"
#include "dialogasker.h"
#include "uihelpers.h"

#include <QJsonObject>
#include <QWidget>

class PasswordStore;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTabWidget;
class ReaderConnection;
class SectorScan;
class TagAnalyzer;
class NtagRead;
class TagResetFlow;
class TagCloneFlow;
class Type5Write;

// Diagnostics: tag analysis, tools, device, raw console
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

private:
    QWidget *buildAnalysisPage();
    QWidget *buildToolsPage();
    QWidget *buildDevicePage();
    QWidget *buildConsolePage();
    void tagInfo();
    void scanSectors();
    void onScanFinished(bool ok);
    void ntagDetails();
    void onNtagRead(bool ok);
    void ping();
    void deriveBambuKeys();
    void sendConsoleLine();
    void analyseTag();
    void resetTag();
    void startReset(const QString &uid);
    bool readyForLink();
    bool startAnalysis();
    void onAnalysisFinished(bool ok, const QString &error);
    // Analysis text, summary in view, log line
    void showAnalysis(QPlainTextEdit *out, const taganalysis::Report &report,
                      const tagreset::Plan &plan);
    void onResetFinished(bool ok);
    QGroupBox *buildCloneBox(QWidget *page);
    void onCloneFinished();
    QGroupBox *buildNfcVBox(QWidget *page);
    void updateNfcVBox();
    void readNfcV();
    void onNfcVRead(bool ok, const QString &error);
    void writeNfcVBlock();
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void showScan(const QJsonObject &response);
    void showTagInfo(const QJsonObject &response);

    DialogAsker m_asker{this};
    ReaderConnection *m_connection;
    QTabWidget *m_pages;
    QPushButton *m_tagInfo;
    QPushButton *m_scan;
    QPushButton *m_ntag;
    QPushButton *m_ping;
    QPushButton *m_kdf;
    QPushButton *m_consoleSend;
    QPushButton *m_analyse;
    QPushButton *m_reset;
    QPushButton *m_cloneRead;
    QPushButton *m_cloneWrite;
    QLabel *m_cloneSource; // tag kept in memory
    QGroupBox *m_nfcVBox; // only with a suitable reader
    QPushButton *m_nfcVRead;
    QPushButton *m_nfcVWrite;
    QSpinBox *m_nfcVBlock;
    QLineEdit *m_nfcVHex;
    QLineEdit *m_kdfUid;
    QLineEdit *m_consoleInput;
    QPlainTextEdit *m_analysisOut;
    QPlainTextEdit *m_deviceOut;
    QPlainTextEdit *m_consoleOut;
    QString m_waiting; // action without reply yet
    bool m_rawAllowed = false; // yes, for this connection
    QPlainTextEdit *m_toolsOut;
    TagAnalyzer *m_analyzer;
    SectorScan *m_sectorScan;
    NtagRead *m_ntagRead;
    TagResetFlow *m_resetFlow;
    TagCloneFlow *m_cloneFlow;
    TagAnalyzer *m_nfcVReader;
    Type5Write *m_nfcVWriter;
};

#endif // DIAGNOSTICSTAB_H

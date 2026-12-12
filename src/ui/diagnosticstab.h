#ifndef DIAGNOSTICSTAB_H
#define DIAGNOSTICSTAB_H

#include "core/tagreset.h"
#include "dialogasker.h"

#include <QJsonObject>
#include <QWidget>

class PasswordStore;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class ReaderConnection;
class SectorScan;
class TagAnalyzer;
class TagResetJob;

// Diagnose: Tag-Analyse, Werkzeuge, Geraet, Rohkonsole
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

private:
    QWidget *buildAnalysisPage();
    QWidget *buildToolsPage();
    QWidget *buildDevicePage();
    QWidget *buildConsolePage();
    void tagInfo();
    void scanSectors();
    void onScanFinished(bool ok);
    void ntagDetails();
    void ping();
    void deriveBambuKeys();
    void sendConsoleLine();
    void analyseTag();
    void resetTag();
    void startReset(const QString &uid);
    bool readyForLink();
    bool startAnalysis(bool forReset);
    void onAnalysisFinished(bool ok, const QString &error);
    Question resetQuestion(const tagreset::Plan &plan) const;
    void onResetFinished(bool ok, const QString &error);
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void showScan(const QJsonObject &response);
    void showNtag(const QJsonObject &response);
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
    QLineEdit *m_kdfUid;
    QLineEdit *m_consoleInput;
    QPlainTextEdit *m_analysisOut;
    QPlainTextEdit *m_deviceOut;
    QPlainTextEdit *m_consoleOut;
    QPlainTextEdit *m_toolsOut;
    TagAnalyzer *m_analyzer;
    SectorScan *m_sectorScan;
    TagResetJob *m_resetJob;
    bool m_analysisForReset = false;
    QString m_resetUid;
    QString m_expectedUid; // from a log link, else empty
};

#endif // DIAGNOSTICSTAB_H

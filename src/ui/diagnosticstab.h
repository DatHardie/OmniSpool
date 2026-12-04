#ifndef DIAGNOSTICSTAB_H
#define DIAGNOSTICSTAB_H

#include <QJsonObject>
#include <QWidget>

class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class ReaderConnection;

// Diagnose: Tag-Analyse, Werkzeuge, Geraet, Rohkonsole
class DiagnosticsTab : public QWidget
{
    Q_OBJECT

public:
    explicit DiagnosticsTab(ReaderConnection *connection, QWidget *parent = nullptr);

signals:
    void logMessage(const QString &text);

private:
    QWidget *buildAnalysisPage();
    QWidget *buildToolsPage();
    QWidget *buildDevicePage();
    QWidget *buildConsolePage();
    void tagInfo();
    void scanSectors();
    void ntagDetails();
    void ping();
    void deriveBambuKeys();
    void sendConsoleLine();
    void onActionFinished(const QString &actionId, const QJsonObject &response);
    void showScan(const QJsonObject &response);
    void showNtag(const QJsonObject &response);
    void showTagInfo(const QJsonObject &response);

    ReaderConnection *m_connection;
    QTabWidget *m_pages;
    QPushButton *m_tagInfo;
    QPushButton *m_scan;
    QPushButton *m_ntag;
    QPushButton *m_ping;
    QPushButton *m_kdf;
    QPushButton *m_consoleSend;
    QLineEdit *m_kdfUid;
    QLineEdit *m_consoleInput;
    QPlainTextEdit *m_analysisOut;
    QPlainTextEdit *m_deviceOut;
    QPlainTextEdit *m_consoleOut;
};

#endif // DIAGNOSTICSTAB_H

#ifndef WIFIDIALOG_H
#define WIFIDIALOG_H

#include "core/firmwareupdate.h"

#include <QDialog>

#include <optional>

class QLabel;
class QLineEdit;
class QPushButton;
class ReaderConnection;
class ReaderWifi;

// Network of a reader without a screen, updates over it
class WifiDialog : public QDialog
{
    Q_OBJECT

public:
    // request: board and port; the dialog adds the version
    WifiDialog(ReaderConnection *connection, FirmwareUpdate *update, const FirmwareUpdate::Request &request,
               QWidget *parent = nullptr);

    void reject() override; // stops what runs

private:
    void showNetwork(const QString &ssid);
    void say(const QString &text);
    void install();
    void updateControls();
    bool isRunning() const;

    ReaderConnection *m_connection;
    FirmwareUpdate *m_update;
    ReaderWifi *m_wifi;
    FirmwareUpdate::Request m_request;
    QLabel *m_network;
    QLineEdit *m_ssid;
    QLineEdit *m_password;
    QPushButton *m_join;
    QPushButton *m_forget;
    QLabel *m_firmware;
    QPushButton *m_look;
    QPushButton *m_install;
    QLabel *m_status;
    QPushButton *m_cancel;
    QString m_stored;    // network of the reader
    bool m_asked = false; // for the network, once idle
    std::optional<int> m_offered; // version of the release, 0: not told
};

#endif // WIFIDIALOG_H

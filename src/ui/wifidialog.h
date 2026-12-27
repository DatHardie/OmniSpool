#ifndef WIFIDIALOG_H
#define WIFIDIALOG_H

#include "core/firmwareupdate.h"
#include "core/readerwifi.h"

#include <QDialog>

#include <optional>

class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class ReaderConnection;

// Reader network, access password, firmware from the web
class WifiDialog : public QDialog
{
    Q_OBJECT

public:
    // request: board and port; the dialog adds version
    WifiDialog(ReaderConnection *connection, FirmwareUpdate *update, const FirmwareUpdate::Request &request,
               QWidget *parent = nullptr);

    void reject() override; // stops what runs

protected:
    bool event(QEvent *event) override;

private:
    void showNetwork(const ReaderWifi::Network &network);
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
    QWidget *m_entry; // only over USB, not with a screen
    QLabel *m_noEntry;
    QPushButton *m_join;
    QPushButton *m_forget;
    QGroupBox *m_accessBox;
    QLabel *m_access;
    QLineEdit *m_newAccess;
    QPushButton *m_protect;
    QPushButton *m_unprotect;
    QGroupBox *m_firmwareBox;
    QLabel *m_firmware;
    QPushButton *m_look;
    QPushButton *m_install;
    QLabel *m_status;
    QPushButton *m_cancel;
    ReaderWifi::Network m_now; // of the reader
    bool m_asked = false; // for the network, once idle
    std::optional<int> m_offered; // version of the release, 0: not told
};

#endif // WIFIDIALOG_H

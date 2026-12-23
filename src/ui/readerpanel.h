#ifndef READERPANEL_H
#define READERPANEL_H

#include "core/firmwareflasher.h"
#include "core/firmwareupdate.h"

#include <QJsonObject>
#include <QMap>
#include <QPointer>
#include <QWidget>

class QComboBox;
class QFormLayout;
class QGroupBox;
class QLabel;
class QLineEdit;
class QModelIndex;
class QMessageBox;
class QPushButton;
class QTimer;
class ReaderConnection;
class ReaderSearch;

// Seitenleiste: Controller, Verbindung, Reader, Pins, Flashen, Verbinden
class ReaderPanel : public QWidget
{
    Q_OBJECT

public:
    explicit ReaderPanel(ReaderConnection *connection, QWidget *parent = nullptr);

    QString selectedMcu() const;
    QString selectedReader() const;
    int selectedBus() const; // hw::ReaderBus
    int pinGpio(const QString &role) const;
    QString pinNote() const;

public slots:
    void refreshPorts();

signals:
    void logMessage(const QString &text);

private:
    void fillVendors();
    void fillSearch();
    void chooseFound(const QModelIndex &index);
    void fillMcus();
    void syncVendor();
    void selectReportedMcu();
    void selectReportedReader();
    void applyReaderSetting(bool changed);
    void fillConnections();
    bool isWifi() const; // the chosen connection
    void fillNetwork();
    void askPassword(const QString &name, bool wrong);
    void fillReaders();
    void syncBus();
    void rebuildPins();
    void fitWidth();
    void updatePinNote();
    void savePin(const QString &role, int gpio);
    void toggleConnect();
    void onConnectionChanged(bool open);
    void onMessage(const QJsonObject &message);
    void updateControls();
    void flashFirmware();
    // Nothing shipped: says so, true: choose a file
    bool askForOwnFile(const FirmwareUpdate::Request &request);
    FirmwareUpdate::Request flashRequest() const;
    void onReaderReady(const QJsonObject &message);
    void checkForUpdate();
    // unsure: other boards report the same chip
    void askForUpdate(const FirmwareUpdate::Offer &offer);
    void updateFirmware(bool confirmed);
    void hideUpdate();
    void showWifi();
    QString pinSettingsKey(const QString &role) const;

    ReaderConnection *m_connection;
    QLineEdit *m_search;
    QComboBox *m_vendor;
    QComboBox *m_mcu;
    QComboBox *m_transport;
    QComboBox *m_port;
    QLabel *m_portLabel = nullptr;
    QPushButton *m_refreshPorts;
    QComboBox *m_reader;
    QComboBox *m_bus;
    QComboBox *m_i2cAddress;
    static constexpr int BusRows = 2; // bus and address, before the pins
    QGroupBox *m_pinsBox;
    QFormLayout *m_pinsLayout;
    QMap<QString, QComboBox *> m_pinCombos;
    QLabel *m_pinNote;
    QPushButton *m_flash;
    QPushButton *m_cancelFlash; // only while flashing
    QPushButton *m_connect;
    ReaderSearch *m_network;
    QLabel *m_networkNote; // while no reader is found
    QTimer *m_searchAgain;
    bool m_flashNext = false; // once connected
    QLabel *m_status;
    QLabel *m_device;
    QLabel *m_updateNote;
    QPushButton *m_update;
    QPushButton *m_wifi; // readers that load updates themselves
    QString m_updateMcu;              // MCU id the offer is for
    QPointer<QMessageBox> m_updateBox; // open "update needed" question
    FirmwareUpdate *m_firmware;
    FirmwareFlasher *m_flasher; // owned by m_firmware
    QString m_sentSetting;      // last cfgset value this connection
    bool m_settingAnswered = false;
    bool m_syncingReader = false;
    bool m_settingPending = false; // changed while the reader was busy
};

#endif // READERPANEL_H

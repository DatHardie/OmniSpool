#ifndef READERPANEL_H
#define READERPANEL_H

#include "core/firmwareflasher.h"

#include <QJsonObject>
#include <QMap>
#include <QPointer>
#include <QWidget>

class FirmwareUpdate;
class QComboBox;
class QFormLayout;
class QGroupBox;
class QLabel;
class QLineEdit;
class QModelIndex;
class QMessageBox;
class QPushButton;
class ReaderConnection;

// Seitenleiste: Controller, Verbindung, Reader, Pins, Flashen, Verbinden
class ReaderPanel : public QWidget
{
    Q_OBJECT

public:
    explicit ReaderPanel(ReaderConnection *connection, QWidget *parent = nullptr);

    QString selectedMcu() const;
    QString selectedReader() const;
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
    void selectReportedMcu(const QJsonObject &message);
    void fillConnections();
    void fillReaders();
    void rebuildPins();
    void fitWidth();
    void updatePinNote();
    void savePin(const QString &role, int gpio);
    void toggleConnect();
    void onConnectionChanged(bool open);
    void onMessage(const QJsonObject &message);
    void updateControls();
    void flashFirmware();
    void onReaderReady(const QJsonObject &message);
    void checkForUpdate(const QJsonObject &message);
    void askForUpdate(int fw, int protocol, const FirmwareFlasher::Firmware &shipped);
    void updateFirmware(bool confirmed);
    void hideUpdate();
    QString pinSettingsKey(const QString &role) const;

    ReaderConnection *m_connection;
    QLineEdit *m_search;
    QComboBox *m_vendor;
    QComboBox *m_mcu;
    QComboBox *m_transport;
    QComboBox *m_port;
    QPushButton *m_refreshPorts;
    QComboBox *m_reader;
    QGroupBox *m_pinsBox;
    QFormLayout *m_pinsLayout;
    QMap<QString, QComboBox *> m_pinCombos;
    QLabel *m_pinNote;
    QPushButton *m_flash;
    QPushButton *m_connect;
    QLabel *m_status;
    QLabel *m_device;
    QLabel *m_updateNote;
    QPushButton *m_update;
    QString m_updateMcu;              // MCU id the offer is for
    QPointer<QMessageBox> m_updateBox; // open "update needed" question
    FirmwareUpdate *m_firmware;
    FirmwareFlasher *m_flasher; // owned by m_firmware
};

#endif // READERPANEL_H

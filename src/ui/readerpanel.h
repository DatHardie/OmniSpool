#ifndef READERPANEL_H
#define READERPANEL_H

#include "core/firmwareflasher.h"
#include "core/firmwareupdate.h"
#include "core/networkreader.h"

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QPair>
#include <QPointer>
#include <QStringList>
#include <QWidget>

#include <optional>

class QComboBox;
class QGridLayout;
class QLabel;
class QLineEdit;
class QModelIndex;
class QMessageBox;
class QPushButton;
class QTimer;
class ReaderConnection;
class ReaderSearch;
class WiringView;

// Page: board, connection, reader, wiring, flashing, connecting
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
    // Name and text of every serial port
    using Ports = QList<QPair<QString, QString>>;
    void showPorts(const Ports &ports);
    // Known readers first, then the other USB devices
    static Ports portEntries(const QList<QPair<FirmwareFlasher::Port, QString>> &described);

    // State of the reader in two short texts
    enum class State { Off, Busy, Ready };
    State state(QString *title, QString *detail) const;
    void cancelFlashing();
    // The last USB reader, if still plugged in
    void connectLast();

signals:
    void logMessage(const QString &text);
    void finished(bool ok); // only failed flashing
    void stateChanged();
    void flashingChanged(bool running);

private:
    void fillVendors();
    void fillSearch();
    void chooseFound(const QModelIndex &index);
    void fillMcus();
    void syncVendor();
    void selectReportedMcu();
    void selectReportedReader();
    void rememberPort();   // for the next start
    void rememberReader(); // names its port
    void applyReaderSetting(bool changed);
    bool hasBus(int bus) const; // the board has pins for it
    void fillConnections();
    bool isWifi() const; // the chosen connection
    void refreshPorts();
    void fillPorts(const Ports &ports);
    bool renamePorts(const Ports &ports); // false: other ports
    static QHash<QString, QString> devicesOf(const Ports &ports);
    void fillNetwork();
    void askPassword(const QString &name, bool wrong);
    void fillReaders();
    void syncReader();
    void syncBus();
    QString readerKey() const; // per chip
    QString busKey() const;    // per chip and reader
    void rebuildPins();
    void showWiring();
    void savePin(const QString &role, int gpio);
    void showStatus(const QString &text);
    QString noPortText() const;
    void toggleConnect();
    void onConnectionChanged(bool open);
    void onMessage(const QJsonObject &message);
    void updateControls();
    void flashFirmware();
    void startConfirmed();
    // Nothing shipped: says so, true: choose a file
    bool askForOwnFile(const FirmwareUpdate::Request &request);
    FirmwareUpdate::Request flashRequest() const;
    void onReaderReady(const QJsonObject &message);
    void checkForUpdate();
    // unsure: other boards report the same chip
    void askForUpdate(const FirmwareUpdate::Offer &offer);
    void showOffer(const FirmwareUpdate::Offer &offer);
    void closeUpdateBox();
    void showWifi();
    QString pinSettingsKey(const QString &role) const;

    ReaderConnection *m_connection;
    QLineEdit *m_search;
    QComboBox *m_vendor;
    QComboBox *m_mcu;
    QComboBox *m_transport;
    QComboBox *m_port;
    Ports m_serialPorts; // last seen
    QHash<QString, QString> m_usbDevices; // of these, by name
    QString m_lostPort;  // chosen, then unplugged or not found
    QString m_lostDevice; // its USB device, may be empty
    QTimer *m_portTimer;
    QComboBox *m_reader;
    QComboBox *m_bus;
    QComboBox *m_i2cAddress;
    QWidget *m_busField; // with its label
    QWidget *m_addressField;
    WiringView *m_wiring;
    QLabel *m_pinNote;
    QWidget *m_pinsBox; // changes the pins
    QPushButton *m_changePins;
    QWidget *m_pinFields;
    QGridLayout *m_pinGrid;
    QMap<QString, QComboBox *> m_pinCombos;
    QPushButton *m_flash; // names a newer firmware
    QPushButton *m_connect;
    ReaderSearch *m_network;
    QList<NetworkReader> m_readers; // shown, also during the next search
    QLabel *m_networkNote; // while no reader is found
    QTimer *m_searchAgain;
    bool m_searched = false; // one search has ended
    bool m_flashNext = false; // once connected
    std::optional<FirmwareUpdate::Request> m_confirmed; // waits for the reader
    bool m_byItself = false;  // connected at the program start
    bool m_flashing = false;
    int m_percent = -1;
    QLabel *m_status;
    QLabel *m_device;
    QPushButton *m_wifi; // readers that load updates themselves
    QStringList m_told; // reader and offer of the last notice
    QList<QStringList> m_later; // the same, answered with "Later"
    QPointer<QMessageBox> m_updateBox; // open "update needed" question
    FirmwareUpdate *m_firmware;
    FirmwareFlasher *m_flasher; // owned by m_firmware
    QString m_sentSetting;      // last cfgset value this connection
    bool m_settingAnswered = false;
    bool m_syncingReader = false;
    bool m_settingPending = false; // changed while the reader was busy
};

#endif // READERPANEL_H

#ifndef READERPANEL_H
#define READERPANEL_H

#include <QJsonObject>
#include <QMap>
#include <QWidget>

class FirmwareFlasher;
class QComboBox;
class QFormLayout;
class QGroupBox;
class QLabel;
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
    void fillMcus();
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
    void onFlashFinished(bool ok, const QString &error);
    void onReaderReady(const QJsonObject &message);
    QString pinSettingsKey(const QString &role) const;

    ReaderConnection *m_connection;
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
    FirmwareFlasher *m_flasher;
    int m_flashProcess = 0; // status bar token
    QString m_flashPort;
    int m_flashedFw = 0;
    bool m_checkFlashed = false;
};

#endif // READERPANEL_H

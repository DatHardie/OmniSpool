#include "readerpanel.h"

#include "core/firmwareflasher.h"
#include "core/firmwareupdate.h"
#include "core/hardware.h"
#include "core/networklink.h"
#include "core/networkreader.h"
#include "core/processtracker.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/readersearch.h"
#include "core/readerwifi.h"
#include "uihelpers.h"
#include "wifidialog.h"

#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSerialPortInfo>
#include <QSettings>

#include <utility>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

const hw::Mcu *findMcu(const QString &id)
{
    for (const hw::Mcu &m : hw::mcus()) {
        if (m.id == id)
            return &m;
    }
    return nullptr;
}

const hw::Reader *findReader(const QString &id)
{
    for (const hw::Reader &r : hw::readers()) {
        if (r.id == id)
            return &r;
    }
    return nullptr;
}

// Settings keys: the last serial port, the last reader in the network
QString portKey(bool wifi)
{
    return wifi ? u"reader/network"_s : u"reader/port"_s;
}

constexpr int SearchAgainMs = 10000;

// Gespeicherten Eintrag waehlen, sonst ersten waehlbaren
void selectItem(QComboBox *combo, const QVariant &wanted)
{
    const int idx = combo->findData(wanted);
    if (idx >= 0 && combo->model()->flags(combo->model()->index(idx, 0)) & Qt::ItemIsEnabled) {
        combo->setCurrentIndex(idx);
        return;
    }
    for (int i = 0; i < combo->count(); ++i) {
        if (combo->model()->flags(combo->model()->index(i, 0)) & Qt::ItemIsEnabled) {
            combo->setCurrentIndex(i);
            return;
        }
    }
}

// As high as its content; scrolls when the window is too low
class SettingsArea : public QScrollArea
{
public:
    explicit SettingsArea(QWidget *parent)
        : QScrollArea(parent)
    {
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWidgetResizable(true);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    }
    QSize sizeHint() const override
    {
        // Texts wrap beside a scroll bar, too
        const int bar = verticalScrollBar()->sizeHint().width();
        const int least = minimumSizeHint().width();
        const int height = widget() ? widget()->heightForWidth(qMax(width(), least) - bar) : 0;
        return {least, height < 0 ? widget()->sizeHint().height() : height}; // -1: no text wraps
    }
    QSize minimumSizeHint() const override
    {
        // Room for the scroll bar
        return {(widget() ? widget()->minimumSizeHint().width() : 0) + verticalScrollBar()->sizeHint().width(),
                fontMetrics().height() * 6};
    }

protected:
    bool eventFilter(QObject *object, QEvent *event) override
    {
        if (object == widget() && event->type() == QEvent::LayoutRequest)
            updateGeometry();
        return QScrollArea::eventFilter(object, event);
    }
    void resizeEvent(QResizeEvent *event) override
    {
        QScrollArea::resizeEvent(event);
        if (event->size().width() != event->oldSize().width())
            updateGeometry(); // texts wrap elsewhere
    }
};

} // namespace

ReaderPanel::ReaderPanel(ReaderConnection *connection, QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    // The buttons below stay in view
    auto *settings = new SettingsArea(this);
    settings->setObjectName(u"readerSettings"_s);
    auto *content = new QWidget(settings);
    auto *boxes = new QVBoxLayout(content);
    boxes->setContentsMargins(0, 0, 0, 0);
    root->addWidget(settings);

    auto *readerBox = new QGroupBox(tr("Reader"), content);
    auto *form = new QFormLayout(readerBox);
    m_search = new QLineEdit(readerBox);
    m_search->setObjectName(u"mcuSearch"_s);
    m_search->setPlaceholderText(tr("e.g. Uno, Pico, D1 mini"));
    m_search->setToolTip(tr("Finds the microcontroller by board or chip name, across all "
                            "manufacturers."));
    m_search->setClearButtonEnabled(true);
    m_vendor = new QComboBox(readerBox);
    m_vendor->setObjectName(u"vendorCombo"_s);
    m_mcu = new QComboBox(readerBox);
    m_mcu->setObjectName(u"mcuCombo"_s);
    m_transport = new QComboBox(readerBox);
    m_transport->setObjectName(u"transportCombo"_s);
    m_port = new QComboBox(readerBox);
    m_port->setObjectName(u"portCombo"_s);
    m_refreshPorts = new QPushButton(tr("Refresh"), readerBox);
    m_refreshPorts->setToolTip(tr("Search for serial ports or readers in the network again"));
    auto *portRow = new QHBoxLayout;
    portRow->addWidget(m_port, 1);
    portRow->addWidget(m_refreshPorts);
    m_reader = new QComboBox(readerBox);
    m_reader->setObjectName(u"readerCombo"_s);
    // Lange Eintraege duerfen die Seitenleiste nicht verbreitern
    for (QComboBox *combo : {m_vendor, m_mcu, m_transport, m_port, m_reader}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(12);
    }
    form->addRow(tr("Search:"), m_search);
    form->addRow(tr("Manufacturer:"), m_vendor);
    form->addRow(tr("Microcontroller:"), m_mcu);
    form->addRow(tr("Connection:"), m_transport);
    m_portLabel = new QLabel(tr("Port:"), readerBox);
    form->addRow(m_portLabel, portRow);
    m_networkNote = new QLabel(readerBox);
    m_networkNote->setObjectName(u"networkNote"_s);
    m_networkNote->setWordWrap(true);
    m_networkNote->hide();
    form->addRow(m_networkNote);
    m_network = new ReaderSearch(this);
    m_searchAgain = new QTimer(this);
    m_searchAgain->setSingleShot(true);
    form->addRow(tr("RFID reader:"), m_reader);
    boxes->addWidget(readerBox);

    m_pinsBox = new QGroupBox(tr("Reader wiring"), content);
    m_pinsBox->setObjectName(u"pinsBox"_s);
    auto *pinsRoot = new QVBoxLayout(m_pinsBox);
    // Only modules that offer both buses
    m_bus = new QComboBox(m_pinsBox);
    m_bus->setObjectName(u"busCombo"_s);
    m_bus->addItem(u"SPI"_s, hw::BusSpi);
    m_bus->addItem(u"I\u00B2C"_s, hw::BusI2c);
    m_i2cAddress = new QComboBox(m_pinsBox);
    m_i2cAddress->setObjectName(u"i2cAddressCombo"_s);
    // Rows 0 and 1; the pins follow
    m_pinsLayout = new QFormLayout;
    m_pinsLayout->addRow(tr("Bus:"), m_bus);
    m_pinsLayout->addRow(tr("I\u00B2C address:"), m_i2cAddress);
    pinsRoot->addLayout(m_pinsLayout);
    m_pinNote = new QLabel(m_pinsBox);
    m_pinNote->setObjectName(u"pinNote"_s);
    m_pinNote->setWordWrap(true);
    pinsRoot->addWidget(m_pinNote);
    boxes->addWidget(m_pinsBox);
    boxes->addStretch(1);
    settings->setWidget(content);
    content->setAutoFillBackground(false);
    settings->viewport()->setAutoFillBackground(false);

    m_flash = new QPushButton(tr("Flash firmware"), this);
    m_flash->setObjectName(u"flashButton"_s);
    m_flash->setToolTip(tr("Writes the OmniSpool firmware to the microcontroller: ESP chips "
                           "with esptool, the Raspberry Pi Pico via its boot loader drive."));
    m_firmware = new FirmwareUpdate(m_connection, nullptr, this);
    m_flasher = m_firmware->flasher();
    m_cancelFlash = new QPushButton(tr("Cancel flashing"), this);
    m_cancelFlash->setObjectName(u"cancelFlashButton"_s);
    m_cancelFlash->setToolTip(tr("Ends the flash tool or the wait for the board."));
    m_connect = new QPushButton(tr("Connect"), this);
    m_connect->setObjectName(u"connectButton"_s);
    m_status = new QLabel(tr("Not connected"), this);
    m_status->setObjectName(u"statusLabel"_s);
    m_status->setWordWrap(true);
    m_device = new QLabel(tr("Device: -"), this);
    m_device->setObjectName(u"deviceLabel"_s);
    m_device->setWordWrap(true);
    m_updateNote = new QLabel(this);
    m_updateNote->setObjectName(u"updateNote"_s);
    m_updateNote->setWordWrap(true);
    m_update = new QPushButton(tr("Update firmware"), this);
    m_update->setObjectName(u"updateButton"_s);
    m_update->setToolTip(tr("Writes the firmware shipped with this program to the reader."));
    root->addWidget(m_flash);
    root->addWidget(m_cancelFlash);
    root->addWidget(m_connect);
    root->addWidget(m_status);
    root->addWidget(m_device);
    root->addWidget(m_updateNote);
    root->addWidget(m_update);
    m_wifi = new QPushButton(tr("Wi-Fi..."), this);
    m_wifi->setObjectName(u"wifiButton"_s);
    m_wifi->setToolTip(tr("Network of the reader, its access password and new firmware from the web."));
    root->addWidget(m_wifi);
    hideUpdate();
    root->addStretch(1);

    fillVendors();
    fillSearch();
    fillMcus();
    fillReaders();
    fillConnections();
    syncBus();
    rebuildPins();
    refreshPorts();

    connect(m_mcu, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(u"reader/mcu"_s, selectedMcu());
        syncVendor();
        const bool wifi = isWifi();
        fillConnections();
        if (isWifi() != wifi)
            refreshPorts();
        else if (wifi)
            fillNetwork(); // this chip first
        syncBus(); // toolhead boards may lack SPI
        rebuildPins();
    });
    // Another maker: its first chip with firmware
    connect(m_vendor, &QComboBox::currentIndexChanged, this, [this] {
        const QString vendor = m_vendor->currentData().toString();
        const hw::Mcu *current = findMcu(selectedMcu());
        for (int i = 0; i < m_mcu->count() && (!current || current->vendor != vendor); ++i) {
            const hw::Mcu *m = findMcu(m_mcu->itemData(i).toString());
            if (m && m->vendor == vendor && m->supported) {
                m_mcu->setCurrentIndex(i);
                break;
            }
        }
        syncVendor();
    });
    connect(m_reader, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(u"reader/device"_s, selectedReader());
        const hw::Reader *reader = findReader(selectedReader());
        const bool pc = reader && reader->pcDevice;
        m_pinsBox->setVisible(!pc);
        updateControls();
        syncBus();
        rebuildPins();
        if (!m_syncingReader)
            applyReaderSetting(true);
    });
    connect(m_bus, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(u"reader/bus/%1"_s.arg(selectedReader()), m_bus->currentData());
        m_pinsLayout->setRowVisible(m_i2cAddress, selectedBus() == hw::BusI2c && m_i2cAddress->count() > 0);
        rebuildPins();
        if (!m_syncingReader)
            applyReaderSetting(true);
    });
    connect(m_i2cAddress, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(u"reader/i2caddress/%1"_s.arg(selectedReader()),
                             m_i2cAddress->currentData());
        if (!m_syncingReader)
            applyReaderSetting(true);
    });
    connect(m_transport, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(u"reader/connection"_s, m_transport->currentData());
        refreshPorts();
    });
    connect(m_network, &ReaderSearch::changed, this, &ReaderPanel::fillNetwork);
    connect(m_network, &ReaderSearch::finished, this, [this] {
        fillNetwork();
        if (m_network->found().isEmpty())
            m_searchAgain->start(SearchAgainMs); // it may just start
    });
    connect(m_searchAgain, &QTimer::timeout, this, [this] {
        if (isWifi() && m_port->isEnabled())
            refreshPorts();
    });
    connect(m_connection, &ReaderConnection::openFailed, this, [this](const QString &text) {
        m_flashNext = false;
        updateControls();
        if (m_firmware->isRunning())
            return; // it tries again until the reader is back
        m_status->setText(text);
        emit logMessage(text);
    });
    connect(m_connection->network(), &NetworkLink::passwordNeeded, this, &ReaderPanel::askPassword);
    // Kept while more readers answer
    connect(m_port, &QComboBox::activated, this, [this] {
        if (isWifi())
            QSettings().setValue(portKey(true), m_port->currentData());
    });
    connect(m_refreshPorts, &QPushButton::clicked, this, &ReaderPanel::refreshPorts);
    connect(m_connect, &QPushButton::clicked, this, &ReaderPanel::toggleConnect);
    connect(m_connection, &ReaderConnection::connectionChanged,
            this, &ReaderPanel::onConnectionChanged);
    connect(m_connection, &ReaderConnection::messageReceived, this, &ReaderPanel::onMessage);
    connect(m_connection, &ReaderConnection::readerReady, this, &ReaderPanel::onReaderReady);
    // It had the reader when that restarted
    connect(m_firmware, &FirmwareUpdate::finished, this, [this](bool ok) {
        if (ok && m_firmware->result().readerFw >= 0)
            QTimer::singleShot(0, this, [this] {
                onReaderReady({{proto::str(SP_KEY_STATUS), proto::str(SP_ST_READY)}});
            });
    });
    connect(m_connection, &ReaderConnection::actionFinished, this,
            [this](const QString &id, const QJsonObject &reply) {
                if (id != u"readerSetting"_s)
                    return;
                m_settingAnswered = true;
                if (reply.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
                    return;
                //: %1 = setting, e.g. mfrc522,spi,ss=15,rst=0
                emit logMessage(tr("Reader setting sent: %1")
                                    .arg(reply.value(proto::str(SP_KEY_VALUE)).toString()));
                m_connection->refreshIdentity();
            });
    // No answer in time: may be sent again
    connect(m_connection, &ReaderConnection::timedOut, this, [this](const QString &id) {
        if (id == u"readerSetting"_s)
            m_sentSetting.clear();
    });
    connect(m_connection, &ReaderConnection::busyChanged, this, &ReaderPanel::updateControls);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &ReaderPanel::updateControls);
    // Never between two steps of a running task
    const auto applyPending = [this] {
        QTimer::singleShot(0, this, [this] {
            if (std::exchange(m_settingPending, false))
                applyReaderSetting(true); // waits again while a task runs
        });
    };
    connect(m_connection, &ReaderConnection::busyChanged, this, applyPending);
    connect(m_connection->processes(), &ProcessTracker::changed, this, applyPending);
    connect(m_flash, &QPushButton::clicked, this, &ReaderPanel::flashFirmware);
    connect(m_cancelFlash, &QPushButton::clicked, m_firmware, &FirmwareUpdate::cancel);
    connect(m_update, &QPushButton::clicked, this, [this] { updateFirmware(false); });
    connect(m_wifi, &QPushButton::clicked, this, &ReaderPanel::showWifi);
    connect(m_flasher, &FirmwareFlasher::runningChanged, this, &ReaderPanel::updateControls);
    connect(m_firmware, &FirmwareUpdate::runningChanged, this, &ReaderPanel::updateControls);
    connect(m_firmware, &FirmwareUpdate::progress, this, [this](int percent) {
        m_status->setText(tr("Flashing: %1 %").arg(percent));
    });
    connect(m_firmware, &FirmwareUpdate::logMessage, this, &ReaderPanel::logMessage);
    connect(m_firmware, &FirmwareUpdate::status, m_status, &QLabel::setText);
    // Pico: the port may come back under another name
    connect(m_firmware, &FirmwareUpdate::portChanged, this, [this](const QString &port) {
        refreshPorts();
        if (const int idx = m_port->findData(port); idx >= 0)
            m_port->setCurrentIndex(idx);
    });
    fillNetwork();
    updateControls();
}

QString ReaderPanel::selectedMcu() const
{
    return m_mcu->currentData().toString();
}

QString ReaderPanel::selectedReader() const
{
    return m_reader->currentData().toString();
}

int ReaderPanel::selectedBus() const
{
    const hw::Reader *reader = findReader(selectedReader());
    if (!reader || !reader->buses)
        return 0;
    if (reader->buses != (hw::BusSpi | hw::BusI2c))
        return reader->buses;
    // Toolhead boards without SPI at the connectors
    if (hw::readerPins(selectedMcu(), selectedReader(), hw::BusSpi).isEmpty()
        && !hw::readerPins(selectedMcu(), selectedReader(), hw::BusI2c).isEmpty())
        return hw::BusI2c;
    return m_bus->currentData().toInt();
}

int ReaderPanel::pinGpio(const QString &role) const
{
    // No selection is no pin, not GPIO 0
    if (const QComboBox *combo = m_pinCombos.value(role))
        return combo->currentIndex() >= 0 ? combo->currentData().toInt() : -1;
    for (const hw::PinRole &r : hw::readerPins(selectedMcu(), selectedReader(), selectedBus())) {
        if (r.role == role)
            return r.defaultGpio;
    }
    return -1;
}

QString ReaderPanel::pinNote() const
{
    return m_pinNote->text();
}

void ReaderPanel::fillVendors()
{
    for (const hw::Vendor &v : hw::vendors()) {
        QStringList chips;
        bool supported = false;
        for (const hw::Mcu &m : hw::mcus()) {
            if (m.vendor != v.id)
                continue;
            chips << m.name;
            supported = supported || m.supported;
        }
        const QString name = v.boards.isEmpty() ? v.name : u"%1 (%2)"_s.arg(v.name, v.boards);
        ui::addComboItem(m_vendor, name, v.id, supported);
        if (!supported && !chips.isEmpty()) {
            //: %1 = list of microcontrollers
            m_vendor->setItemData(m_vendor->count() - 1, tr("Planned: %1").arg(chips.join(u", "_s)),
                                  Qt::ToolTipRole);
        }
    }
}

// Every chip with its maker, planned ones greyed
void ReaderPanel::fillSearch()
{
    auto *model = new QStandardItemModel(m_search);
    for (const hw::Mcu &m : hw::mcus()) {
        QString maker;
        for (const hw::Vendor &v : hw::vendors()) {
            if (v.id == m.vendor)
                maker = v.name;
        }
        const QString text = u"%1 \u00b7 %2"_s.arg(m.name, maker);
        auto *item = new QStandardItem(m.supported ? text : ui::plannedText(text));
        item->setData(m.id, Qt::UserRole);
        item->setEnabled(m.supported);
        model->appendRow(item);
    }
    auto *completer = new QCompleter(model, m_search);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    m_search->setCompleter(completer);
    connect(completer, qOverload<const QModelIndex &>(&QCompleter::activated), this,
            &ReaderPanel::chooseFound);
}

void ReaderPanel::chooseFound(const QModelIndex &index)
{
    const hw::Mcu *m = findMcu(index.data(Qt::UserRole).toString());
    if (m && m->supported && m_mcu->isEnabled())
        m_mcu->setCurrentIndex(m_mcu->findData(m->id));
    // The completer writes its text afterwards
    QTimer::singleShot(0, m_search, &QLineEdit::clear);
}

// Maker of the chosen chip; other chips hidden
void ReaderPanel::syncVendor()
{
    if (const hw::Mcu *mcu = findMcu(selectedMcu())) {
        const QSignalBlocker blocker(m_vendor);
        m_vendor->setCurrentIndex(m_vendor->findData(mcu->vendor));
    }
    const QString vendor = m_vendor->currentData().toString();
    auto *view = qobject_cast<QListView *>(m_mcu->view());
    for (int i = 0; view && i < m_mcu->count(); ++i) {
        const hw::Mcu *m = findMcu(m_mcu->itemData(i).toString());
        view->setRowHidden(i, !m || m->vendor != vendor);
    }
}

void ReaderPanel::fillMcus()
{
    for (const hw::Mcu &m : hw::mcus()) {
        const QString name = m.experimental ? tr("%1 (experimental)").arg(m.name) : m.name;
        ui::addComboItem(m_mcu, name, m.id, m.supported);
        if (m.experimental) {
            m_mcu->setItemData(m_mcu->count() - 1,
                               tr("Experimental: the firmware is not tested on hardware yet."),
                               Qt::ToolTipRole);
        }
    }
    selectItem(m_mcu, QSettings().value(u"reader/mcu"_s));
    syncVendor();
}

void ReaderPanel::fillReaders()
{
    for (const hw::Reader &r : hw::readers()) {
        ui::addComboItem(m_reader, r.experimental ? tr("%1 (experimental)").arg(r.name) : r.name,
                         r.id, r.supported);
        if (r.experimental) {
            m_reader->setItemData(m_reader->count() - 1,
                                  tr("Experimental: the driver is not or only partly tested on hardware."),
                                  Qt::ToolTipRole);
        }
    }
    selectItem(m_reader, QSettings().value(u"reader/device"_s));
}

// Bus and address fields for the chosen reader
void ReaderPanel::syncBus()
{
    const hw::Reader *reader = findReader(selectedReader());
    const bool both = reader && reader->buses == (hw::BusSpi | hw::BusI2c)
                      && !hw::readerPins(selectedMcu(), selectedReader(), hw::BusSpi).isEmpty();
    const QSignalBlocker busBlocker(m_bus);
    const QSignalBlocker addressBlocker(m_i2cAddress);
    if (both) {
        const int saved = QSettings()
                              .value(u"reader/bus/%1"_s.arg(selectedReader()),
                                     reader->preferI2c ? hw::BusI2c : hw::BusSpi)
                              .toInt();
        m_bus->setCurrentIndex(qMax(0, m_bus->findData(saved)));
    }
    m_i2cAddress->clear();
    const QList<int> addresses = reader ? reader->i2cAddresses : QList<int>();
    for (int a : addresses) {
        const QString hex = u"0x%1"_s.arg(a, 2, 16, QLatin1Char('0')).toUpper().replace(u"0X"_s, u"0x"_s);
        // One address: shown, not selectable
        //: %1 = I2C address, e.g. 0x28
        m_i2cAddress->addItem(addresses.size() == 1 ? tr("%1 (fixed)").arg(hex) : hex, a);
    }
    m_i2cAddress->setEnabled(addresses.size() > 1);
    if (reader && !reader->i2cAddresses.isEmpty()) {
        const int saved = QSettings()
                              .value(u"reader/i2caddress/%1"_s.arg(selectedReader()),
                                     reader->i2cAddresses.first())
                              .toInt();
        m_i2cAddress->setCurrentIndex(qMax(0, m_i2cAddress->findData(saved)));
    }
    m_pinsLayout->setRowVisible(m_bus, both);
    m_pinsLayout->setRowVisible(m_i2cAddress, selectedBus() == hw::BusI2c && m_i2cAddress->count() > 0);
}

void ReaderPanel::fillConnections()
{
    const hw::Mcu *mcu = findMcu(selectedMcu());
    const QSignalBlocker blocker(m_transport);
    // An open connection keeps its kind
    const QVariant wanted = m_connection->isOpen() ? m_transport->currentData() : QSettings().value(u"reader/connection"_s);
    m_transport->clear();
    ui::addComboItem(m_transport, tr("USB serial"), u"usb"_s, true);
    if (mcu && mcu->wifi)
        ui::addComboItem(m_transport, tr("Wi-Fi"), u"wifi"_s, hw::hasNetwork(mcu->id));
    if (mcu && mcu->bluetooth)
        ui::addComboItem(m_transport, tr("Bluetooth"), u"bluetooth"_s, false);
    selectItem(m_transport, wanted);
}

QString ReaderPanel::pinSettingsKey(const QString &role) const
{
    return u"reader/pins/%1/%2/%3"_s.arg(selectedMcu(), selectedReader(), role);
}

void ReaderPanel::rebuildPins()
{
    while (m_pinsLayout->rowCount() > BusRows)
        m_pinsLayout->removeRow(BusRows);
    m_pinCombos.clear();

    const QString mcu = selectedMcu();
    const QList<hw::PinRole> roles = hw::readerPins(mcu, selectedReader(), selectedBus());
    if (roles.isEmpty()) {
        auto *info = new QLabel(tr("The pin layout follows with firmware support "
                                   "for this combination."), m_pinsBox);
        info->setWordWrap(true);
        m_pinsLayout->addRow(info);
        m_pinNote->clear();
        fitWidth();
        return;
    }

    QList<int> fixedPins;
    for (const hw::PinRole &r : roles) {
        if (r.fixed)
            fixedPins << r.defaultGpio;
    }
    for (const hw::PinRole &r : roles) {
        if (r.fixed) {
            const bool i2c = r.role == u"SDA"_s || r.role == u"SCL"_s;
            //: %1 = board pin, e.g. "D5 (GPIO14)"
            auto *label = new QLabel((i2c ? tr("%1 (hardware I\u00B2C, fixed)")
                                          : tr("%1 (hardware SPI, fixed)"))
                                         .arg(hw::pinLabel(mcu, r.defaultGpio)), m_pinsBox);
            m_pinsLayout->addRow(r.role + u':', label);
            continue;
        }
        auto *combo = new QComboBox(m_pinsBox);
        combo->setObjectName(u"pin_"_s + r.role);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(10);
        if (r.optional)
            combo->addItem(tr("not used"), -1);
        for (const hw::BoardPin &p : hw::boardPins(mcu)) {
            if (!fixedPins.contains(p.gpio))
                combo->addItem(hw::pinLabel(mcu, p.gpio), p.gpio);
        }
        const int saved = QSettings().value(pinSettingsKey(r.role), r.defaultGpio).toInt();
        const int idx = combo->findData(saved);
        combo->setCurrentIndex(idx >= 0 ? idx : combo->findData(r.defaultGpio));
        const QString role = r.role;
        connect(combo, &QComboBox::currentIndexChanged, this, [this, combo, role] {
            savePin(role, pinGpio(role));
            updatePinNote();
            applyReaderSetting(true);
        });
        m_pinCombos.insert(r.role, combo);
        combo->setEnabled(m_bus->isEnabled());
        m_pinsLayout->addRow(r.role + u':', combo);
    }
    updatePinNote();
    fitWidth();
}

// Narrow, but never cut text
void ReaderPanel::fitWidth()
{
    setMaximumWidth(qMax(330, minimumSizeHint().width()));
}

void ReaderPanel::savePin(const QString &role, int gpio)
{
    QSettings().setValue(pinSettingsKey(role), gpio);
}

void ReaderPanel::updatePinNote()
{
    const QString mcu = selectedMcu();
    const QList<hw::PinRole> roles = hw::readerPins(mcu, selectedReader(), selectedBus());
    QStringList lines;
    QMap<int, QString> used;
    QStringList defaults;
    for (const hw::PinRole &r : roles) {
        const int gpio = pinGpio(r.role);
        if (used.contains(gpio))
            lines << tr("%1 and %2 use the same pin.").arg(used.value(gpio), r.role);
        used.insert(gpio, r.role);
        if (!r.fixed && !r.optional)
            defaults << u"%1 = %2"_s.arg(r.role, hw::pinLabel(mcu, r.defaultGpio));
        for (const hw::BoardPin &p : hw::boardPins(mcu)) {
            if (p.gpio != gpio || r.fixed)
                continue;
            if (p.strap == 'L')
                lines << tr("%1 is a boot pin and must be LOW at power-up.")
                             .arg(hw::pinLabel(mcu, gpio));
            else if (p.strap == 'H')
                lines << tr("%1 is a boot pin and must be HIGH at power-up.")
                             .arg(hw::pinLabel(mcu, gpio));
        }
    }
    // ESP32-DevKitC V4 user guide, notes on J2 and J3
    if (mcu == u"esp32"_s && !roles.isEmpty())
        lines << tr("Leave the pins CMD, CLK and SD0 to SD3 (D0 to D3) free: they belong to the flash chip, and "
                    "the ESP32 does not start with a wire on them.");
    const bool i2c = selectedBus() == hw::BusI2c;
    // RP2040 Table 280: SDA 4n with SCL 4n+1, or 4n+2 with 4n+3
    const int sda = pinGpio(u"SDA"_s), scl = pinGpio(u"SCL"_s);
    if (i2c && (mcu == u"rp2040"_s || mcu == u"rp2350"_s) && (sda % 2 != 0 || scl % 4 != sda % 4 + 1))
        lines << tr("SDA and SCL must belong to the same I\u00B2C block: SDA on GPIO 0, 4, 8 "
                    "\u2026 with SCL on GPIO 1, 5, 9 \u2026, or SDA on GPIO 2, 6, 10 \u2026 with "
                    "SCL on GPIO 3, 7, 11 \u2026");
    if (i2c && selectedReader() == u"rc522"_s)
        lines << tr("The usual RC522 module is wired for SPI; I\u00B2C needs changes on the "
                    "module.");
    // Elechouse PN532 V3 manual, interface switch
    if (selectedReader() == u"pn532"_s && !roles.isEmpty()) {
        lines << (i2c ? tr("PN532 module switches: 1 ON, 2 OFF for I\u00B2C.")
                      : tr("PN532 module switches: 1 OFF, 2 ON for SPI."));
        // ITEAD PN532 NFC module
        lines << (i2c ? tr("Modules with the switches SET0 and SET1: SET0 on H, SET1 on L for I\u00B2C.")
                      : tr("Modules with the switches SET0 and SET1: SET0 on L, SET1 on H for SPI."));
        lines << tr("On boards with 3.3 V signals, supply the PN532 with 3.3 V.");
        lines << tr("The PN532 is tested over I²C only; magic card functions stay off.");
    }
    // Elechouse CLRC663 V1 manual and schematic
    if (selectedReader() == u"clrc663"_s && !roles.isEmpty()) {
        lines << (i2c ? tr("CLRC663 module switches: 1 ON, 2 ON for I\u00B2C; address 0x2B "
                           "unless J1 or J2 is bridged.")
                      : tr("CLRC663 module switches: 1 OFF, 2 OFF for SPI."));
        lines << tr("The CLRC663 module documents disagree on pin 3V3 (logic supply input "
                    "or regulator output): measure it with only 5 V connected before wiring "
                    "it.");
        lines << tr("CLRC663 modules with a pin SD: connect SD to GND.");
        lines << tr("The CLRC663 is tested over SPI only; magic card functions stay off.");
    }
    if (i2c && !roles.isEmpty())
        lines << tr("The reader gets these settings when the app connects.");
    else if (hw::hasFixedPins(mcu))
        //: %1 = pins, e.g. "RST = D9 (9)"
        lines << tr("This board always uses %1; other pins chosen here have no effect.")
                     .arg(defaults.join(u", "_s));
    else if (!defaults.isEmpty())
        lines << tr("The reader gets these pins when the app connects.");
    // Toolhead boards: connector, supply, power
    const hw::BoardInfo board = hw::boardInfo(mcu);
    if ((board.flags & hw::DisplayBoard) && !roles.isEmpty()) {
        if (!i2c)
            lines << tr("The connector with IO2 to IO21 carries only signals: GND and 3.3 V are on the IIC "
                        "connector.");
        if (selectedReader() == u"rc522"_s)
            lines << tr("Connect RST of the RC522 to 3.3 V.");
    } else if (i2c && !(board.flags & hw::DisplayBoard) && hw::readerPins(mcu, selectedReader(), hw::BusSpi).isEmpty()
             && (findReader(selectedReader()) && (findReader(selectedReader())->buses & hw::BusSpi)))
        lines << tr("This board has no SPI at its connectors; the reader runs on I\u00B2C.");
    if (board.supplyMv == 5000)
        lines << tr("The connector supplies 5 V; a 3.3 V reader needs a 3.3 V regulator.");
    else if (board.supplyMv == 3300)
        lines << tr("The connector supplies 3.3 V for the reader.");
    else if (board.flags & hw::SolderPads)
        lines << tr("The pads carry no supply voltage; take 5 V from another connector "
                    "through a 3.3 V regulator.");
    if (board.flags & hw::SolderPads)
        lines << tr("The reader pins are solder pads without a connector.");
    if (board.flags & hw::FanBoard)
        lines << tr("The I\u00B2C pins are on the fan board header; remove the fan board "
                    "first.");
    if (board.flags & hw::Logic5V)
        lines << tr("A level shifter on the board puts 5 V signals on the I\u00B2C "
                    "connector.");
    if (board.flags & hw::FpcAdapter)
        lines << tr("The pins are on an FPC connector: use an FPC adapter and check pin 1 "
                    "with a continuity test.");
    if (board.flags & hw::Needs24V)
        lines << tr("The board runs only with 24 V at its power input; USB alone does not "
                    "power it.");
    else if (!board.usbJumper.isEmpty())
        //: %1 = jumper name on the board, e.g. "JP3 VUSB"
        lines << tr("Powered over USB only with the jumper %1 set.").arg(board.usbJumper);
    // Elechouse ST25R3916B module data sheet, M5Stack U216 page
    if (selectedReader() == u"st25r3916"_s && !roles.isEmpty()) {
        lines << (i2c ? tr("ST25R3916 on I\u00B2C: M5Stack NFC Unit (5 V, no IRQ pin), or the "
                           "Elechouse module with its solder pad I2C closed.")
                      : tr("ST25R3916 on SPI: the Elechouse module as delivered."));
        lines << tr("The Elechouse module needs 5 V; its signals are 3.3 V.");
        if (!board.fiveVolt.isEmpty())
            //: %1 = connector pins, e.g. P3-1
            lines << tr("5 V for the module: %1.").arg(board.fiveVolt);
        lines << tr("IRQ is optional: without it the firmware asks the chip over the bus.");
        lines << tr("The ST25R3916 is not tested on hardware yet; magic card functions "
                    "stay off.");
    }
    // PN5180 data sheet Tables 124, 128
    if (selectedReader() == u"pn5180"_s && !roles.isEmpty()) {
        lines << tr("The PN5180 module needs 5 V (RF driver, up to 250 mA) and 3.3 V (logic, "
                    "about 40 mA); its signals are 3.3 V.");
        if (!board.fiveVolt.isEmpty())
            //: %1 = connector pins, e.g. P3-1
            lines << tr("5 V for the PN5180: %1.").arg(board.fiveVolt);
        if (board.flags & hw::FiveVoltJumper)
            lines << tr("Pin VUSB carries the USB 5 V only with solder bridge SJ1 closed.");
        if (board.flags & hw::FiveVoltUnclear)
            lines << tr("The board's documents disagree whether pin 5V carries the USB 5 V: "
                        "measure it before wiring.");
        if (board.flags & hw::UsbBudget500)
            lines << tr("USB supplies 500 mA for all outputs together; the PN5180 takes up to "
                        "about 290 mA of it.");
        if (pinGpio(u"BUSY"_s) < 0)
            lines << tr("Choose a free pin for BUSY.");
        lines << tr("The PN5180 is not tested on hardware yet; magic card functions stay "
                    "off.");
    }
    // Elechouse module schematics; UM10936, UM11495
    const bool pn7150 = selectedReader() == u"pn7150"_s, pn7160 = selectedReader() == u"pn7160"_s;
    if ((pn7150 || pn7160) && !roles.isEmpty()) {
        lines << tr("IRQ and VEN must both be connected: the modules have no pull resistor on "
                    "VEN, and the chip is read only when IRQ is high.");
        if (pn7150)
            lines << tr("PN7150 module: VBAT 3 to 5 V, PVDD 3.3 V; the I\u00B2C pull-ups are on "
                        "the module.");
        else
            lines << tr("PN7160 module: VDD 3.3 V, VANT 3.3 V or 5 V, DWL left open. Before "
                        "5 V on VANT check that VDD and VANT are not connected (the schematic "
                        "shows a 0 \u03A9 bridge R25).");
        if (pn7160 && i2c)
            lines << tr("The PN7160 module has no I\u00B2C pull-ups: 2.2 k\u03A9 from SDA and "
                        "SCL to 3.3 V.");
        if (pn7160)
            lines << tr("OmniSpool never changes the chip's stored settings; its RF supply "
                        "setting must fit the VANT voltage.");
        //: %1 = reader chip, PN7150 or PN7160
        lines << tr("The %1 is not tested on hardware yet; this chip cannot send the frames "
                    "for magic card functions.")
                     .arg(pn7150 ? u"PN7150"_s : u"PN7160"_s);
    }
    m_pinNote->setText(lines.join(u'\n'));
}

bool ReaderPanel::isWifi() const
{
    return m_transport->currentData() == u"wifi"_s;
}

// The chosen chip first; others tell theirs when connected
void ReaderPanel::fillNetwork()
{
    if (!isWifi() || m_connection->isOpen())
        return;
    QString wanted = m_port->currentData().toString();
    if (wanted.isEmpty() || m_network->isRunning())
        wanted = QSettings().value(portKey(true)).toString();
    m_port->clear();
    int matching = 0;
    for (const NetworkReader &reader : m_network->found()) {
        const QStringList boards = hw::mcuCandidates(reader.mcu, 0, 0, reader.board);
        const hw::Mcu *mcu = boards.size() == 1 ? findMcu(boards.first()) : nullptr;
        const QString chip = mcu ? mcu->name : reader.mcu;
        const bool fits = boards.contains(selectedMcu());
        m_port->insertItem(fits ? matching++ : m_port->count(),
                           chip.isEmpty() ? reader.name : u"%1 - %2"_s.arg(reader.name, chip),
                           NetworkReader::portOf(reader.name));
    }
    m_port->setCurrentIndex(m_port->count() > 0 ? qMax(0, m_port->findData(wanted)) : -1);
    m_networkNote->setVisible(m_port->count() == 0);
    m_networkNote->setText(m_network->isRunning()
                               ? tr("Looking for readers in the network ...")
                               : tr("No reader found. A new reader needs your network first: connect it once over USB "
                                    "and enter the network under \"Wi-Fi...\"; a reader with a screen joins it in its "
                                    "settings. A reader behind a router is found once it was connected over USB."));
}

// The connection goes on with the answer
void ReaderPanel::askPassword(const QString &name, bool wrong)
{
    updateControls();
    m_status->setText(tr("Not connected"));
    auto *box = new QInputDialog(this);
    box->setObjectName(u"accessPasswordBox"_s);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowTitle(tr("Access password"));
    //: %1 = name of the reader in the network
    const QString question = tr("Password of the reader %1:").arg(name);
    box->setLabelText(wrong ? tr("The password is wrong.") + u'\n' + question : question);
    box->setTextEchoMode(QLineEdit::Password);
    connect(box, &QInputDialog::textValueSelected, this, [this](const QString &password) {
        m_connection->network()->usePassword(password);
        m_status->setText(tr("Connecting ..."));
        updateControls();
    });
    connect(box, &QInputDialog::rejected, this, [this] { m_flashNext = false; });
    box->open();
}

void ReaderPanel::refreshPorts()
{
    m_searchAgain->stop();
    m_portLabel->setText(isWifi() ? tr("Device:") : tr("Port:"));
    if (isWifi()) {
        if (!m_connection->isOpen() && !m_connection->isOpening())
            m_network->start();
        return;
    }
    m_network->stop();
    m_networkNote->hide();
    QVariant wanted = m_port->currentData();
    if (m_port->count() == 0 || NetworkReader::isPort(wanted.toString()))
        wanted = QSettings().value(portKey(false));
    m_port->clear();
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        QString label = info.portName();
        if (!info.description().isEmpty())
            label = u"%1 - %2"_s.arg(info.portName(), info.description());
        m_port->addItem(label, info.portName());
    }
    const int idx = m_port->findData(wanted);
    if (idx >= 0)
        m_port->setCurrentIndex(idx);
}

void ReaderPanel::toggleConnect()
{
    if (m_connection->isOpen()) {
        m_connection->close();
        return;
    }
    if (m_connection->isOpening()) {
        m_connection->close();
        onConnectionChanged(false);
        return;
    }
    const QString port = m_port->currentData().toString();
    if (port.isEmpty()) {
        m_status->setText(isWifi() ? tr("No reader found in the network yet.") : tr("No serial port selected."));
        return;
    }
    for (const NetworkReader &reader : m_network->found()) {
        if (NetworkReader::portOf(reader.name) == port)
            reader.remember(); // the way to it
    }
    m_network->stop();
    m_searchAgain->stop();
    QString error;
    if (!m_connection->open(port, &error)) {
        m_status->setText(tr("Could not open %1: %2").arg(port, error));
        return;
    }
    QSettings().setValue(portKey(isWifi()), port);
    if (m_connection->isOpening()) {
        m_status->setText(tr("Connecting ..."));
        updateControls();
    }
}

void ReaderPanel::onConnectionChanged(bool open)
{
    const QString port = m_port->currentData().toString();
    m_status->setText(open ? tr("Connected to %1").arg(NetworkReader::shownPort(port))
                           : tr("Not connected"));
    if (!open) {
        m_flashNext = false;
        m_device->setText(tr("Device: -"));
        hideUpdate();
        m_sentSetting.clear();
        m_settingAnswered = false;
        m_settingPending = false;
    }
    updateControls();
}

void ReaderPanel::updateControls()
{
    const hw::Reader *reader = findReader(selectedReader());
    const bool pc = reader && reader->pcDevice;
    const bool flashing = m_flasher->isRunning() || m_firmware->isRunning();
    const bool open = m_connection->isOpen(), opening = m_connection->isOpening();
    const bool idle = !open && !opening && !flashing;
    m_connect->setText(open ? tr("Disconnect") : opening ? tr("Cancel") : tr("Connect"));
    m_search->setEnabled(idle && !pc);
    m_vendor->setEnabled(idle && !pc);
    m_mcu->setEnabled(idle && !pc);
    for (QWidget *w : {static_cast<QWidget *>(m_transport), static_cast<QWidget *>(m_port),
                       static_cast<QWidget *>(m_refreshPorts), static_cast<QWidget *>(m_reader)})
        w->setEnabled(idle);
    m_connect->setEnabled(!flashing);
    m_cancelFlash->setVisible(flashing);
    const bool free = !flashing && !opening && !m_connection->isTaskRunning();
    m_flash->setEnabled(free && !pc && FirmwareFlasher::canFlash(selectedMcu()));
    m_update->setEnabled(free);
    m_wifi->setVisible(ReaderWifi::isSupported(m_connection->readerInfo()));
    m_wifi->setEnabled(free);
    // A change here reaches the reader at once
    const bool wiring = free;
    m_bus->setEnabled(wiring);
    m_i2cAddress->setEnabled(wiring && m_i2cAddress->count() > 1); // else fixed
    for (QComboBox *combo : std::as_const(m_pinCombos))
        combo->setEnabled(wiring);
}

void ReaderPanel::flashFirmware()
{
    // Without a cable the running firmware takes it
    if (isWifi() && !m_connection->isOpen()) {
        toggleConnect();
        m_flashNext = m_connection->isOpening();
        return;
    }
    FirmwareUpdate::Request request;
    bool other = false;
    for (;;) {
        // The reader may report another board meanwhile
        if (request.mcu != selectedMcu()) {
            if (!request.mcu.isEmpty())
                //: %1 = microcontroller, e.g. ESP32-S3
                emit logMessage(tr("The board is now %1; please confirm again.")
                                    .arg(m_mcu->currentText()));
            // Shipped firmware first, other file on request
            request = flashRequest();
            if (!m_firmware->canStart(request.mcu, request.port))
                return;
        }
        if (request.firmware.path.isEmpty()) {
            if (!other && !askForOwnFile(request))
                return;
            const QString dir = FirmwareFlasher::firmwareDir();
            //: %1 = file patterns, e.g. *.uf2 *.bin *.hex
            request.firmware.path = QFileDialog::getOpenFileName(
                this, tr("Choose firmware file"), QFileInfo(dir).isDir() ? dir : QString(),
                tr("Firmware (%1)").arg(FirmwareFlasher::filePatterns(request.mcu)));
            if (request.firmware.path.isEmpty())
                return;
        }
        const QString question = FirmwareUpdate::question(request);
        QMessageBox box(QMessageBox::Question, tr("Flash firmware"), question,
                        QMessageBox::Cancel, this);
        QPushButton *flash = box.addButton(tr("Flash"), QMessageBox::AcceptRole);
        QPushButton *choose = box.addButton(tr("Other file..."), QMessageBox::ActionRole);
        box.setDefaultButton(flash);
        box.exec();
        other = box.clickedButton() == choose;
        if (other) {
            request.firmware = {};
            continue;
        }
        if (box.clickedButton() != flash) {
            emit logMessage(tr("Cancelled."));
            return;
        }
        if (request.mcu == selectedMcu())
            break;
    }
    m_firmware->start(request);
}

// Sidebar choice, shipped firmware, confirmed
bool ReaderPanel::askForOwnFile(const FirmwareUpdate::Request &request)
{
    const QString text = FirmwareUpdate::noFirmware(request.mcu, request.mcuName);
    emit logMessage(text);
    QMessageBox box(QMessageBox::Warning, tr("No firmware"),
                    text + u"\n\n"_s + tr("You can also choose a firmware file yourself."),
                    QMessageBox::Cancel, this);
    QPushButton *choose = box.addButton(tr("Choose file..."), QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == choose;
}

FirmwareUpdate::Request ReaderPanel::flashRequest() const
{
    const QString mcu = selectedMcu();
    return {mcu, m_mcu->currentText(),
            FirmwareFlasher::usablePort(mcu, m_port->currentData().toString()),
            FirmwareFlasher::bundledFirmware(mcu), true,
            m_connection->readerInfo().supports(proto::str(SP_CMD_FW_UPDATE))};
}

// After the flash check: chip and update
void ReaderPanel::onReaderReady(const QJsonObject &message)
{
    if (m_firmware->isRunning())
        return; // the update has the reader
    selectReportedMcu();
    selectReportedReader();
    // Restarted: setting forgotten; unanswered: perhaps its cause
    const bool again = m_settingAnswered
                       && message.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_READY);
    if (again)
        m_sentSetting.clear();
    applyReaderSetting(again);
    checkForUpdate();
    if (std::exchange(m_flashNext, false) && !m_updateBox)
        QTimer::singleShot(0, this, &ReaderPanel::flashFirmware); // not from inside a reader signal
}

// The sidebar follows the reported bus
void ReaderPanel::selectReportedReader()
{
    const QList<ReaderInfo::Frontend> fronts = m_connection->readerInfo().readers();
    if (fronts.isEmpty() || fronts.first().bus.isEmpty())
        return;
    const int bus = fronts.first().bus == proto::str(SP_BUS_I2C) ? hw::BusI2c : hw::BusSpi;
    const QStringList fits = hw::readersForChip(fronts.first().chip, bus);
    if (fits.isEmpty())
        return;
    const hw::Reader *current = findReader(selectedReader());
    const bool sameChip = current && fits.contains(current->id);
    m_syncingReader = true;
    if (!sameChip || !(current->buses & bus)
        || hw::readerPins(selectedMcu(), current->id, bus).isEmpty()) {
        const int idx = m_reader->findData(fits.first());
        if (idx >= 0) {
            m_reader->setCurrentIndex(idx);
            //: %1 = reader, e.g. RC522 (MFRC522)
            emit logMessage(tr("Reader set to %1, as reported by the reader.")
                                .arg(m_reader->itemText(idx)));
        }
    }
    if (selectedBus() != bus && m_bus->findData(bus) >= 0) {
        m_bus->setCurrentIndex(m_bus->findData(bus));
        //: %1 = SPI or I2C
        emit logMessage(tr("Bus set to %1, as reported by the reader.").arg(m_bus->currentText()));
    }
    m_syncingReader = false;
}

// cfgset if no reader chip was found or the choice changed
void ReaderPanel::applyReaderSetting(bool changed)
{
    const ReaderInfo info = m_connection->readerInfo();
    if (!m_connection->isOpen() || !info.isSupported() || !info.supports(proto::str(SP_CMD_CFG_SET)))
        return;
    QHash<QString, int> pins;
    for (const hw::PinRole &r : hw::readerPins(selectedMcu(), selectedReader(), selectedBus()))
        pins.insert(r.role, pinGpio(r.role));
    const QString value = hw::readerSetting(selectedMcu(), selectedReader(), selectedBus(),
                                            m_i2cAddress->currentData().toInt(), pins);
    if (value.isEmpty() || value == m_sentSetting || (!changed && info.hasChip()))
        return;
    // "mfrc522,spi,...": the chip comes first
    if (const QString chip = value.section(u',', 0, 0); !info.chips().contains(chip)) {
        m_sentSetting = value; // said once per connection
        //: %1 = reader, e.g. PN5180
        emit logMessage(tr("This board cannot use the %1.").arg(m_reader->currentText()));
        return;
    }
    if (m_connection->isTaskRunning()) {
        m_settingPending = true;
        return;
    }
    m_sentSetting = value;
    m_settingAnswered = false;
    const QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_CFG_SET)},
                              {proto::str(SP_KEY_NAME), proto::str(SP_CFG_READER)},
                              {proto::str(SP_KEY_VALUE), value}};
    if (!m_connection->startAction(u"readerSetting"_s, tr("Reader setting"), command))
        m_sentSetting.clear();
}

// The sidebar follows the reported chip
void ReaderPanel::selectReportedMcu()
{
    const QStringList ids = FirmwareUpdate::boards(m_connection->readerInfo(), m_port->currentData().toString());
    // Boards sharing chip and USB ID: keep the user's choice
    const QString id = ids.size() == 1 ? ids.first() : QString();
    const int idx = m_mcu->findData(id);
    if (id.isEmpty() || idx < 0 || id == selectedMcu())
        return;
    m_mcu->setCurrentIndex(idx);
    //: %1 = microcontroller, e.g. ESP32-S3
    emit logMessage(tr("Microcontroller set to %1, as reported by the reader.")
                        .arg(findMcu(id)->name));
}

// Offers shipped firmware newer than the reader's
void ReaderPanel::checkForUpdate()
{
    hideUpdate();
    const ReaderInfo info = m_connection->readerInfo();
    if (const auto [code, text] = FirmwareUpdate::boardRefusal(info, {}); !code.isEmpty())
        emit logMessage(text);
    const FirmwareUpdate::Offer offer = FirmwareUpdate::check(
        info, FirmwareUpdate::boards(info, m_port->currentData().toString()), selectedMcu());
    m_updateMcu = offer.board;
    if (offer.missing)
        emit logMessage(FirmwareUpdate::noFirmware(m_updateMcu,
                                                   m_mcu->itemText(m_mcu->findData(m_updateMcu))));
    if (!offer.newer)
        return;
    m_updateNote->setText(tr("Firmware update available: v%1 → v%2").arg(info.firmware()).arg(offer.shipped.fw));
    m_updateNote->show();
    m_update->show();
    emit logMessage(FirmwareUpdate::offerText(info, offer));
    if (offer.required)
        askForUpdate(offer);
}

// Window-modal, so reader messages keep flowing
void ReaderPanel::askForUpdate(const FirmwareUpdate::Offer &offer)
{
    if (m_updateBox)
        return;
    //: %5 = name of the board
    QString text = tr("The reader runs firmware v%1 (protocol %2). This program needs protocol %3 "
                      "to work with the reader.\n\nWrite firmware v%4 for the %5 now? The "
                      "firmware on the controller is replaced. Tags are not touched.")
                       .arg(m_connection->readerInfo().firmware())
                       .arg(m_connection->readerInfo().protocol())
                       .arg(SP_PROTOCOL_VERSION)
                       .arg(offer.shipped.fw)
                       .arg(m_mcu->itemText(m_mcu->findData(m_updateMcu)));
    if (const QString note = FirmwareUpdate::driveNote(m_updateMcu); !note.isEmpty())
        text += u"\n\n"_s + note;
    if (offer.unsure)
        text += u"\n\n"_s
                + tr("Check the board first: other boards report the same chip. The firmware of "
                     "another board can leave outputs such as a heater switched on. If yours is "
                     "a different one, choose \"Later\", disconnect and pick it in the sidebar.");
    auto *box = new QMessageBox(QMessageBox::Warning, tr("Firmware update needed"), text,
                                QMessageBox::NoButton, this);
    box->setObjectName(u"updateNeededBox"_s);
    box->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton *now = box->addButton(tr("Update now"), QMessageBox::AcceptRole);
    QPushButton *later = box->addButton(tr("Later"), QMessageBox::RejectRole);
    box->setDefaultButton(offer.unsure ? later : now);
    connect(box, &QMessageBox::buttonClicked, this, [this, now](QAbstractButton *clicked) {
        m_updateBox.clear(); // closes by itself
        if (clicked == now)
            updateFirmware(true);
    });
    m_updateBox = box;
    box->open();
}

// confirmed: the question box already asked
void ReaderPanel::updateFirmware(bool confirmed)
{
    if (m_updateMcu != selectedMcu()) {
        const int idx = m_mcu->findData(m_updateMcu);
        if (idx < 0)
            return;
        m_mcu->setCurrentIndex(idx);
    }
    const FirmwareUpdate::Request request = flashRequest();
    if (!confirmed || request.firmware.path.isEmpty()) {
        flashFirmware(); // asks, or for an own file
        return;
    }
    m_firmware->start(request);
}

void ReaderPanel::showWifi()
{
    auto *dialog = new WifiDialog(m_connection, m_firmware, flashRequest(), this);
    dialog->setObjectName(u"wifiDialog"_s);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

void ReaderPanel::hideUpdate()
{
    m_updateNote->hide();
    m_update->hide();
    if (m_updateBox)
        m_updateBox->close();
    m_updateBox.clear(); // deleted later, may still exist
}

void ReaderPanel::onMessage(const QJsonObject &message)
{
    if (!message.contains(proto::str(SP_KEY_DEVICE)))
        return;
    m_device->setText(tr("Device: %1\nFirmware: v%2")
                          .arg(message.value(proto::str(SP_KEY_DEVICE)).toString(),
                               message.value(proto::str(SP_KEY_FW)).toVariant().toString()));
}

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
#include "core/usbreader.h"
#include "uihelpers.h"
#include "widgets.h"
#include "wifidialog.h"
#include "wiringview.h"

#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSerialPortInfo>
#include <QSettings>
#include <QSortFilterProxyModel>

#include <algorithm>
#include <utility>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

const hw::Reader *findReader(const QString &id)
{
    for (const hw::Reader &r : hw::readers()) {
        if (r.id == id)
            return &r;
    }
    return nullptr;
}

// Settings keys: last serial port, last network reader
QString portKey(bool wifi)
{
    return wifi ? u"reader/network"_s : u"reader/port"_s;
}

// USB device of the last serial port
constexpr auto DeviceKey = "reader/portDevice"_L1;
constexpr int SearchAgainMs = 10000;
constexpr int PortsMs = 2000;

ReaderPanel::Ports serialPorts()
{
    QList<QPair<FirmwareFlasher::Port, QString>> described;
    for (const QSerialPortInfo &info : ReaderConnection::usablePorts()) {
        described.append({{info.portName(), info.systemLocation(), info.vendorIdentifier(), info.productIdentifier(),
                           info.serialNumber()},
                          info.description()});
    }
    return ReaderPanel::portEntries(described);
}

QString portText(const QString &first, const QString &second)
{
    return second.isEmpty() ? first : u"%1 - %2"_s.arg(first, second);
}

bool hasPort(const ReaderPanel::Ports &ports, const QString &name)
{
    return std::any_of(ports.cbegin(), ports.cend(), [&name](const auto &port) { return port.first == name; });
}

// Selects the saved entry, else the first
void selectItem(QComboBox *combo, const QVariant &wanted)
{
    combo->setCurrentIndex(qMax(0, combo->findData(wanted)));
}

// Offers entries that hold every typed word
class WordCompleter : public QCompleter
{
public:
    WordCompleter(QAbstractItemModel *entries, QObject *parent)
        : QCompleter(parent)
        , m_filter(new QSortFilterProxyModel(this))
    {
        m_filter->setSourceModel(entries);
        setModel(m_filter);
    }
    QStringList splitPath(const QString &path) const override
    {
        QString pattern = u"^"_s;
        for (const QString &word : path.split(u' ', Qt::SkipEmptyParts)) {
            // "2" means Pico 2, not RP2040
            const QString start = word.size() == 1 ? u"(?<!\\w)"_s : QString();
            pattern += u"(?=.*"_s + start + QRegularExpression::escape(word) + u')';
        }
        m_filter->setFilterRegularExpression(QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption));
        return {QString()}; // the filter has done it
    }

private:
    QSortFilterProxyModel *m_filter;
};

} // namespace

ReaderPanel::ReaderPanel(ReaderConnection *connection, QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
{
    const ui::PageLayout page = ui::pageLayout(this, tr("Reader"));
    auto *content = new QWidget(this);
    auto *columns = new QHBoxLayout(content);
    columns->setContentsMargins(0, 0, 0, 0);
    columns->setSpacing(16);
    auto *left = new QVBoxLayout;
    left->setSpacing(12);

    auto *board = new ui::Card(content);
    auto *boardRows = new QVBoxLayout(board);
    boardRows->setSpacing(12);
    m_search = new QLineEdit(board);
    m_search->setObjectName(u"mcuSearch"_s);
    m_search->setPlaceholderText(tr("e.g. Uno, Pico, D1 mini"));
    m_search->setClearButtonEnabled(true);
    const auto combo = [](const QString &name, QWidget *parent) {
        QComboBox *c = ui::cutCombo(parent);
        c->setObjectName(name);
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(8);
        return c;
    };
    m_vendor = combo(u"vendorCombo"_s, board);
    m_mcu = combo(u"mcuCombo"_s, board);
    m_reader = combo(u"readerCombo"_s, board);
    // Only modules that offer both buses
    m_bus = combo(u"busCombo"_s, board);
    m_bus->addItem(u"SPI"_s, hw::BusSpi);
    m_bus->addItem(u"I\u00B2C"_s, hw::BusI2c);
    m_i2cAddress = combo(u"i2cAddressCombo"_s, board);
    QGridLayout *grid = ui::fieldGrid(2);
    grid->addWidget(ui::labelled(tr("Search"), m_search, board), 0, 0);
    grid->addWidget(ui::labelled(tr("Manufacturer"), m_vendor, board), 0, 1);
    // Long names
    grid->addWidget(ui::labelled(tr("Microcontroller"), m_mcu, board), 1, 0, 1, 2);
    grid->addWidget(ui::labelled(tr("RFID reader"), m_reader, board), 2, 0, 1, 2);
    m_busField = ui::labelled(tr("Bus"), m_bus, board);
    m_addressField = ui::labelled(tr("I\u00B2C address"), m_i2cAddress, board);
    grid->addWidget(m_busField, 3, 0);
    grid->addWidget(m_addressField, 3, 1);
    boardRows->addWidget(ui::headLabel(tr("Board and reader"), board));
    boardRows->addLayout(grid);
    left->addWidget(board);

    auto *link = new ui::Card(content);
    auto *linkRows = new QVBoxLayout(link);
    linkRows->setSpacing(12);
    m_transport = combo(u"transportCombo"_s, link);
    m_port = combo(u"portCombo"_s, link);
    QGridLayout *linkGrid = ui::fieldGrid(2);
    linkGrid->addWidget(ui::labelled(tr("Over"), m_transport, link), 0, 0);
    linkGrid->addWidget(ui::labelled(tr("Port"), m_port, link), 1, 0, 1, 2); // long names
    m_networkNote = new QLabel(link);
    m_networkNote->setObjectName(u"networkNote"_s);
    m_networkNote->setWordWrap(true);
    m_networkNote->hide();
    linkRows->addWidget(ui::headLabel(tr("Connection"), link));
    linkRows->addLayout(linkGrid);
    linkRows->addWidget(m_networkNote);
    left->addWidget(link);
    m_network = new ReaderSearch(this);
    m_searchAgain = new QTimer(this);
    m_searchAgain->setObjectName(u"searchAgain"_s);
    m_searchAgain->setSingleShot(true);
    m_searchAgain->setInterval(SearchAgainMs);
    m_portTimer = new QTimer(this);
    m_portTimer->setObjectName(u"portTimer"_s);
    m_portTimer->start(PortsMs);

    m_connect = ui::makeBig(ui::button(tr("Connect"), ui::Icon::Usb, content), true);
    m_connect->setObjectName(u"connectButton"_s);
    m_flash = ui::makeBig(ui::button(tr("Flash firmware"), ui::Icon::Chip, content));
    m_flash->setObjectName(u"flashButton"_s);
    m_firmware = new FirmwareUpdate(m_connection, nullptr, this);
    m_flasher = m_firmware->flasher();
    m_wifi = ui::makeBig(ui::button(tr("Wi-Fi..."), ui::Icon::Wifi, content));
    m_wifi->setObjectName(u"wifiButton"_s);
    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(10);
    buttons->addWidget(m_connect);
    buttons->addWidget(m_flash);
    buttons->addWidget(m_wifi);
    buttons->addStretch(1);
    left->addLayout(buttons);
    m_status = new QLabel(tr("Not connected"), content);
    m_status->hide();
    m_status->setObjectName(u"statusLabel"_s);
    m_status->setWordWrap(true);
    // Names from outside never widen the page
    QSizePolicy narrow = m_status->sizePolicy();
    narrow.setHorizontalPolicy(QSizePolicy::Ignored);
    m_status->setSizePolicy(narrow);
    m_device = ui::mutedLabel({}, content);
    m_device->setObjectName(u"deviceLabel"_s);
    m_device->hide();
    left->addWidget(m_status);
    left->addWidget(m_device);
    left->addStretch(1);
    columns->addLayout(left, 1);

    auto *right = new QVBoxLayout;
    auto *wiring = new ui::Card(content);
    wiring->setObjectName(u"wiringBox"_s);
    auto *wires = new QVBoxLayout(wiring);
    wires->setSpacing(12);
    m_wiring = new WiringView(wiring);
    m_wiring->setObjectName(u"wiring"_s);
    m_pinNote = new QLabel(wiring);
    m_pinNote->setObjectName(u"pinNote"_s);
    m_pinNote->setWordWrap(true);
    m_pinsBox = new QWidget(wiring);
    m_pinsBox->setObjectName(u"pinsBox"_s);
    auto *pinRows = new QVBoxLayout(m_pinsBox);
    pinRows->setContentsMargins(0, 0, 0, 0);
    pinRows->setSpacing(12);
    m_changePins = ui::button(tr("Change pins"), m_pinsBox);
    m_changePins->setObjectName(u"changePins"_s);
    m_pinFields = new QWidget(m_pinsBox);
    m_pinGrid = ui::fieldGrid(2);
    m_pinFields->setLayout(m_pinGrid);
    m_pinFields->hide();
    pinRows->addWidget(m_changePins);
    pinRows->addWidget(m_pinFields);
    wires->addWidget(ui::headLabel(tr("Wiring"), wiring));
    wires->addWidget(m_wiring);
    wires->addWidget(m_pinNote);
    wires->addWidget(m_pinsBox);
    right->addWidget(wiring);
    right->addStretch(1);
    columns->addLayout(right, 1);
    QScrollArea *scroll = ui::pageScroll(content);
    scroll->setObjectName(u"readerSettings"_s);
    page.content->addWidget(scroll, 1);
    connect(m_changePins, &QPushButton::clicked, this, [this] {
        m_changePins->hide();
        m_pinFields->show();
    });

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
        QSettings().setValue(u"reader/mcu/"_s + m_vendor->currentData().toString(), selectedMcu());
        syncReader();
        QSettings().setValue(readerKey(), selectedReader());
        const bool wifi = isWifi();
        fillConnections();
        if (isWifi() != wifi)
            refreshPorts();
        else if (wifi)
            fillNetwork(); // this chip first
        updateControls();
        syncBus(); // some boards have one bus only
        rebuildPins();
    });
    // Another maker: its last chip, else its first
    connect(m_vendor, &QComboBox::currentIndexChanged, this, [this] {
        const QString vendor = m_vendor->currentData().toString();
        const QString last = QSettings().value(u"reader/mcu/"_s + vendor).toString();
        int idx = -1;
        for (int i = 0; i < m_mcu->count(); ++i) {
            const hw::Mcu *m = hw::findMcu(m_mcu->itemData(i).toString());
            if (m && m->vendor == vendor && (idx < 0 || m->id == last))
                idx = i;
        }
        const hw::Mcu *current = hw::findMcu(selectedMcu());
        if (idx >= 0 && (!current || current->vendor != vendor))
            m_mcu->setCurrentIndex(idx);
        syncVendor();
    });
    connect(m_reader, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(readerKey(), selectedReader());
        updateControls();
        syncBus();
        rebuildPins();
        if (!m_syncingReader)
            applyReaderSetting(true);
    });
    connect(m_bus, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(busKey(), m_bus->currentData());
        m_addressField->setVisible(selectedBus() == hw::BusI2c && m_i2cAddress->count() > 1);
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
        updateControls();
    });
    connect(m_network, &ReaderSearch::changed, this, &ReaderPanel::fillNetwork);
    connect(m_network, &ReaderSearch::finished, this, [this] {
        m_readers = m_network->found();
        m_searched = true;
        fillNetwork();
        m_searchAgain->start(); // readers come and go
    });
    connect(m_searchAgain, &QTimer::timeout, this, [this] {
        if (isWifi() && m_port->isEnabled())
            m_network->start();
    });
    connect(m_portTimer, &QTimer::timeout, this, [this] {
        if (isWifi() || !m_port->isEnabled())
            return;
        const Ports ports = serialPorts();
        if (ports != m_serialPorts || devicesOf(ports) != m_usbDevices)
            showPorts(ports);
    });
    connect(m_connection, &ReaderConnection::openFailed, this, [this](const QString &text) {
        m_flashNext = false;
        updateControls();
        if (m_firmware->isRunning())
            return; // it tries again until the reader is back
        showStatus(text);
        emit logMessage(text);
    });
    connect(m_connection->network(), &NetworkLink::passwordNeeded, this, &ReaderPanel::askPassword);
    connect(m_port, &QComboBox::currentIndexChanged, this, &ReaderPanel::updateControls);
    // Kept while more readers answer
    connect(m_port, &QComboBox::activated, this, [this] {
        m_lostPort.clear();
        if (isWifi())
            QSettings().setValue(portKey(true), m_port->currentData());
    });
    connect(m_connect, &QPushButton::clicked, this, &ReaderPanel::toggleConnect);
    connect(m_connection, &ReaderConnection::connectionChanged,
            this, &ReaderPanel::onConnectionChanged);
    connect(m_connection, &ReaderConnection::messageReceived, this, &ReaderPanel::onMessage);
    connect(m_connection, &ReaderConnection::readerReady, this, &ReaderPanel::onReaderReady);
    // It had the reader when that restarted
    connect(m_firmware, &FirmwareUpdate::finished, this, [this](bool ok) {
        if (!ok)
            emit finished(false);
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
                m_connection->refreshIdentity();
            });
    // No answer in time: may be sent again
    connect(m_connection, &ReaderConnection::timedOut, this, [this](const QString &id) {
        if (id == u"readerSetting"_s)
            m_sentSetting.clear();
        // Something else is plugged in there now
        if (!m_connection->readerInfo().isValid() && !m_firmware->isRunning()) {
            UsbReader::forget(FirmwareFlasher::usbPort(m_port->currentData().toString()));
            if (m_byItself) {
                m_connection->close(); // free for other programs
                emit logMessage(ReaderConnection::noAnswerText());
            }
        }
    });
    connect(m_connection, &ReaderConnection::busyChanged, this, &ReaderPanel::updateControls);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &ReaderPanel::updateControls);
    // Never between two steps of a running task
    const auto applyPending = [this] {
        QTimer::singleShot(0, this, [this] {
            if (std::exchange(m_settingPending, false))
                applyReaderSetting(true); // waits again while a task runs
            startConfirmed();
        });
    };
    connect(m_connection, &ReaderConnection::busyChanged, this, applyPending);
    connect(m_connection->processes(), &ProcessTracker::changed, this, applyPending);
    connect(m_flash, &QPushButton::clicked, this, &ReaderPanel::flashFirmware);
    connect(m_wifi, &QPushButton::clicked, this, &ReaderPanel::showWifi);
    connect(m_flasher, &FirmwareFlasher::runningChanged, this, &ReaderPanel::updateControls);
    connect(m_firmware, &FirmwareUpdate::runningChanged, this, &ReaderPanel::updateControls);
    connect(m_firmware, &FirmwareUpdate::progress, this, [this](int percent) {
        m_percent = percent;
        showStatus(tr("Flashing: %1 %").arg(percent));
        emit stateChanged();
    });
    connect(m_firmware, &FirmwareUpdate::logMessage, this, &ReaderPanel::logMessage);
    connect(m_firmware, &FirmwareUpdate::status, this, &ReaderPanel::showStatus);
    // Pico: the port name may change
    connect(m_firmware, &FirmwareUpdate::portChanged, this, [this](const QString &port) {
        refreshPorts();
        if (const int idx = m_port->findData(port); idx >= 0) {
            m_port->setCurrentIndex(idx);
            m_lostPort.clear();
        }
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

bool ReaderPanel::hasBus(int bus) const
{
    return !hw::readerPins(selectedMcu(), selectedReader(), bus).isEmpty();
}

int ReaderPanel::selectedBus() const
{
    const hw::Reader *reader = findReader(selectedReader());
    if (!reader || !reader->buses)
        return 0;
    if (reader->buses != (hw::BusSpi | hw::BusI2c))
        return reader->buses;
    // Some boards have pins for one bus only
    const bool spi = hasBus(hw::BusSpi), i2c = hasBus(hw::BusI2c);
    return spi == i2c ? m_bus->currentData().toInt() : spi ? hw::BusSpi : hw::BusI2c;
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
    for (const hw::Vendor &v : hw::vendors())
        m_vendor->addItem(v.name, v.id);
}

// Every chip with its maker
void ReaderPanel::fillSearch()
{
    auto *model = new QStandardItemModel(m_search);
    for (const hw::Mcu &m : hw::mcus()) {
        QString maker;
        for (const hw::Vendor &v : hw::vendors()) {
            if (v.id == m.vendor)
                maker = v.name;
        }
        const QString name = m.boards.isEmpty() ? m.name : u"%1 (%2)"_s.arg(m.name, m.boards);
        const QString text = u"%1 \u00b7 %2"_s.arg(name, maker);
        auto *item = new QStandardItem(text);
        item->setData(m.id, Qt::UserRole);
        model->appendRow(item);
    }
    auto *completer = new WordCompleter(model, m_search);
    m_search->setCompleter(completer);
    connect(completer, qOverload<const QModelIndex &>(&QCompleter::activated), this,
            &ReaderPanel::chooseFound);
    // Enter: the exact name, else the only match
    connect(m_search, &QLineEdit::returnPressed, this, [this, completer] {
        const QString typed = m_search->text();
        if (typed.trimmed().isEmpty() || typed != completer->completionPrefix())
            return;
        const QAbstractItemModel *matches = completer->completionModel();
        int row = completer->completionCount() == 1 ? 0 : -1;
        for (int i = 0; i < completer->completionCount(); ++i) {
            const hw::Mcu *m = hw::findMcu(matches->index(i, 0).data(Qt::UserRole).toString());
            if (m && m->name.compare(typed.trimmed(), Qt::CaseInsensitive) == 0)
                row = i;
        }
        if (row < 0)
            return;
        completer->popup()->hide();
        chooseFound(matches->index(row, 0));
    });
}

void ReaderPanel::chooseFound(const QModelIndex &index)
{
    const hw::Mcu *m = hw::findMcu(index.data(Qt::UserRole).toString());
    if (m && m_mcu->isEnabled())
        m_mcu->setCurrentIndex(m_mcu->findData(m->id));
    // The completer writes its text afterwards
    QTimer::singleShot(0, m_search, &QLineEdit::clear);
}

// Maker of the chosen chip; other chips hidden
void ReaderPanel::syncVendor()
{
    if (const hw::Mcu *mcu = hw::findMcu(selectedMcu())) {
        const QSignalBlocker blocker(m_vendor);
        m_vendor->setCurrentIndex(m_vendor->findData(mcu->vendor));
    }
    const QString vendor = m_vendor->currentData().toString();
    auto *view = qobject_cast<QListView *>(m_mcu->view());
    for (int i = 0; view && i < m_mcu->count(); ++i) {
        const hw::Mcu *m = hw::findMcu(m_mcu->itemData(i).toString());
        view->setRowHidden(i, !m || m->vendor != vendor);
    }
}

void ReaderPanel::fillMcus()
{
    for (const hw::Mcu &m : hw::mcus()) {
        const QString name = m.experimental ? tr("%1 (experimental)").arg(m.name) : m.name;
        m_mcu->addItem(name, m.id);
        if (m.experimental) {
            m_mcu->setItemData(m_mcu->count() - 1, m.name, ui::NameRole);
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
        m_reader->addItem(r.experimental ? tr("%1 (experimental)").arg(r.name) : r.name, r.id);
        if (r.experimental) {
            m_reader->setItemData(m_reader->count() - 1, r.name, ui::NameRole);
            m_reader->setItemData(m_reader->count() - 1,
                                  tr("Experimental: the driver is not tested on hardware yet."),
                                  Qt::ToolTipRole);
        }
    }
    syncReader();
}

QString ReaderPanel::readerKey() const
{
    return u"reader/device/"_s + selectedMcu();
}

QString ReaderPanel::busKey() const
{
    return u"reader/bus/%1/%2"_s.arg(selectedMcu(), selectedReader());
}

// This chip's last reader, else one that works
void ReaderPanel::syncReader()
{
    const QScopedValueRollback syncing(m_syncingReader, true);
    if (const int idx = m_reader->findData(QSettings().value(readerKey())); idx >= 0)
        m_reader->setCurrentIndex(idx);
    for (int i = 0; i < m_reader->count() && !hasBus(hw::BusSpi) && !hasBus(hw::BusI2c); ++i)
        m_reader->setCurrentIndex(i);
}

// Bus and address fields for the chosen reader
void ReaderPanel::syncBus()
{
    const hw::Reader *reader = findReader(selectedReader());
    const bool both = reader && hasBus(hw::BusSpi) && hasBus(hw::BusI2c);
    const QSignalBlocker busBlocker(m_bus);
    const QSignalBlocker addressBlocker(m_i2cAddress);
    if (both) {
        const int saved = QSettings().value(busKey(), reader->preferI2c ? hw::BusI2c : hw::BusSpi).toInt();
        m_bus->setCurrentIndex(qMax(0, m_bus->findData(saved)));
    }
    m_i2cAddress->clear();
    const QList<int> addresses = reader ? reader->i2cAddresses : QList<int>();
    for (int a : addresses) {
        const QString hex = u"0x%1"_s.arg(a, 2, 16, QLatin1Char('0')).toUpper().replace(u"0X"_s, u"0x"_s);
        m_i2cAddress->addItem(hex, a);
    }
    if (reader && !reader->i2cAddresses.isEmpty()) {
        const int saved = QSettings()
                              .value(u"reader/i2caddress/%1"_s.arg(selectedReader()),
                                     reader->i2cAddresses.first())
                              .toInt();
        m_i2cAddress->setCurrentIndex(qMax(0, m_i2cAddress->findData(saved)));
    }
    m_busField->setVisible(both);
    m_addressField->setVisible(selectedBus() == hw::BusI2c && m_i2cAddress->count() > 1);
}

void ReaderPanel::fillConnections()
{
    const hw::Mcu *mcu = hw::findMcu(selectedMcu());
    const QSignalBlocker blocker(m_transport);
    // An open connection keeps its kind
    const QVariant wanted = m_connection->isOpen() ? m_transport->currentData() : QSettings().value(u"reader/connection"_s);
    m_transport->clear();
    m_transport->addItem(tr("USB"), u"usb"_s);
    if (mcu && hw::hasNetwork(mcu->id))
        m_transport->addItem(tr("Wi-Fi"), u"wifi"_s);
    selectItem(m_transport, wanted);
}

QString ReaderPanel::pinSettingsKey(const QString &role) const
{
    return u"reader/pins/%1/%2/%3"_s.arg(selectedMcu(), selectedReader(), role);
}

void ReaderPanel::rebuildPins()
{
    while (QLayoutItem *item = m_pinGrid->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    m_pinCombos.clear();

    const QString mcu = selectedMcu();
    const QList<hw::PinRole> roles = hw::readerPins(mcu, selectedReader(), selectedBus());
    QList<int> fixedPins;
    for (const hw::PinRole &r : roles) {
        if (r.fixed)
            fixedPins << r.defaultGpio;
    }
    for (const hw::PinRole &r : roles) {
        if (r.fixed || hw::hasFixedPins(mcu))
            continue;
        auto *combo = new QComboBox(m_pinFields);
        combo->setObjectName(u"pin_"_s + r.role);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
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
        connect(combo, &QComboBox::currentIndexChanged, this, [this, role] {
            savePin(role, pinGpio(role));
            showWiring();
            applyReaderSetting(true);
        });
        const int place = int(m_pinCombos.size());
        m_pinCombos.insert(r.role, combo);
        combo->setEnabled(m_bus->isEnabled());
        m_pinGrid->addWidget(ui::labelled(r.role, combo, m_pinFields), place / 2, place % 2);
    }
    ui::scrollWithWheel(m_pinFields);
    showWiring();
    updateControls();
}

void ReaderPanel::savePin(const QString &role, int gpio)
{
    QSettings().setValue(pinSettingsKey(role), gpio);
}

void ReaderPanel::showWiring()
{
    const QString mcu = selectedMcu();
    QMap<QString, int> pins;
    QList<WiringView::Wire> wires;
    for (const hw::PinRole &r : hw::readerPins(mcu, selectedReader(), selectedBus())) {
        const int gpio = pinGpio(r.role);
        pins.insert(r.role, gpio);
        if (gpio >= 0)
            wires.append({hw::pinLabel(mcu, gpio), r.role});
    }
    const hw::Mcu *board = hw::findMcu(mcu);
    const hw::Reader *reader = findReader(selectedReader());
    m_wiring->show(board ? board->name : QString(), reader ? reader->name : QString(), wires);
    m_pinNote->setText(pins.isEmpty() ? tr("This reader does not work with this microcontroller yet.")
                                      : hw::wiringNotes(mcu, selectedReader(), selectedBus(), pins).join(u'\n'));
    m_pinNote->setHidden(m_pinNote->text().isEmpty());
}

bool ReaderPanel::isWifi() const
{
    return m_transport->currentData() == u"wifi"_s;
}

// The chosen chip first; others tell when connected
void ReaderPanel::fillNetwork()
{
    if (!isWifi() || m_connection->isOpen())
        return;
    QList<NetworkReader> readers = m_network->found();
    // Only the end of a search removes one
    for (const NetworkReader &old : std::as_const(m_readers)) {
        if (std::none_of(readers.cbegin(), readers.cend(),
                         [&old](const NetworkReader &r) { return r.name == old.name; }))
            readers << old;
    }
    std::sort(readers.begin(), readers.end(),
              [](const NetworkReader &a, const NetworkReader &b) { return a.name < b.name; });
    m_readers = readers;
    Ports ports;
    int matching = 0;
    for (const NetworkReader &reader : std::as_const(readers)) {
        const QStringList boards = hw::mcuCandidates(reader.mcu, 0, 0, reader.board);
        const hw::Mcu *mcu = boards.size() == 1 ? hw::findMcu(boards.first()) : nullptr;
        const QString chip = mcu ? mcu->name : reader.mcu;
        const bool fits = boards.contains(selectedMcu());
        ports.insert(fits ? matching++ : ports.size(),
                     {NetworkReader::portOf(reader.name),
                      chip.isEmpty() ? reader.name : u"%1 - %2"_s.arg(reader.name, chip)});
    }
    // The saved one if found, else the shown
    QString wanted = m_port->currentData().toString();
    if (!NetworkReader::isPort(wanted))
        wanted = m_lostPort;
    const QString saved = QSettings().value(portKey(true)).toString();
    if ((wanted.isEmpty() || m_network->isRunning()) && hasPort(ports, saved))
        wanted = saved;
    fillPorts(ports);
    // Never another reader in its place
    const int idx = wanted.isEmpty() ? qMin(0, m_port->count() - 1) : m_port->findData(wanted);
    m_lostPort = idx < 0 ? wanted : QString();
    m_port->setCurrentIndex(idx);
    m_networkNote->setVisible(m_port->count() == 0);
    m_networkNote->setText(m_network->isRunning() && !m_searched
                               ? tr("Looking for readers in the network ...")
                               : tr("No reader found. Connect it once over USB and enter your network under "
                                    "\"Wi-Fi...\", on a reader with a screen in its settings."));
    updateControls();
}

// The connection goes on with the answer
void ReaderPanel::askPassword(const QString &name, bool wrong)
{
    updateControls();
    showStatus(tr("Not connected"));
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
        showStatus(tr("Connecting ..."));
        updateControls();
    });
    connect(box, &QInputDialog::rejected, this, [this] { m_flashNext = false; });
    box->open();
}

void ReaderPanel::refreshPorts()
{
    m_searchAgain->stop();
    ui::labelOf(m_port)->setText(isWifi() ? tr("Device") : tr("Port"));
    if (isWifi() || NetworkReader::isPort(m_lostPort))
        m_lostPort.clear();
    if (isWifi()) {
        m_readers.clear();
        m_searched = false;
        if (!m_connection->isOpen() && !m_connection->isOpening())
            m_network->start();
        return;
    }
    m_network->stop();
    m_networkNote->hide();
    showPorts(serialPorts());
}

ReaderPanel::Ports ReaderPanel::portEntries(const QList<QPair<FirmwareFlasher::Port, QString>> &described)
{
    Ports known, usb, others;
    for (const auto &[port, description] : described) {
        if (const QString name = UsbReader::known(port).name(); !name.isEmpty())
            known.append({port.name, portText(name, port.name)});
        else
            (port.vid ? usb : others).append({port.name, portText(port.name, description)});
    }
    return known + usb + others;
}

// Rows stay: the list may be open
bool ReaderPanel::renamePorts(const Ports &ports)
{
    if (ports.isEmpty() || ports.size() != m_port->count()
        || std::any_of(ports.cbegin(), ports.cend(), [this](const auto &port) { return m_port->findData(port.first) < 0; }))
        return false;
    m_serialPorts = ports;
    for (const auto &[name, text] : ports) {
        const int row = m_port->findData(name);
        if (m_port->itemText(row) == text)
            continue;
        m_port->setItemText(row, text);
        m_port->setItemData(row, text, Qt::ToolTipRole);
    }
    return true;
}

QHash<QString, QString> ReaderPanel::devicesOf(const Ports &ports)
{
    QHash<QString, QString> out;
    for (const auto &port : ports)
        out.insert(port.first, UsbReader::device(FirmwareFlasher::usbPort(port.first)));
    return out;
}

void ReaderPanel::showPorts(const Ports &ports)
{
    const QHash<QString, QString> before = std::exchange(m_usbDevices, devicesOf(ports));
    // The device decides: names go round
    const auto portOf = [this, &ports](const QString &name, const QString &device) {
        if (hasPort(ports, name) && (device.isEmpty() || m_usbDevices.value(name) == device))
            return name;
        const auto it = std::find_if(ports.cbegin(), ports.cend(), [&](const auto &port) {
            return !device.isEmpty() && m_usbDevices.value(port.first) == device;
        });
        return it == ports.cend() ? QString() : it->first;
    };
    QStringList added;
    for (const auto &port : ports) {
        if (!hasPort(m_serialPorts, port.first))
            added << port.first;
    }
    const bool renamed = renamePorts(ports);
    m_serialPorts = ports;
    const QString chosen = m_port->currentData().toString(), chosenDevice = before.value(chosen);
    QString wanted = chosen;
    if (const QString now = chosenDevice.isEmpty() ? QString() : portOf(chosen, chosenDevice); !now.isEmpty())
        wanted = now;
    else if (const QString other = m_usbDevices.value(chosen); !chosenDevice.isEmpty() && !other.isEmpty()
             && !before.key(other).isEmpty())
        wanted.clear(); // another board has its name now
    // After the network readers it starts afresh
    const bool first = (m_port->count() == 0 && m_lostPort.isEmpty())
                       || NetworkReader::isPort(m_port->itemData(0).toString());
    if (first) {
        const QString name = QSettings().value(portKey(false)).toString(), device = QSettings().value(DeviceKey).toString();
        wanted = portOf(name, device);
        if (wanted.isEmpty()) {
            m_lostPort = name;
            m_lostDevice = device;
            if (UsbReader::mayBe(device, m_usbDevices.value(name)))
                wanted = name;
        }
    } else if (const QString back = m_lostPort.isEmpty() ? QString() : portOf(m_lostPort, m_lostDevice); !back.isEmpty()) {
        wanted = back; // plugged in again: chosen again
        m_lostPort.clear();
    } else if (added.contains(m_lostPort) && UsbReader::mayBe(m_lostDevice, m_usbDevices.value(m_lostPort))) {
        wanted = m_lostPort; // a guess: still looked for
    } else if (!chosen.isEmpty() && !hasPort(ports, wanted)) {
        m_lostPort = chosen;
        m_lostDevice = chosenDevice;
    }
    // A board can come back under another name
    if (!first && !hasPort(ports, wanted) && added.size() == 1)
        wanted = added.first();
    if (!renamed)
        fillPorts(ports);
    // Never another board in its place
    if (const int idx = m_port->findData(wanted); idx >= 0 || !first)
        m_port->setCurrentIndex(idx);
}

// Unchanged entries stay: the list may be open
void ReaderPanel::fillPorts(const Ports &ports)
{
    Ports shown;
    for (int i = 0; i < m_port->count(); ++i)
        shown.append({m_port->itemData(i).toString(), m_port->itemText(i)});
    if (shown == ports)
        return;
    m_port->clear();
    for (const auto &[name, text] : ports) {
        m_port->addItem(text, name);
        m_port->setItemData(m_port->count() - 1, text, Qt::ToolTipRole); // may be cut
    }
}

// The sidebar tells that there is none
void ReaderPanel::showStatus(const QString &text)
{
    m_status->setText(text);
    m_status->setHidden(text == tr("Not connected"));
}

QString ReaderPanel::noPortText() const
{
    if (!isWifi())
        return tr("No serial port selected.");
    return m_port->count() > 0 ? tr("No reader selected.") : tr("No reader found in the network yet.");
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
        showStatus(noPortText());
        return;
    }
    for (const NetworkReader &reader : std::as_const(m_readers)) {
        if (NetworkReader::portOf(reader.name) == port)
            reader.remember(); // the way to it
    }
    m_network->stop();
    m_searchAgain->stop();
    QString error;
    if (!m_connection->open(port, &error)) {
        showStatus(ReaderConnection::openFailedText(port, error));
        return;
    }
    rememberPort();
    if (m_connection->isOpening()) {
        showStatus(tr("Connecting ..."));
        updateControls();
    }
}

// No similar one, no port that stayed silent
void ReaderPanel::connectLast()
{
    const QString port = m_port->currentData().toString(), device = QSettings().value(DeviceKey).toString();
    if (device.isEmpty() || m_usbDevices.value(port) != device
        || UsbReader::known(FirmwareFlasher::usbPort(port)).name().isEmpty())
        return;
    toggleConnect();
    m_byItself = m_connection->isOpen();
}

void ReaderPanel::onConnectionChanged(bool open)
{
    const QString port = m_port->currentData().toString();
    showStatus(open ? tr("Connected to %1").arg(NetworkReader::shownPort(port))
                           : tr("Not connected"));
    m_told.clear();
    if (open) {
        m_lostPort.clear();
    } else {
        m_flashNext = m_byItself = false;
        m_confirmed.reset();
        m_device->hide();
        showOffer({});
        closeUpdateBox();
        m_sentSetting.clear();
        m_settingAnswered = false;
        m_settingPending = false;
    }
    updateControls();
}

void ReaderPanel::updateControls()
{
    const bool flashing = m_flasher->isRunning() || m_firmware->isRunning();
    const bool open = m_connection->isOpen(), opening = m_connection->isOpening();
    const bool idle = !open && !opening && !flashing;
    // Wired once the chip answers
    const QList<ReaderInfo::Frontend> fronts = m_connection->readerInfo().readers();
    const bool answered = open && !fronts.isEmpty() && !fronts.first().chip.isEmpty();
    m_pinsBox->setVisible(!answered && !m_pinCombos.isEmpty());
    // Found by itself: perhaps on other pins
    bool usual = true;
    for (const hw::PinRole &r : hw::readerPins(selectedMcu(), selectedReader(), selectedBus()))
        usual = usual && pinGpio(r.role) == r.defaultGpio;
    m_wiring->parentWidget()->setVisible(!answered || usual || !m_sentSetting.isEmpty());
    m_connect->setText(open ? tr("Disconnect") : opening ? tr("Cancel") : tr("Connect"));
    m_connect->setIcon(ui::icon(isWifi() ? ui::Icon::Wifi : ui::Icon::Usb));
    m_connect->setProperty("primary", !open && !opening); // the next step
    m_connect->update();
    m_search->setEnabled(idle);
    m_vendor->setEnabled(idle);
    m_mcu->setEnabled(idle);
    for (QWidget *w : {static_cast<QWidget *>(m_transport), static_cast<QWidget *>(m_port),
                       static_cast<QWidget *>(m_reader)})
        w->setEnabled(idle);
    // Stopped while connected
    if (idle && isWifi() && !m_network->isRunning() && !m_searchAgain->isActive())
        m_searchAgain->start();
    const bool noPort = !open && !opening && m_port->currentData().toString().isEmpty();
    m_connect->setEnabled(!flashing && !noPort);
    m_connect->setToolTip(noPort ? noPortText() : QString());
    if (flashing != std::exchange(m_flashing, flashing)) {
        m_percent = -1;
        m_later.clear(); // still too old: asked again
        emit flashingChanged(flashing);
    }
    const bool free = !flashing && !opening && !m_connection->isTaskRunning();
    const QString busy = m_connection->isTaskRunning() ? m_connection->busyMessage() : QString();
    m_flash->setEnabled(free && FirmwareFlasher::canFlash(selectedMcu()));
    m_flash->setToolTip(busy);
    m_wifi->setVisible(ReaderWifi::isSupported(m_connection->readerInfo()));
    m_wifi->setEnabled(free);
    m_wifi->setToolTip(busy.isEmpty()
                           ? tr("Network of the reader, its access password and new firmware from the web.")
                           : busy);
    // A change here reaches the reader at once
    const bool wiring = free && !answered;
    m_bus->setEnabled(wiring);
    m_i2cAddress->setEnabled(wiring && m_i2cAddress->count() > 1); // else fixed
    for (QComboBox *combo : std::as_const(m_pinCombos))
        combo->setEnabled(wiring);
    emit stateChanged();
}

ReaderPanel::State ReaderPanel::state(QString *title, QString *detail) const
{
    const hw::Mcu *board = hw::findMcu(selectedMcu());
    const hw::Reader *reader = findReader(selectedReader());
    const QString hardware = board && reader ? u"%1 · %2"_s.arg(board->name, reader->name) : QString();
    *detail = hardware;
    if (m_flashing) {
        *title = m_percent < 0 ? tr("Flashing ...") : tr("Flashing: %1 %").arg(m_percent);
        return State::Busy;
    }
    if (m_connection->isOpen()) {
        const ReaderInfo info = m_connection->readerInfo();
        if (info.isSupported() && info.hasChip()) {
            *title = tr("Reader ready");
            return State::Ready;
        }
        if (!info.isValid() && (m_connection->isGreetingDue() || m_connection->isBusy())) {
            *title = tr("Connecting ...");
            return State::Busy;
        }
        *title = tr("Connected");
        *detail = !info.isValid()     ? tr("No answer from the reader")
                  : info.isSupported() ? tr("No RFID reader found")
                                       : tr("Firmware too old");
        return State::Off;
    }
    if (m_connection->isOpening()) {
        *title = tr("Connecting ...");
        return State::Busy;
    }
    *title = tr("Not connected");
    *detail = tr("Set up reader");
    return State::Off;
}

void ReaderPanel::cancelFlashing()
{
    m_firmware->cancel();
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
            //: %1 = file pattern, e.g. *.bin
            request.firmware.path = QFileDialog::getOpenFileName(
                this, tr("Choose firmware file"), QFileInfo(dir).isDir() ? dir : QString(),
                tr("Firmware (%1)").arg(FirmwareFlasher::filePatterns(request.mcu)));
            if (request.firmware.path.isEmpty())
                return;
        }
        const Question question = FirmwareUpdate::flashQuestion(request);
        QMessageBox box(QMessageBox::Question, question.title, ui::breakable(question.text), QMessageBox::Cancel, this);
        QPushButton *flash = box.addButton(question.acceptText, QMessageBox::AcceptRole);
        QPushButton *choose = box.addButton(tr("Other file..."), QMessageBox::ActionRole);
        box.setDefaultButton(flash);
        box.exec();
        other = box.clickedButton() == choose;
        if (other) {
            request.firmware = {};
            continue;
        }
        if (box.clickedButton() != flash) {
            return;
        }
        if (request.mcu == selectedMcu())
            break;
    }
    m_confirmed = request;
    startConfirmed();
}

// Waits until the reader is checked
void ReaderPanel::startConfirmed()
{
    if (m_confirmed && !m_connection->isTaskRunning())
        m_firmware->start(*std::exchange(m_confirmed, {}));
}

bool ReaderPanel::askForOwnFile(const FirmwareUpdate::Request &request)
{
    const QString text = FirmwareUpdate::noFirmware(request.mcu, request.mcuName);
    QMessageBox box(QMessageBox::Warning, tr("No firmware"),
                    text,
                    QMessageBox::Cancel, this);
    QPushButton *choose = box.addButton(tr("Choose file..."), QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == choose;
}

// Choice on this page, shipped firmware, confirmed
FirmwareUpdate::Request ReaderPanel::flashRequest() const
{
    const QString mcu = selectedMcu();
    return {mcu, m_mcu->currentText(),
            FirmwareFlasher::usablePort(mcu, m_port->currentData().toString()),
            FirmwareFlasher::bundledFirmware(mcu), true};
}

// After the flash check: chip and update
void ReaderPanel::onReaderReady(const QJsonObject &message)
{
    if (m_firmware->isRunning())
        return; // the update has the reader
    selectReportedMcu();
    selectReportedReader();
    rememberReader();
    // Restarted: setting forgotten; unanswered: perhaps its cause
    const bool again = m_settingAnswered
                       && message.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_READY);
    if (again)
        m_sentSetting.clear();
    applyReaderSetting(again);
    checkForUpdate();
    updateControls();
    if (std::exchange(m_flashNext, false) && !m_updateBox)
        QTimer::singleShot(0, this, &ReaderPanel::flashFirmware); // not from inside a reader signal
}

// The page follows the reported bus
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
        if (idx >= 0)
            m_reader->setCurrentIndex(idx);
    }
    if (selectedBus() != bus && m_bus->findData(bus) >= 0)
        m_bus->setCurrentIndex(m_bus->findData(bus));
    m_syncingReader = false;
}

void ReaderPanel::rememberPort()
{
    const QString port = m_port->currentData().toString();
    if (port.isEmpty())
        return;
    QSettings().setValue(portKey(isWifi()), port);
    if (!isWifi())
        QSettings().setValue(DeviceKey, UsbReader::device(FirmwareFlasher::usbPort(port)));
}

void ReaderPanel::rememberReader()
{
    rememberPort(); // another firmware, another device
    const ReaderInfo info = m_connection->readerInfo();
    const QString port = m_port->currentData().toString();
    const FirmwareFlasher::Port usb = FirmwareFlasher::usbPort(port);
    const QStringList boards = FirmwareUpdate::boards(info, port);
    if (usb.vid == 0 || boards.size() != 1)
        return;
    const UsbReader reader{boards.first(), info.hasChip() ? info.readers().first().chip : QString()};
    reader.remember(usb);
    Ports ports = m_serialPorts;
    for (auto &[name, text] : ports) {
        if (name == port)
            text = portText(reader.name(), port);
    }
    renamePorts(ports);
}

// cfgset: no chip found, or the choice changed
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
    const QJsonObject command = hw::settingCommand(value);
    if (!m_connection->startAction(u"readerSetting"_s, tr("Reader setting"), command))
        m_sentSetting.clear();
}

// The page follows the reported chip
void ReaderPanel::selectReportedMcu()
{
    const QStringList ids = FirmwareUpdate::boards(m_connection->readerInfo(), m_port->currentData().toString());
    // Same chip and USB ID: keep the choice
    const QString id = ids.size() == 1 ? ids.first() : QString();
    const int idx = m_mcu->findData(id);
    if (id.isEmpty() || idx < 0 || id == selectedMcu())
        return;
    m_mcu->setCurrentIndex(idx);
}

// Offers shipped firmware newer than the reader's
void ReaderPanel::checkForUpdate()
{
    const ReaderInfo info = m_connection->readerInfo();
    const FirmwareUpdate::Offer offer = FirmwareUpdate::check(
        info, FirmwareUpdate::boards(info, m_port->currentData().toString()), selectedMcu());
    showOffer(offer);
    // It reports again after every setting
    const QStringList told{info.mcu(), info.board(), QString::number(info.firmware()),
                           QString::number(info.protocol()), offer.board, QString::number(offer.shipped.fw),
                           QString::number(offer.required), QString::number(offer.missing)};
    if (told == m_told)
        return;
    m_told = told;
    closeUpdateBox();
    if (const auto [code, text] = FirmwareUpdate::boardRefusal(info, {}); !code.isEmpty())
        emit logMessage(text);
    if (info.protocol() < SP_PROTOCOL_VERSION && !offer.required)
        emit logMessage(tr("The reader firmware is older than this program. Flash the current firmware."));
    if (offer.missing)
        emit logMessage(FirmwareUpdate::noFirmware(offer.board, m_mcu->itemText(m_mcu->findData(offer.board))));
    if (offer.required && !m_later.contains(told))
        askForUpdate(offer);
}

void ReaderPanel::showOffer(const FirmwareUpdate::Offer &offer)
{
    //: %1 = version of the reader, %2 = newer version
    m_flash->setText(offer.newer ? tr("Update firmware: v%1 → v%2")
                                       .arg(m_connection->readerInfo().firmware())
                                       .arg(offer.shipped.fw)
                                 : tr("Flash firmware"));
    m_flash->setDefault(offer.newer); // stands out
}

// Window-modal, so reader messages keep flowing
void ReaderPanel::askForUpdate(const FirmwareUpdate::Offer &offer)
{
    if (m_updateBox)
        return;
    QString text = FirmwareUpdate::requiredText(m_connection->readerInfo(), offer,
                                                m_mcu->itemText(m_mcu->findData(offer.board)));
    if (const QString note = FirmwareUpdate::driveNote(offer.board); !note.isEmpty())
        text += u"\n\n"_s + note;
    if (offer.unsure)
        text += u"\n\n"_s
                + tr("Check the board first: other boards report the same chip. The firmware of "
                     "another board can leave outputs such as a heater switched on. If yours is "
                     "a different one, choose \"Later\", disconnect and pick it on the reader page.");
    auto *box = new QMessageBox(QMessageBox::Warning, tr("Firmware update needed"), text,
                                QMessageBox::NoButton, this);
    box->setObjectName(u"updateNeededBox"_s);
    box->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton *now = box->addButton(tr("Update now"), QMessageBox::AcceptRole);
    QPushButton *later = box->addButton(tr("Later"), QMessageBox::RejectRole);
    // Enter typed into a form must not flash
    box->setDefaultButton(offer.unsure || m_byItself ? later : now);
    connect(box, &QDialog::finished, this, [this, box, now, told = m_told] {
        if (m_updateBox != box)
            return; // closed by the panel
        m_updateBox.clear();
        if (box->clickedButton() == now) {
            m_confirmed = flashRequest();
            startConfirmed();
        } else {
            m_later.append(told);
        }
    });
    m_updateBox = box;
    box->open();
}

void ReaderPanel::showWifi()
{
    auto *dialog = new WifiDialog(m_connection, m_firmware, flashRequest(), this);
    dialog->setObjectName(u"wifiDialog"_s);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

void ReaderPanel::closeUpdateBox()
{
    // Cleared first: not answered
    if (QMessageBox *box = std::exchange(m_updateBox, nullptr))
        box->close();
}

void ReaderPanel::onMessage(const QJsonObject &message)
{
    if (!message.contains(proto::str(SP_KEY_DEVICE)))
        return;
    m_device->setText(tr("Firmware: v%1").arg(message.value(proto::str(SP_KEY_FW)).toVariant().toString()));
    m_device->show();
}

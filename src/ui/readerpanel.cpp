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
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QInputDialog>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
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

constexpr int SearchAgainMs = 10000;
constexpr int PortsMs = 2000;
constexpr int UsualChars = 32; // of a list entry

ReaderPanel::Ports serialPorts()
{
    ReaderPanel::Ports ports;
    for (const QSerialPortInfo &info : ReaderConnection::usablePorts()) {
        ports.append({info.portName(), info.description().isEmpty()
                                           ? info.portName()
                                           : u"%1 - %2"_s.arg(info.portName(), info.description())});
    }
    return ports;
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

// As high as its content; scrolls if needed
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
        const int most = height < 0 ? widget()->sizeHint().height() : height; // -1: no text wraps
        return {least, widget() ? qMax(most, widget()->minimumSizeHint().height()) : most};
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
    m_search->setClearButtonEnabled(true);
    m_vendor = ui::cutCombo(readerBox);
    m_vendor->setObjectName(u"vendorCombo"_s);
    m_mcu = ui::cutCombo(readerBox);
    m_mcu->setObjectName(u"mcuCombo"_s);
    m_transport = ui::cutCombo(readerBox);
    m_transport->setObjectName(u"transportCombo"_s);
    m_port = ui::cutCombo(readerBox);
    m_port->setObjectName(u"portCombo"_s);
    m_reader = ui::cutCombo(readerBox);
    m_reader->setObjectName(u"readerCombo"_s);
    // Their width comes from fitWidth()
    for (QComboBox *combo : {m_vendor, m_mcu, m_transport, m_port, m_reader}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(12);
    }
    form->addRow(tr("Search:"), m_search);
    form->addRow(tr("Manufacturer:"), m_vendor);
    form->addRow(tr("Microcontroller:"), m_mcu);
    form->addRow(tr("Connection:"), m_transport);
    m_portLabel = new QLabel(tr("Port:"), readerBox);
    form->addRow(m_portLabel, m_port);
    m_networkNote = new QLabel(readerBox);
    m_networkNote->setObjectName(u"networkNote"_s);
    m_networkNote->setWordWrap(true);
    m_networkNote->hide();
    form->addRow(m_networkNote);
    m_network = new ReaderSearch(this);
    m_searchAgain = new QTimer(this);
    m_searchAgain->setObjectName(u"searchAgain"_s);
    m_searchAgain->setSingleShot(true);
    m_searchAgain->setInterval(SearchAgainMs);
    m_portTimer = new QTimer(this);
    m_portTimer->start(PortsMs);
    form->addRow(tr("RFID reader:"), m_reader);
    for (QWidget *field : std::initializer_list<QWidget *>{m_search, m_vendor, m_mcu, m_transport, m_port, m_reader})
        m_labelWidth = qMax(m_labelWidth, form->labelForField(field)->sizeHint().width());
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
    m_firmware = new FirmwareUpdate(m_connection, nullptr, this);
    m_flasher = m_firmware->flasher();
    m_cancelFlash = new QPushButton(tr("Cancel flashing"), this);
    m_cancelFlash->setObjectName(u"cancelFlashButton"_s);
    m_connect = new QPushButton(tr("Connect"), this);
    m_connect->setObjectName(u"connectButton"_s);
    m_status = new QLabel(tr("Not connected"), this);
    m_status->setObjectName(u"statusLabel"_s);
    m_status->setWordWrap(true);
    // Names from outside never widen the sidebar
    QSizePolicy narrow = m_status->sizePolicy();
    narrow.setHorizontalPolicy(QSizePolicy::Ignored);
    m_status->setSizePolicy(narrow);
    m_device = new QLabel(this);
    m_device->setObjectName(u"deviceLabel"_s);
    m_device->setWordWrap(true);
    m_device->hide();
    root->addWidget(m_flash);
    root->addWidget(m_cancelFlash);
    root->addWidget(m_connect);
    root->addWidget(m_status);
    root->addWidget(m_device);
    m_wifi = new QPushButton(tr("Wi-Fi..."), this);
    m_wifi->setObjectName(u"wifiButton"_s);
    root->addWidget(m_wifi);
    root->addStretch(1);

    fillVendors();
    fillSearch();
    fillMcus();
    fillReaders();
    fillConnections();
    fitWidth();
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
        updateControls();
        syncBus(); // toolhead boards may lack SPI
        rebuildPins();
    });
    // Another maker: its first chip with firmware
    connect(m_vendor, &QComboBox::currentIndexChanged, this, [this] {
        const QString vendor = m_vendor->currentData().toString();
        const hw::Mcu *current = hw::findMcu(selectedMcu());
        for (int i = 0; i < m_mcu->count() && (!current || current->vendor != vendor); ++i) {
            const hw::Mcu *m = hw::findMcu(m_mcu->itemData(i).toString());
            if (m && m->vendor == vendor) {
                m_mcu->setCurrentIndex(i);
                break;
            }
        }
        syncVendor();
    });
    connect(m_reader, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(u"reader/device"_s, selectedReader());
        updateControls();
        syncBus();
        rebuildPins();
        if (!m_syncingReader)
            applyReaderSetting(true);
    });
    connect(m_bus, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(u"reader/bus/%1"_s.arg(selectedReader()), m_bus->currentData());
        m_pinsLayout->setRowVisible(m_i2cAddress, selectedBus() == hw::BusI2c && m_i2cAddress->count() > 1);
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
        if (const Ports ports = serialPorts(); ports != m_serialPorts)
            showPorts(ports);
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
    connect(m_wifi, &QPushButton::clicked, this, &ReaderPanel::showWifi);
    connect(m_flasher, &FirmwareFlasher::runningChanged, this, &ReaderPanel::updateControls);
    connect(m_firmware, &FirmwareUpdate::runningChanged, this, &ReaderPanel::updateControls);
    connect(m_firmware, &FirmwareUpdate::progress, this, [this](int percent) {
        m_status->setText(tr("Flashing: %1 %").arg(percent));
    });
    connect(m_firmware, &FirmwareUpdate::logMessage, this, &ReaderPanel::logMessage);
    connect(m_firmware, &FirmwareUpdate::status, m_status, &QLabel::setText);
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
    for (const hw::Vendor &v : hw::vendors())
        m_vendor->addItem(v.boards.isEmpty() ? v.name : u"%1 (%2)"_s.arg(v.name, v.boards), v.id);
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
        const QString text = u"%1 \u00b7 %2"_s.arg(m.name, maker);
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
        m_i2cAddress->addItem(hex, a);
    }
    if (reader && !reader->i2cAddresses.isEmpty()) {
        const int saved = QSettings()
                              .value(u"reader/i2caddress/%1"_s.arg(selectedReader()),
                                     reader->i2cAddresses.first())
                              .toInt();
        m_i2cAddress->setCurrentIndex(qMax(0, m_i2cAddress->findData(saved)));
    }
    m_pinsLayout->setRowVisible(m_bus, both);
    m_pinsLayout->setRowVisible(m_i2cAddress, selectedBus() == hw::BusI2c && m_i2cAddress->count() > 1);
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
    while (m_pinsLayout->rowCount() > BusRows)
        m_pinsLayout->removeRow(BusRows);
    m_pinCombos.clear();

    const QString mcu = selectedMcu();
    const QList<hw::PinRole> roles = hw::readerPins(mcu, selectedReader(), selectedBus());
    if (roles.isEmpty()) {
        auto *info = new QLabel(tr("This reader does not work with this microcontroller yet."), m_pinsBox);
        info->setWordWrap(true);
        m_pinsLayout->addRow(info);
        m_pinNote->clear();
        return;
    }

    QList<int> fixedPins;
    for (const hw::PinRole &r : roles) {
        if (r.fixed)
            fixedPins << r.defaultGpio;
    }
    for (const hw::PinRole &r : roles) {
        if (r.fixed || hw::hasFixedPins(mcu)) {
            m_pinsLayout->addRow(r.role + u':', new QLabel(hw::pinLabel(mcu, r.defaultGpio), m_pinsBox));
            continue;
        }
        auto *combo = new QComboBox(m_pinsBox);
        combo->setObjectName(u"pin_"_s + r.role);
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumWidth(m_pinWidth);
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
    // Fields as wide as those above
    for (int row = 0; row < m_pinsLayout->rowCount(); ++row)
        m_pinsLayout->itemAt(row, QFormLayout::LabelRole)->widget()->setMinimumWidth(m_labelWidth);
    updatePinNote();
}

// Usual entries in full; longer ones are cut
void ReaderPanel::fitWidth()
{
    QStringList entries, pins{tr("not used")};
    for (const QComboBox *combo : {m_vendor, m_mcu, m_transport, m_reader}) {
        for (int i = 0; i < combo->count(); ++i)
            entries << combo->itemText(i);
    }
    for (const hw::Mcu &m : hw::mcus()) {
        for (const hw::BoardPin &p : hw::boardPins(m.id))
            pins << hw::pinLabel(m.id, p.gpio);
    }
    // The scroll bar's room widens the fields
    const int most = ui::entryWidth(m_mcu, {QString(UsualChars, u'n')}) - style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    const int width = qMin(ui::entryWidth(m_mcu, entries), most);
    for (QComboBox *combo : {m_vendor, m_mcu, m_transport, m_port, m_reader})
        combo->setMinimumWidth(width);
    m_pinWidth = ui::entryWidth(m_bus, pins);
    for (QComboBox *combo : {m_bus, m_i2cAddress})
        combo->setMinimumWidth(m_pinWidth);
}

bool ReaderPanel::event(QEvent *event)
{
    // The same for every choice
    if (event->type() == QEvent::LayoutRequest)
        setFixedWidth(qMax(330, minimumSizeHint().width()));
    return QWidget::event(event);
}

void ReaderPanel::savePin(const QString &role, int gpio)
{
    QSettings().setValue(pinSettingsKey(role), gpio);
}

void ReaderPanel::updatePinNote()
{
    QMap<QString, int> pins;
    for (const hw::PinRole &r : hw::readerPins(selectedMcu(), selectedReader(), selectedBus()))
        pins.insert(r.role, pinGpio(r.role));
    m_pinNote->setText(hw::wiringNotes(selectedMcu(), selectedReader(), selectedBus(), pins).join(u'\n'));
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

void ReaderPanel::showPorts(const Ports &ports)
{
    QStringList added;
    for (const auto &port : ports) {
        if (!hasPort(m_serialPorts, port.first))
            added << port.first;
    }
    m_serialPorts = ports;
    QString wanted = m_port->currentData().toString();
    // After the network readers it starts afresh
    const bool first = (m_port->count() == 0 && m_lostPort.isEmpty())
                       || NetworkReader::isPort(m_port->itemData(0).toString());
    if (first)
        wanted = QSettings().value(portKey(false)).toString();
    // Plugged in again: chosen again
    if (hasPort(ports, m_lostPort))
        wanted = std::exchange(m_lostPort, {});
    else if (!wanted.isEmpty() && !hasPort(ports, wanted))
        m_lostPort = wanted;
    // A board can come back under another name
    if (!first && !hasPort(ports, wanted) && added.size() == 1)
        wanted = added.first();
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
        m_status->setText(noPortText());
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
        m_status->setText(ReaderConnection::openFailedText(port, error));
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
    m_told.clear();
    if (open) {
        m_lostPort.clear();
    } else {
        m_flashNext = false;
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
    m_pinsBox->setVisible(!open || fronts.isEmpty() || fronts.first().chip.isEmpty());
    m_connect->setText(open ? tr("Disconnect") : opening ? tr("Cancel") : tr("Connect"));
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
    m_cancelFlash->setVisible(flashing);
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
    m_firmware->start(request);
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

// Sidebar choice, shipped firmware, confirmed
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
        if (idx >= 0)
            m_reader->setCurrentIndex(idx);
    }
    if (selectedBus() != bus && m_bus->findData(bus) >= 0)
        m_bus->setCurrentIndex(m_bus->findData(bus));
    m_syncingReader = false;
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

// The sidebar follows the reported chip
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
    if (offer.required)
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
            m_firmware->start(flashRequest()); // the box has asked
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
    if (m_updateBox)
        m_updateBox->close();
    m_updateBox.clear(); // deleted later, may still exist
}

void ReaderPanel::onMessage(const QJsonObject &message)
{
    if (!message.contains(proto::str(SP_KEY_DEVICE)))
        return;
    m_device->setText(tr("Firmware: v%1").arg(message.value(proto::str(SP_KEY_FW)).toVariant().toString()));
    m_device->show();
}

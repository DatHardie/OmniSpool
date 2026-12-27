#include "wifidialog.h"

#include "core/networklink.h"
#include "core/networkreader.h"
#include "core/processtracker.h"
#include "core/readerconnection.h"

#include <QDialogButtonBox>
#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

WifiDialog::WifiDialog(ReaderConnection *connection, FirmwareUpdate *update, const FirmwareUpdate::Request &request,
                       QWidget *parent)
    : QDialog(parent)
    , m_connection(connection)
    , m_update(update)
    , m_wifi(new ReaderWifi(connection, this))
    , m_request(request)
{
    setWindowTitle(tr("Wi-Fi of the reader"));
    setMinimumWidth(480);
    auto *root = new QVBoxLayout(this);
    const auto label = [](QWidget *owner, const QString &name, const QString &text = {}) {
        auto *l = new QLabel(text, owner);
        l->setObjectName(name);
        l->setTextFormat(Qt::PlainText); // names come from outside
        l->setWordWrap(true);
        return l;
    };

    auto *networkBox = new QGroupBox(tr("Network"), this);
    auto *network = new QVBoxLayout(networkBox);
    m_network = label(networkBox, u"wifiNetwork"_s);
    network->addWidget(m_network);
    m_noEntry = label(networkBox, u"wifiNoEntry"_s);
    network->addWidget(m_noEntry);
    m_entry = new QWidget(networkBox);
    network->addWidget(m_entry);
    auto *entry = new QVBoxLayout(m_entry);
    entry->setContentsMargins(0, 0, 0, 0);
    auto *form = new QFormLayout;
    m_ssid = new QLineEdit(networkBox);
    m_ssid->setObjectName(u"wifiSsid"_s);
    m_password = new QLineEdit(networkBox);
    m_password->setObjectName(u"wifiPassword"_s);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setPlaceholderText(tr("empty for an open network"));
    form->addRow(tr("Name:"), m_ssid);
    form->addRow(tr("Password:"), m_password);
    entry->addLayout(form);
    entry->addWidget(label(networkBox, u"wifiNote"_s,
                             tr("The reader stores the password unencrypted: anyone who has the board can read "
                                "it.")));
    auto *networkButtons = new QHBoxLayout;
    m_join = new QPushButton(tr("Connect and save"), networkBox);
    m_join->setObjectName(u"wifiJoin"_s);
    m_forget = new QPushButton(tr("Forget network"), networkBox);
    m_forget->setObjectName(u"wifiForget"_s);
    networkButtons->addWidget(m_join);
    networkButtons->addWidget(m_forget);
    networkButtons->addStretch(1);
    entry->addLayout(networkButtons);
    root->addWidget(networkBox);

    m_accessBox = new QGroupBox(tr("Access password (optional)"), this);
    auto *access = new QVBoxLayout(m_accessBox);
    m_access = label(m_accessBox, u"wifiAccess"_s);
    access->addWidget(m_access);
    auto *accessRow = new QHBoxLayout;
    m_newAccess = new QLineEdit(m_accessBox);
    m_newAccess->setObjectName(u"wifiAccessPassword"_s);
    m_newAccess->setEchoMode(QLineEdit::Password);
    m_newAccess->setPlaceholderText(tr("new password"));
    m_protect = new QPushButton(tr("Set password"), m_accessBox);
    m_protect->setObjectName(u"wifiProtect"_s);
    m_unprotect = new QPushButton(tr("Remove password"), m_accessBox);
    m_unprotect->setObjectName(u"wifiUnprotect"_s);
    accessRow->addWidget(m_newAccess, 1);
    accessRow->addWidget(m_protect);
    accessRow->addWidget(m_unprotect);
    access->addLayout(accessRow);
    root->addWidget(m_accessBox);

    auto *firmwareBox = m_firmwareBox = new QGroupBox(tr("Firmware"), this);
    auto *firmware = new QVBoxLayout(firmwareBox);
    m_firmware = label(firmwareBox, u"wifiFirmware"_s);
    firmware->addWidget(m_firmware);
    auto *firmwareButtons = new QHBoxLayout;
    m_look = new QPushButton(tr("Check for new firmware"), firmwareBox);
    m_look->setObjectName(u"wifiLook"_s);
    m_install = new QPushButton(tr("Install"), firmwareBox);
    m_install->setObjectName(u"wifiInstall"_s);
    firmwareButtons->addWidget(m_look);
    firmwareButtons->addWidget(m_install);
    firmwareButtons->addStretch(1);
    firmware->addLayout(firmwareButtons);
    root->addWidget(firmwareBox);

    m_status = label(this, u"wifiStatus"_s);
    root->addWidget(m_status);
    auto *buttons = new QDialogButtonBox(this);
    m_cancel = buttons->addButton(tr("Cancel"), QDialogButtonBox::ActionRole);
    m_cancel->setObjectName(u"wifiCancel"_s);
    buttons->addButton(QDialogButtonBox::Close);
    root->addWidget(buttons);
    // Enter belongs to the field in focus
    for (QPushButton *b : findChildren<QPushButton *>())
        b->setAutoDefault(false);

    connect(buttons, &QDialogButtonBox::rejected, this, &WifiDialog::reject);
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        m_wifi->cancel();
        if (m_update->isRunning())
            m_update->cancel();
    });
    connect(m_ssid, &QLineEdit::textChanged, this, &WifiDialog::updateControls);
    connect(m_password, &QLineEdit::textChanged, this, &WifiDialog::updateControls);
    connect(m_ssid, &QLineEdit::returnPressed, m_join, &QPushButton::click);
    connect(m_password, &QLineEdit::returnPressed, m_join, &QPushButton::click);
    connect(m_join, &QPushButton::clicked, this, [this] {
        if (m_wifi->join(m_ssid->text(), m_password->text()))
            say(tr("The reader joins %1 ...").arg(m_ssid->text()));
        updateControls();
    });
    connect(m_forget, &QPushButton::clicked, this, [this] {
        m_wifi->forget();
        updateControls();
    });
    connect(m_newAccess, &QLineEdit::textChanged, this, &WifiDialog::updateControls);
    connect(m_newAccess, &QLineEdit::returnPressed, m_protect, &QPushButton::click);
    connect(m_protect, &QPushButton::clicked, this, [this] {
        if (m_wifi->protect(m_newAccess->text()))
            say(tr("Setting the access password ..."));
        updateControls();
    });
    connect(m_unprotect, &QPushButton::clicked, this, [this] {
        m_wifi->unprotect();
        updateControls();
    });
    connect(m_look, &QPushButton::clicked, this, [this] {
        m_offered.reset();
        if (m_wifi->lookForFirmware())
            say(tr("The reader asks for the latest release ..."));
        updateControls();
    });
    connect(m_install, &QPushButton::clicked, this, &WifiDialog::install);
    connect(m_wifi, &ReaderWifi::network, this, [this](const ReaderWifi::Network &network) {
        showNetwork(network);
        say({});
        if (!network.address.isEmpty())
            m_password->clear();
        m_newAccess->clear();
        updateControls();
    });
    connect(m_wifi, &ReaderWifi::firmwareFound, this, [this](int version) {
        const int running = m_connection->readerInfo().firmware();
        if (version <= 0 || version > running)
            m_offered = version;
        say(version <= 0  ? tr("The latest release tells no version.")
            : m_offered ? tr("Firmware v%1 is available.").arg(version)
                        : tr("The reader runs v%1, the latest release has v%2: no update needed.")
                              .arg(running)
                              .arg(version));
        updateControls();
    });
    connect(m_wifi, &ReaderWifi::failed, this, [this](const QString &, const QString &text) {
        say(text);
        updateControls();
    });
    connect(m_update, &FirmwareUpdate::progress, this, [this](int percent) {
        say(tr("The reader loads the firmware: %1 %").arg(percent));
    });
    connect(m_update, &FirmwareUpdate::logMessage, this, &WifiDialog::say);
    connect(m_update, &FirmwareUpdate::finished, this, [this](bool ok) {
        if (ok)
            m_offered.reset();
        updateControls();
    });
    connect(m_update, &FirmwareUpdate::runningChanged, this, &WifiDialog::updateControls);
    connect(m_connection, &ReaderConnection::busyChanged, this, &WifiDialog::updateControls);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &WifiDialog::updateControls);
    connect(m_connection, &ReaderConnection::readerReady, this, &WifiDialog::updateControls);
    connect(m_connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        if (!open && !m_update->isRunning())
            QDialog::reject();
    });
    showNetwork({});
    updateControls();
}

bool WifiDialog::isRunning() const
{
    return m_wifi->isRunning() || m_update->isRunning();
}

void WifiDialog::reject()
{
    if (isRunning()) {
        m_cancel->click();
        return;
    }
    QDialog::reject();
}

// The window alone ignores how texts wrap
bool WifiDialog::event(QEvent *event)
{
    const bool done = QDialog::event(event);
    if (event->type() == QEvent::LayoutRequest || event->type() == QEvent::Resize)
        setMinimumHeight(layout()->totalHeightForWidth(width()));
    return done;
}

void WifiDialog::say(const QString &text)
{
    m_status->setText(text);
}

void WifiDialog::showNetwork(const ReaderWifi::Network &network)
{
    m_now = network;
    const QString &ssid = network.ssid;
    m_network->setText(ssid.isEmpty() ? tr("The reader has no network yet.")
                       : network.address.isEmpty()
                           ? tr("Saved network: %1. The reader is not connected to it now.").arg(ssid)
                           //: %1 = network, %2 = name of the reader, %3 = its address
                           : tr("Connected to %1 as %2 (%3).").arg(ssid, network.name, network.address)
                                 + (NetworkReader::isPort(m_request.port)
                                        ? QString()
                                        : u' ' + tr("Choose the connection \"Wi-Fi\" to use the reader without a cable.")));
    if (m_ssid->text().isEmpty())
        m_ssid->setText(ssid);
    m_access->setText(network.isProtected
                          ? tr("A password is set.")
                          : tr("Everyone in your network can use this reader and change its firmware. A "
                               "password prevents that, but does not encrypt the data."));
}

void WifiDialog::updateControls()
{
    const bool free = !isRunning() && m_connection->isOpen() && !m_connection->isTaskRunning();
    if (free && !m_asked) {
        m_asked = true; // not from inside a reader signal
        QTimer::singleShot(0, this, [this] {
            m_asked = m_wifi->askNetwork();
        });
    }
    m_ssid->setEnabled(!isRunning());
    m_password->setEnabled(!isRunning());
    const QString error = ReaderWifi::entryError(m_ssid->text(), m_password->text());
    m_join->setEnabled(free && error.isEmpty());
    m_join->setToolTip(error);
    const QString noNetwork = m_now.ssid.isEmpty() ? tr("The reader has no network yet.") : QString();
    m_forget->setEnabled(free && noNetwork.isEmpty());
    m_forget->setToolTip(noNetwork);
    const ReaderInfo info = m_connection->readerInfo();
    if (info.isValid()) { // else it restarts
        m_entry->setVisible(ReaderWifi::canJoin(info));
        m_noEntry->setVisible(!ReaderWifi::canJoin(info));
        m_noEntry->setText(ReaderWifi::joinRefusal(info, m_request.port));
        m_accessBox->setVisible(ReaderWifi::canProtect(info));
        m_firmwareBox->setVisible(ReaderWifi::canLoadFirmware(info));
    }
    const QString accessError = NetworkLink::passwordError(m_newAccess->text());
    m_newAccess->setEnabled(!isRunning());
    m_protect->setEnabled(free && accessError.isEmpty());
    m_protect->setToolTip(accessError);
    m_unprotect->setEnabled(free && m_now.isProtected);
    m_unprotect->setToolTip(m_now.isProtected ? QString() : tr("No password is set."));
    m_look->setEnabled(free && noNetwork.isEmpty());
    m_look->setToolTip(noNetwork);
    m_install->setEnabled(free && m_offered);
    m_install->setToolTip(m_offered ? QString() : tr("Check for new firmware first."));
    m_install->setText(m_offered.value_or(0) > 0 ? tr("Install v%1").arg(*m_offered) : tr("Install"));
    m_cancel->setVisible(isRunning());
    if (const int running = m_connection->readerInfo().firmware(); running > 0)
        m_firmware->setText(tr("The reader runs firmware v%1.").arg(running));
}

void WifiDialog::install()
{
    m_request.overWifi = m_request.confirmed = true;
    m_request.firmware = {};
    m_request.firmware.fw = m_offered.value_or(0);
    // The dialog may close while it asks
    const Question question = FirmwareUpdate::flashQuestion(m_request);
    auto *box = new QMessageBox(QMessageBox::Question, question.title, question.text, QMessageBox::Cancel, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    QPushButton *yes = box->addButton(tr("Install"), QMessageBox::AcceptRole);
    box->setDefaultButton(yes);
    connect(box, &QMessageBox::buttonClicked, this, [this, yes](QAbstractButton *button) {
        if (button == yes)
            m_update->start(m_request);
        updateControls();
    });
    box->open();
}

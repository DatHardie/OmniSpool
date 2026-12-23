#include "wifidialog.h"

#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "core/readerwifi.h"

#include <QDialogButtonBox>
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
    auto *form = new QFormLayout;
    m_ssid = new QLineEdit(networkBox);
    m_ssid->setObjectName(u"wifiSsid"_s);
    m_password = new QLineEdit(networkBox);
    m_password->setObjectName(u"wifiPassword"_s);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setPlaceholderText(tr("empty for an open network"));
    form->addRow(tr("Name:"), m_ssid);
    form->addRow(tr("Password:"), m_password);
    network->addLayout(form);
    network->addWidget(label(networkBox, u"wifiNote"_s,
                             tr("The password goes to the reader over USB in clear text. The reader keeps it in its "
                                "flash memory: anyone who has the board can read it.")));
    auto *networkButtons = new QHBoxLayout;
    m_join = new QPushButton(tr("Connect and save"), networkBox);
    m_join->setObjectName(u"wifiJoin"_s);
    m_forget = new QPushButton(tr("Forget network"), networkBox);
    m_forget->setObjectName(u"wifiForget"_s);
    networkButtons->addWidget(m_join);
    networkButtons->addWidget(m_forget);
    networkButtons->addStretch(1);
    network->addLayout(networkButtons);
    root->addWidget(networkBox);

    auto *firmwareBox = new QGroupBox(tr("Firmware"), this);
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
    // Enter in a field joins, it does not close
    for (QPushButton *b : findChildren<QPushButton *>())
        b->setAutoDefault(false);
    m_join->setDefault(true);

    connect(buttons, &QDialogButtonBox::rejected, this, &WifiDialog::reject);
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        m_wifi->cancel();
        if (m_update->isRunning())
            m_update->cancel();
    });
    connect(m_ssid, &QLineEdit::textChanged, this, &WifiDialog::updateControls);
    connect(m_password, &QLineEdit::textChanged, this, &WifiDialog::updateControls);
    connect(m_join, &QPushButton::clicked, this, [this] {
        if (m_wifi->join(m_ssid->text(), m_password->text()))
            say(tr("The reader joins %1 ...").arg(m_ssid->text()));
        updateControls();
    });
    connect(m_forget, &QPushButton::clicked, this, [this] {
        m_wifi->forget();
        updateControls();
    });
    connect(m_look, &QPushButton::clicked, this, [this] {
        m_offered.reset();
        if (m_wifi->lookForFirmware())
            say(tr("The reader asks for the latest release ..."));
        updateControls();
    });
    connect(m_install, &QPushButton::clicked, this, &WifiDialog::install);
    connect(m_wifi, &ReaderWifi::network, this, [this](const QString &ssid, const QString &address) {
        showNetwork(ssid);
        //: %1 = network, %2 = address of the reader
        say(address.isEmpty() ? QString() : tr("Joined %1 as %2.").arg(ssid, address));
        if (!address.isEmpty())
            m_password->clear();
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

void WifiDialog::say(const QString &text)
{
    m_status->setText(text);
}

void WifiDialog::showNetwork(const QString &ssid)
{
    m_stored = ssid;
    m_network->setText(ssid.isEmpty() ? tr("The reader has no network yet.") : tr("Saved network: %1").arg(ssid));
    if (m_ssid->text().isEmpty())
        m_ssid->setText(ssid);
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
    m_join->setToolTip(m_ssid->text().isEmpty() ? QString() : error);
    m_forget->setEnabled(free && !m_stored.isEmpty());
    m_look->setEnabled(free && !m_stored.isEmpty());
    m_install->setEnabled(free && m_offered);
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
    auto *box = new QMessageBox(QMessageBox::Question, tr("Flash firmware"), FirmwareUpdate::question(m_request),
                                QMessageBox::Cancel, this);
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

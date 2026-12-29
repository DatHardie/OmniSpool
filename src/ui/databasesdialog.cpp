#include "databasesdialog.h"

#include "core/databases.h"
#include "core/databasesender.h"
#include "core/databaseupdate.h"
#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "uihelpers.h"

#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
namespace database = osc::database;

namespace {

QList<database::Kind> allKinds()
{
    return {std::begin(database::Kinds), std::end(database::Kinds)};
}

} // namespace

DatabasesDialog::DatabasesDialog(Databases *databases, ReaderConnection *connection, QWidget *parent)
    : QDialog(parent)
    , m_databases(databases)
    , m_connection(connection)
    , m_update(new DatabaseUpdate(this))
    , m_sender(new DatabaseSender(connection, this))
{
    setWindowTitle(tr("Databases"));
    setMinimumWidth(440);
    auto *root = new QVBoxLayout(this);
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(24);
    grid->setColumnStretch(1, 1);
    for (const database::Kind kind : database::Kinds) {
        auto *date = new QLabel(this);
        date->setObjectName(u"databaseDate_"_s + QLatin1StringView(database::name(kind)));
        const int row = grid->rowCount();
        grid->addWidget(new QLabel(QLatin1StringView(database::title(kind)), this), row, 0);
        grid->addWidget(date, row, 1);
        m_dates.insert(kind, date);
    }
    root->addLayout(grid);

    auto *actions = new QHBoxLayout;
    m_load = new QPushButton(tr("Load from the web"), this);
    m_load->setObjectName(u"databasesLoad"_s);
    m_send = new QPushButton(tr("Send to display"), this);
    m_send->setObjectName(u"databasesSend"_s);
    actions->addWidget(m_load);
    actions->addWidget(m_send);
    actions->addStretch(1);
    root->addLayout(actions);

    m_bar = new QProgressBar(this);
    m_bar->setObjectName(u"databasesBar"_s);
    QSizePolicy policy = m_bar->sizePolicy();
    policy.setRetainSizeWhenHidden(true); // no layout jump
    m_bar->setSizePolicy(policy);
    root->addWidget(m_bar);
    m_status = new QLabel(this);
    m_status->setObjectName(u"databasesStatus"_s);
    m_status->setTextFormat(Qt::PlainText); // errors come from outside
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    auto *buttons = new QDialogButtonBox(this);
    m_cancel = buttons->addButton(tr("Cancel"), QDialogButtonBox::ActionRole);
    m_cancel->setObjectName(u"databasesCancel"_s);
    buttons->addButton(QDialogButtonBox::Close);
    root->addWidget(buttons);
    ui::fitHeight(this);
    for (QPushButton *b : findChildren<QPushButton *>())
        b->setAutoDefault(false);

    connect(buttons, &QDialogButtonBox::rejected, this, &DatabasesDialog::reject);
    connect(m_cancel, &QPushButton::clicked, this, [this] {
        m_cancel->setEnabled(false); // an index still goes to the display
        if (DatabaseTransfer *transfer = running())
            transfer->cancel();
    });
    connect(m_load, &QPushButton::clicked, this, [this] {
        QString error;
        if (!m_update->start(allKinds(), &error))
            say(error);
        updateControls();
    });
    connect(m_send, &QPushButton::clicked, this, [this] {
        QString error;
        if (!m_sender->start(allKinds(), &error, true))
            say(error);
        updateControls();
    });
    watch(m_update);
    watch(m_sender);
    connect(m_databases, &Databases::loaded, this, &DatabasesDialog::showDates);
    connect(m_connection, &ReaderConnection::busyChanged, this, &DatabasesDialog::updateControls);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &DatabasesDialog::updateControls);
    connect(m_connection, &ReaderConnection::readerReady, this, &DatabasesDialog::updateControls);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &DatabasesDialog::updateControls);
    showDates();
    updateControls();
}

void DatabasesDialog::watch(DatabaseTransfer *transfer)
{
    connect(transfer, &DatabaseTransfer::logMessage, this, &DatabasesDialog::logMessage);
    connect(transfer, &DatabaseTransfer::loaded, m_databases, qOverload<database::Kind>(&Databases::load));
    connect(transfer, &DatabaseTransfer::progress, this, [this, transfer](qint64 done, qint64 total) {
        m_bar->setRange(0, int(total)); // 0: unknown
        m_bar->setValue(int(done));
        say(transfer->progressText());
    });
    connect(transfer, &DatabaseTransfer::finished, this, [this, transfer] { onFinished(transfer); });
}

void DatabasesDialog::onFinished(const DatabaseTransfer *transfer)
{
    const DatabaseTransfer::Result &r = transfer->result();
    const bool sent = transfer == m_sender;
    m_databases->loadChanged();
    if (!r.code.isEmpty()) {
        say(r.message);
        if (!r.logged)
            emit logMessage(r.message);
    } else if (r.changed.isEmpty()) {
        say(sent ? tr("The display is up to date.") : tr("Everything is up to date."));
    } else {
        //: %1 = tag types, e.g. OpenSpool, Bambu Lab
        say((sent ? tr("Sent: %1") : tr("New: %1")).arg(Databases::titles(r.changed)));
    }
    updateControls();
}

DatabaseTransfer *DatabasesDialog::running() const
{
    if (m_update->isRunning())
        return m_update;
    return m_sender->isRunning() ? m_sender : nullptr;
}

void DatabasesDialog::reject()
{
    if (running())
        m_cancel->click();
    else
        QDialog::reject();
}

void DatabasesDialog::showDates()
{
    for (auto it = m_dates.begin(); it != m_dates.end(); ++it) {
        const QString date = m_databases->date(it.key());
        //: %1 = date
        it.value()->setText(date.isEmpty() ? tr("Not loaded.") : tr("As of %1").arg(date));
    }
}

void DatabasesDialog::say(const QString &text)
{
    m_status->setText(ui::breakable(text));
}

void DatabasesDialog::updateControls()
{
    const bool idle = !running();
    m_load->setEnabled(idle);
    const bool display = DatabaseSender::isSupported(m_connection->readerInfo());
    m_send->setEnabled(idle && display && ui::readerFree(m_connection));
    m_send->setToolTip(!display                        ? DatabaseSender::notSupportedMessage()
                       : idle && !m_send->isEnabled() ? m_connection->inUseMessage(true)
                                                       : QString());
    m_bar->setVisible(!idle);
    m_cancel->setVisible(!idle);
    if (idle)
        m_cancel->setEnabled(true); // for the next one
}

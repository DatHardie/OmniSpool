#include "diagnosticstab.h"

#include "core/ntagread.h"
#include "core/protocol.h"
#include "core/rawcommand.h"
#include "core/readerconnection.h"
#include "core/sectorscan.h"
#include "core/taganalyzer.h"
#include "core/tagcloneflow.h"
#include "core/tagidentity.h"
#include "core/tagreport.h"
#include "core/tagresetflow.h"
#include "core/type5write.h"
#include "uihelpers.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QStackedLayout>
#include <QTextBlock>
#include <QTextDocument>
#include <QVBoxLayout>
#include <QValidator>

using namespace Qt::StringLiterals;

namespace {
// Keeps out what a block never takes
class BlockDataValidator : public QValidator
{
public:
    using QValidator::QValidator;
    State validate(QString &text, int &) const override
    {
        return Type5Write::mayBecomeData(text) ? Acceptable : Invalid;
    }
};
} // namespace

DiagnosticsTab::DiagnosticsTab(ReaderConnection *connection, PasswordStore *passwords,
                               QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
{
    const ui::PageLayout page = ui::pageLayout(this, tr("Tools"));
    auto *tiles = new QWidget(this);
    m_grid = ui::fieldGrid(3);
    m_grid->setSpacing(12);
    tiles->setLayout(m_grid);
    page.content->addWidget(ui::scrollArea(tiles));

    auto *results = new ui::Card(this);
    auto *lines = new QVBoxLayout(results);
    auto *head = new QHBoxLayout;
    m_chooser = new ui::Segments({tr("Result"), tr("Console")}, results);
    m_chooser->setObjectName(u"outputChooser"_s);
    head->addWidget(m_chooser);
    head->addStretch(1);
    m_mark = new ui::OutcomeMark(results);
    m_mark->setObjectName(u"toolsMark"_s);
    m_mark->setFixedSize(30, 30);
    head->addWidget(m_mark);
    lines->addLayout(head);
    m_outputs = new QStackedLayout;
    m_out = ui::outputView(results);
    m_out->setObjectName(u"toolsOutput"_s);
    m_consoleOut = ui::outputView(results);
    m_consoleOut->setObjectName(u"consoleOutput"_s);
    m_outputs->addWidget(m_out);
    m_outputs->addWidget(m_consoleOut);
    lines->addLayout(m_outputs, 1);
    page.content->addWidget(results, 1);
    connect(m_chooser, &ui::Segments::chosen, this, [this](int index) { showConsole(index == 1); });
    showConsole(false);
    buildTiles();
    m_analyzer = new TagAnalyzer(m_connection, passwords, this);
    connect(m_analyzer, &TagAnalyzer::finished, this, &DiagnosticsTab::onAnalysisFinished);
    m_sectorScan = new SectorScan(m_connection, &m_asker, this);
    connect(m_sectorScan, &SectorScan::logMessage, this, &DiagnosticsTab::logMessage);
    connect(m_sectorScan, &SectorScan::finished, this, [this](bool ok) { onScanFinished(ok); });
    m_ntagRead = new NtagRead(m_connection, this);
    connect(m_ntagRead, &NtagRead::finished, this, &DiagnosticsTab::onNtagRead);
    m_resetFlow = new TagResetFlow(m_connection, passwords, &m_asker, this);
    connect(m_resetFlow, &TagResetFlow::analysed, this,
            [this](const taganalysis::Report &report, const tagreset::Plan &plan) {
                showAnalysis(report, {tagreset::summary(plan)});
            });
    connect(m_resetFlow, &TagResetFlow::stepMessage, m_out, &QPlainTextEdit::appendPlainText);
    connect(m_resetFlow, &TagResetFlow::finished, this, [this] { onResetFinished(); });

    m_cloneFlow = new TagCloneFlow(m_connection, passwords, &m_asker, this);
    connect(m_cloneFlow, &TagCloneFlow::logMessage, this, [this](const QString &text) {
        m_out->appendPlainText(text);
        emit logMessage(text);
    });
    connect(m_cloneFlow, &TagCloneFlow::hint, this, [this](const Hint &h) { emit logLink(ui::linkFor(h)); });
    connect(m_cloneFlow, &TagCloneFlow::finished, this, &DiagnosticsTab::onCloneFinished);
    connect(m_cloneRead, &QPushButton::clicked, this, [this] {
        m_cloning = false;
        m_cloneFlow->readSource();
    });
    connect(m_cloneWrite, &QPushButton::clicked, this, [this] {
        m_cloning = true;
        m_cloneFlow->writeClone();
    });

    connect(m_analyzer, &TagAnalyzer::finished, this, &DiagnosticsTab::finished);
    connect(m_sectorScan, &SectorScan::finished, this,
            [this](bool ok) { end(ok, m_sectorScan->result().code, false); });
    connect(m_ntagRead, &NtagRead::finished, this, &DiagnosticsTab::finished);
    connect(m_resetFlow, &TagResetFlow::finished, this, [this](bool ok) { end(ok, m_resetFlow->result().code, true); });
    connect(m_cloneFlow, &TagCloneFlow::finished, this,
            [this](bool ok) { end(ok, m_cloneFlow->result().code, m_cloning); });

    m_nfcVReader = new TagAnalyzer(m_connection, nullptr, this);
    m_nfcVReader->setProcessName(tr("Read NFC-V memory"));
    connect(m_nfcVReader, &TagAnalyzer::finished, this, &DiagnosticsTab::onNfcVRead);
    m_nfcVWriter = new Type5Write(m_connection, &m_asker, this);
    connect(m_nfcVWriter, &Type5Write::logMessage, this, [this](const QString &text) {
        m_out->appendPlainText(text);
        emit logMessage(text);
    });
    connect(m_nfcVReader, &TagAnalyzer::finished, this, &DiagnosticsTab::finished);
    connect(m_nfcVWriter, &Type5Write::finished, this, [this](bool ok) { end(ok, m_nfcVWriter->result().code, true); });
    connect(m_nfcVWriter, &Type5Write::hint, this, [this](const Hint &h) { emit logLink(ui::linkFor(h)); });

    for (QPushButton *b : {m_scan, m_ntag, m_consoleSend, m_analyse, m_reset, m_cloneRead,
                           m_cloneWrite, m_nfcVRead})
        ui::needsReader(b, m_connection);
    connect(m_nfcVHex, &QLineEdit::textChanged, m_nfcVWrite,
            ui::needsReader(m_nfcVWrite, m_connection,
                            [this] { return !Type5Write::typedData(m_nfcVHex->text()).isEmpty(); },
                            m_nfcVHex->toolTip()));
    onCloneFinished();
    connect(m_connection, &ReaderConnection::readerReady, this, &DiagnosticsTab::placeTiles);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &DiagnosticsTab::placeTiles);
    connect(m_connection, &ReaderConnection::connectionChanged, this, [this] { m_rawAllowed = false; });
    placeTiles();
    connect(m_connection, &ReaderConnection::lineSent, this, [this](const QByteArray &line) {
        m_consoleOut->appendPlainText(u"> "_s + QString::fromUtf8(line));
    });
    connect(m_connection, &ReaderConnection::lineReceived, this, [this](const QByteArray &line) {
        m_consoleOut->appendPlainText(u"< "_s + QString::fromUtf8(line));
    });
}

QVBoxLayout *DiagnosticsTab::addTile(ui::Icon icon, const QString &title)
{
    auto *tile = new ui::Card(m_grid->parentWidget());
    tile->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    auto *root = new QVBoxLayout(tile);
    auto *head = new QHBoxLayout;
    auto *picture = new ui::IconLabel(icon, tile);
    head->addWidget(picture);
    head->addWidget(ui::headLabel(title, tile), 1);
    root->addLayout(head);
    m_tiles << tile;
    return root;
}

void DiagnosticsTab::buildTiles()
{
    const auto row = [](QVBoxLayout *tile, std::initializer_list<QPushButton *> buttons) {
        auto *line = new QHBoxLayout;
        line->setSpacing(7);
        for (QPushButton *b : buttons)
            line->addWidget(b);
        line->addStretch(1);
        tile->addStretch(1);
        tile->addLayout(line);
    };

    QVBoxLayout *examine = addTile(ui::Icon::Scan, tr("Examine tag"));
    m_analyse = ui::makePrimary(ui::button(tr("Analyse tag"), examine->parentWidget()));
    m_analyse->setObjectName(u"analyseButton"_s);
    m_analyse->setToolTip(tr("Reads the tag with the known keys: content, keys, access bits in "
                             "plain text and whether it can be reset. Never writes."));
    m_scan = ui::button(tr("Sector scan"), examine->parentWidget());
    m_scan->setObjectName(u"scanButton"_s);
    m_scan->setToolTip(tr("MIFARE Classic: tests keys, read and write access for every sector. Writes one block of "
                          "each sector back unchanged."));
    m_ntag = ui::button(tr("NTAG details"), examine->parentWidget());
    m_ntag->setObjectName(u"ntagButton"_s);
    m_ntag->setToolTip(tr("Type, protection, lock bits and memory of an NTAG213/215/216."));
    row(examine, {m_analyse, m_scan, m_ntag});

    QVBoxLayout *reset = addTile(ui::Icon::Reset, tr("Reset tag"));
    QLabel *hint = ui::mutedLabel(tr("Deletes data, keys and passwords. The UID stays."), reset->parentWidget());
    hint->setWordWrap(true);
    reset->addWidget(hint);
    m_reset = ui::button(tr("Reset"), reset->parentWidget());
    m_reset->setObjectName(u"resetTagButton"_s);
    row(reset, {m_reset});

    buildCloneTile();
    row(static_cast<QVBoxLayout *>(m_tiles.last()->layout()), {m_cloneRead, m_cloneWrite});
    buildNfcVTile();
    row(static_cast<QVBoxLayout *>(m_nfcVBox->layout()), {m_nfcVRead, m_nfcVWrite});

    QVBoxLayout *keys = addTile(ui::Icon::Key, tr("Bambu keys from UID"));
    m_kdfUid = new QLineEdit(keys->parentWidget());
    m_kdfUid->setObjectName(u"kdfUid"_s);
    m_kdfUid->setPlaceholderText(tr("UID, e.g. 4DD364F4"));
    keys->addWidget(m_kdfUid);
    m_kdf = ui::button(tr("Derive keys"), keys->parentWidget());
    m_kdf->setObjectName(u"kdfButton"_s);
    m_kdf->setToolTip(tr("Needs no tag."));
    row(keys, {m_kdf});

    QVBoxLayout *console = addTile(ui::Icon::Console, tr("Raw console"));
    m_consoleInput = new QLineEdit(console->parentWidget());
    m_consoleInput->setObjectName(u"consoleInput"_s);
    m_consoleInput->setPlaceholderText(u"{\"cmd\":\"ping\"}"_s);
    console->addWidget(m_consoleInput);
    m_consoleSend = ui::button(tr("Send"), console->parentWidget());
    m_consoleSend->setObjectName(u"consoleSend"_s);
    row(console, {m_consoleSend});

    connect(m_scan, &QPushButton::clicked, this, &DiagnosticsTab::scanSectors);
    connect(m_ntag, &QPushButton::clicked, this, &DiagnosticsTab::ntagDetails);
    connect(m_analyse, &QPushButton::clicked, this, &DiagnosticsTab::analyseTag);
    connect(m_reset, &QPushButton::clicked, this, &DiagnosticsTab::resetTag);
    connect(m_kdf, &QPushButton::clicked, this, &DiagnosticsTab::deriveBambuKeys);
    connect(m_consoleSend, &QPushButton::clicked, this, &DiagnosticsTab::sendConsoleLine);
    connect(m_consoleInput, &QLineEdit::returnPressed, this, &DiagnosticsTab::sendConsoleLine);
    for (QPushButton *b : {m_scan, m_ntag, m_analyse, m_reset, m_cloneRead, m_cloneWrite, m_nfcVRead, m_nfcVWrite, m_kdf})
        connect(b, &QPushButton::clicked, this, &DiagnosticsTab::showNewest);
}

void DiagnosticsTab::buildCloneTile()
{
    QVBoxLayout *tile = addTile(ui::Icon::Copy, tr("Clone tag"));
    QWidget *box = tile->parentWidget();
    box->setObjectName(u"cloneBox"_s);
    m_cloneSource = ui::mutedLabel({}, box);
    m_cloneSource->setObjectName(u"cloneSource"_s);
    m_cloneSource->setWordWrap(true);
    tile->addWidget(m_cloneSource);
    m_cloneRead = ui::button(tr("Read source"), box);
    m_cloneRead->setObjectName(u"cloneReadButton"_s);
    m_cloneRead->setToolTip(tr("Reads the whole tag with the known keys. Never writes."));
    m_cloneWrite = ui::button(tr("Write to target"), box);
    m_cloneWrite->setObjectName(u"cloneWriteButton"_s);
    m_cloneWrite->setToolTip(tr("Checks whether the tag on the reader fits and can be written, asks, "
                                "writes and compares. The UID is copied only onto magic tags."));
}

void DiagnosticsTab::onCloneFinished()
{
    const osc::tagclone::Source &source = m_cloneFlow->source();
    m_cloneSource->setText(
        source.isValid()
            ? tr("Source: %1. Place a target tag; several in a row are possible.")
                  .arg(tagid::describe(tagid::fromCore(source.identity)))
            : tr("Only between tags of the same kind: MIFARE Classic, NTAG213/215/216, NFC-V."));
}

void DiagnosticsTab::buildNfcVTile()
{
    QVBoxLayout *tile = addTile(ui::Icon::Chip, tr("NFC-V memory"));
    m_nfcVBox = tile->parentWidget();
    m_nfcVBox->setObjectName(u"nfcVBox"_s);
    m_nfcVRead = ui::button(tr("Read memory"), m_nfcVBox);
    m_nfcVRead->setObjectName(u"nfcVReadButton"_s);
    m_nfcVRead->setToolTip(tr("All blocks with their lock status. Never writes."));
    m_nfcVBlock = new QSpinBox(m_nfcVBox);
    m_nfcVBlock->setObjectName(u"nfcVBlock"_s);
    m_nfcVBlock->setRange(0, osc::type5::MaxWriteBlock);
    m_nfcVBlock->setPrefix(tr("Block") + u' ');
    m_nfcVHex = new QLineEdit(m_nfcVBox);
    m_nfcVHex->setObjectName(u"nfcVHex"_s);
    m_nfcVHex->setPlaceholderText(tr("New bytes, e.g. 01 02 03 04"));
    m_nfcVHex->setToolTip(tr("Enter the new bytes as hex digits, two per byte."));
    m_nfcVHex->setValidator(new BlockDataValidator(m_nfcVHex));
    m_nfcVWrite = ui::button(tr("Write block"), m_nfcVBox);
    m_nfcVWrite->setObjectName(u"nfcVWriteButton"_s);
    m_nfcVWrite->setToolTip(tr("Checks the tag, asks, writes one block and reads it back. "
                               "Locked blocks are refused."));
    auto *line = new QHBoxLayout;
    line->setSpacing(8);
    line->addWidget(m_nfcVBlock);
    line->addWidget(m_nfcVHex, 1);
    tile->addLayout(line);
    connect(m_nfcVRead, &QPushButton::clicked, this, &DiagnosticsTab::readNfcV);
    connect(m_nfcVWrite, &QPushButton::clicked, this, &DiagnosticsTab::writeNfcVBlock);
}

// Without a gap for a hidden tile
void DiagnosticsTab::placeTiles()
{
    m_nfcVBox->setVisible(m_connection->isOpen()
                          && m_connection->readerInfo().hasRf(proto::str(SP_RF_15693)));
    while (QLayoutItem *item = m_grid->takeAt(0))
        delete item;
    int place = 0;
    for (QWidget *tile : std::as_const(m_tiles)) {
        if (!tile->isHidden())
            m_grid->addWidget(tile, place / 3, place % 3);
        place += !tile->isHidden();
    }
}

void DiagnosticsTab::showConsole(bool show)
{
    m_outputs->setCurrentIndex(show ? 1 : 0);
    m_chooser->setCurrent(show ? 1 : 0);
}

// At the end, later output scrolls along
void DiagnosticsTab::showNewest()
{
    m_mark->setOutcome(ui::Outcome::None); // the next tool starts
    showConsole(false);
    m_out->moveCursor(QTextCursor::End);
    // The cursor may leave the last line cut
    m_out->verticalScrollBar()->setValue(m_out->verticalScrollBar()->maximum());
}

void DiagnosticsTab::readNfcV()
{
    QString error;
    if (m_nfcVReader->start(&error))
        m_out->appendPlainText(tr("Reading the NFC-V memory ..."));
    else
        m_out->appendPlainText(error);
}

void DiagnosticsTab::onNfcVRead(bool ok, const QString &error)
{
    if (!ok) {
        m_out->appendPlainText(tr("Error: %1").arg(error));
        return;
    }
    const taganalysis::Report &report = m_nfcVReader->report();
    if (report.family != taganalysis::Family::Type5) {
        m_out->appendPlainText(
            tagid::notNfcVText(report.identity));
        return;
    }
    m_out->appendPlainText(tagreport::type5Lines(report).join(u'\n'));
    emit logMessage(tr("NFC-V memory read."));
}

void DiagnosticsTab::writeNfcVBlock()
{
    m_nfcVWriter->start(m_nfcVBlock->value(), Type5Write::typedData(m_nfcVHex->text()));
}

void DiagnosticsTab::scanSectors()
{
    if (m_sectorScan->start()) {
        m_out->appendPlainText(tr("Scanning tag ..."));
    }
}

void DiagnosticsTab::onScanFinished(bool ok)
{
    const SectorScan::Result &r = m_sectorScan->result();
    if (ok) {
        showScan(r.response);
        emit logMessage(tr("Sector scan finished."));
    } else if (r.code == proto::str(osc::code::Declined)) {
        m_out->appendPlainText(r.message);
    } else {
        showReadError(r.code, r.message);
    }
}

void DiagnosticsTab::showReadError(const QString &code, const QString &message)
{
    if (code != proto::str(osc::code::NoAnswer)) {
        if (!message.isEmpty())
            m_out->appendPlainText(tr("Error: %1").arg(message));
    } else {
        m_out->appendPlainText(m_connection->isOpen() ? tr("No answer from the reader; see the history.")
                                                      : tr("Error: %1").arg(ReaderConnection::lostText()));
    }
}

void DiagnosticsTab::ntagDetails()
{
    if (m_ntagRead->start())
        m_out->appendPlainText(tr("Reading NTAG ..."));
}

void DiagnosticsTab::onNtagRead(bool ok)
{
    const NtagRead::Result &r = m_ntagRead->result();
    if (ok) {
        for (const QString &line : tagreport::ntagLines(r.ntag))
            m_out->appendPlainText(line);
        emit logMessage(tr("NTAG read."));
    } else {
        showReadError(r.code, r.message);
    }
}

void DiagnosticsTab::deriveBambuKeys()
{
    const QString uid = tagid::typedUid(m_kdfUid->text());
    if (uid.isEmpty()) {
        m_out->appendPlainText(tagid::invalidUidText());
        return;
    }
    for (const QString &line : tagreport::bambuKeyLines(uid, tagreport::bambuKeys(uid)))
        m_out->appendPlainText(line);
}

void DiagnosticsTab::sendConsoleLine()
{
    m_mark->setOutcome(ui::Outcome::None);
    showConsole(true);
    const QByteArray line = m_consoleInput->text().trimmed().toUtf8();
    if (line.isEmpty())
        return;
    QString error;
    if (!rawcommand::check(line, &error)) {
        m_consoleOut->appendPlainText(error);
        return;
    }
    const auto send = [this, line] {
        if (m_connection->sendRaw(line)) // logs why not
            m_consoleInput->clear();
    };
    if (m_rawAllowed || !m_connection->isOpen())
        return send();
    m_asker.ask(rawcommand::question(line), [this, send](bool yes) {
        if (!yes)
            return;
        m_rawAllowed = m_connection->isOpen();
        send();
    });
}

void DiagnosticsTab::analyseTag()
{
    if (startAnalysis())
        m_out->appendPlainText(tr("Analysing tag ..."));
}

void DiagnosticsTab::resetTag()
{
    startReset({});
}

void DiagnosticsTab::startReset(const QString &uid)
{
    if (m_analyzer->isRunning() || m_resetFlow->isRunning())
        return;
    QString error;
    if (!m_resetFlow->start(uid, &error)) {
        if (!error.isEmpty() && m_connection->isOpen())
            m_out->appendPlainText(error);
        return;
    }
    m_out->appendPlainText(tr("Analysing tag before the reset ..."));
}

void DiagnosticsTab::analyseFromLink()
{
    showNewest();
    if (readyForLink())
        analyseTag();
}

void DiagnosticsTab::resetFromLink(const QString &uid)
{
    showNewest();
    if (readyForLink())
        startReset(uid);
}

bool DiagnosticsTab::readyForLink()
{
    const QString reason = m_connection->inUseMessage(true);
    if (!reason.isEmpty())
        emit logMessage(reason);
    return reason.isEmpty();
}

bool DiagnosticsTab::startAnalysis()
{
    if (m_analyzer->isRunning() || m_resetFlow->isRunning())
        return false;
    QString error;
    if (!m_analyzer->start(&error)) {
        m_out->appendPlainText(error);
        return false;
    }
    return true;
}

void DiagnosticsTab::onAnalysisFinished(bool ok, const QString &error)
{
    if (!ok) {
        m_out->appendPlainText(tr("Error: %1").arg(error));
        return;
    }
    const taganalysis::Report &report = m_analyzer->report();
    showAnalysis(report,
                 {tagreport::modesField(report.identity),
                  tagreset::summary(tagreset::plan(report, m_analyzer->passwordSaved()))});
    emit logMessage(tr("Tag analysed."));
}

void DiagnosticsTab::showAnalysis(const taganalysis::Report &report,
                                  const std::vector<osc::tagreport::Field> &extra)
{
    QPlainTextEdit *out = m_out;
    const int first = out->document()->isEmpty() ? 0 : out->document()->blockCount();
    out->appendPlainText(taganalysis::describe(report, extra).join(u'\n'));
    // Show the summary, not the end
    out->moveCursor(QTextCursor::End);
    out->setTextCursor(QTextCursor(out->document()->findBlockByNumber(first)));
    out->ensureCursorVisible();
}

void DiagnosticsTab::end(bool ok, const QString &code, bool marked)
{
    const ui::Outcome outcome = ui::outcomeOf(ok, code);
    if (marked)
        m_mark->setOutcome(outcome);
    if (outcome != ui::Outcome::None)
        emit finished(ok);
}

void DiagnosticsTab::onResetFinished()
{
    const TagResetFlow::Result &r = m_resetFlow->result();
    // Where each outcome is shown
    if (r.code == u"not_possible"_s) {
        emit logMessage(r.message);
    } else if (r.code == proto::str(osc::code::Failed)) {
        m_out->appendPlainText(tr("Error: %1").arg(r.message));
    } else {
        m_out->appendPlainText(r.message);
        if (r.code != proto::str(osc::code::Declined))
            emit logMessage(r.message);
    }
}

void DiagnosticsTab::showScan(const QJsonObject &response)
{
    for (const QString &line : tagreport::scanLines(response))
        m_out->appendPlainText(line);
}

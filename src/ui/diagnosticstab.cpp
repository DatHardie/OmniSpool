#include "diagnosticstab.h"

#include "core/ntag.h"
#include "core/protocol.h"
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
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QTabWidget>
#include <QTextBlock>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {
const auto ActionTagInfo = "diag_taginfo"_L1;
const auto ActionNtag = "diag_ntag"_L1;
const auto ActionPing = "diag_ping"_L1;
const auto ActionKdf = "diag_kdf"_L1;

// Saved passwords never appear in the console
QByteArray shownLine(const QByteArray &line)
{
    QJsonObject command = QJsonDocument::fromJson(line).object();
    if (command.value(proto::str(SP_KEY_CMD)).toString() != proto::str(SP_CMD_PWD_SAVE))
        return line;
    for (const char *key : {SP_KEY_PWD, SP_KEY_PACK}) {
        if (command.contains(proto::str(key)))
            command.insert(proto::str(key), u"***"_s);
    }
    return QJsonDocument(command).toJson(QJsonDocument::Compact);
}
} // namespace

DiagnosticsTab::DiagnosticsTab(ReaderConnection *connection, PasswordStore *passwords,
                               QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
{
    auto *root = new QVBoxLayout(this);
    m_pages = new QTabWidget(this);
    m_pages->setObjectName(u"diagnosticsPages"_s);
    m_pages->addTab(buildAnalysisPage(), tr("Tag analysis"));
    m_pages->addTab(buildToolsPage(), tr("Tools"));
    m_pages->addTab(buildDevicePage(), tr("Device"));
    m_pages->addTab(buildConsolePage(), tr("Raw console"));
    root->addWidget(m_pages);
    m_analyzer = new TagAnalyzer(m_connection, passwords, this);
    connect(m_analyzer, &TagAnalyzer::finished, this, &DiagnosticsTab::onAnalysisFinished);
    m_sectorScan = new SectorScan(m_connection, this);
    connect(m_sectorScan, &SectorScan::logMessage, this, &DiagnosticsTab::logMessage);
    connect(m_sectorScan, &SectorScan::finished, this, [this](bool ok) { onScanFinished(ok); });
    m_resetFlow = new TagResetFlow(m_connection, passwords, &m_asker, this);
    connect(m_resetFlow, &TagResetFlow::analysed, this,
            [this](const taganalysis::Report &report, const tagreset::Plan &plan) {
                showAnalysis(m_toolsOut, report, plan);
            });
    connect(m_resetFlow, &TagResetFlow::stepMessage, m_toolsOut, &QPlainTextEdit::appendPlainText);
    connect(m_resetFlow, &TagResetFlow::finished, this, [this](bool ok) { onResetFinished(ok); });

    m_cloneFlow = new TagCloneFlow(m_connection, passwords, &m_asker, this);
    connect(m_cloneFlow, &TagCloneFlow::logMessage, this, [this](const QString &text) {
        m_toolsOut->appendPlainText(text);
        emit logMessage(text);
    });
    connect(m_cloneFlow, &TagCloneFlow::finished, this, &DiagnosticsTab::onCloneFinished);
    connect(m_cloneRead, &QPushButton::clicked, m_cloneFlow, &TagCloneFlow::readSource);
    connect(m_cloneWrite, &QPushButton::clicked, m_cloneFlow, &TagCloneFlow::writeClone);

    m_nfcVReader = new TagAnalyzer(m_connection, nullptr, this);
    m_nfcVReader->setProcessName(tr("Read NFC-V memory"));
    connect(m_nfcVReader, &TagAnalyzer::finished, this, &DiagnosticsTab::onNfcVRead);
    m_nfcVWriter = new Type5Write(m_connection, &m_asker, this);
    connect(m_nfcVWriter, &Type5Write::logMessage, this, [this](const QString &text) {
        m_toolsOut->appendPlainText(text);
        emit logMessage(text);
    });

    for (QPushButton *b : {m_tagInfo, m_scan, m_ntag, m_ping, m_kdf, m_consoleSend, m_analyse,
                           m_reset, m_cloneRead, m_cloneWrite, m_nfcVRead, m_nfcVWrite})
        ui::needsReader(b, m_connection);
    onCloneFinished();
    connect(m_connection, &ReaderConnection::readerReady, this, &DiagnosticsTab::updateNfcVBox);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &DiagnosticsTab::updateNfcVBox);
    updateNfcVBox();
    connect(m_connection, &ReaderConnection::actionFinished,
            this, &DiagnosticsTab::onActionFinished);
    // Timeout, disconnect, restart: no reply follows
    connect(m_connection, &ReaderConnection::busyChanged, this, [this](bool busy) {
        if (busy || m_waiting.isEmpty())
            return;
        QTimer::singleShot(0, this, [this] {
            if (m_waiting.isEmpty())
                return;
            const bool device = m_waiting == ActionPing || m_waiting == ActionKdf;
            m_waiting.clear();
            (device ? m_deviceOut : m_analysisOut)
                ->appendPlainText(tr("No answer from the reader; see the log."));
        });
    });
    connect(m_connection, &ReaderConnection::lineSent, this, [this](const QByteArray &line) {
        m_consoleOut->appendPlainText(u"> "_s + QString::fromUtf8(shownLine(line)));
    });
    connect(m_connection, &ReaderConnection::lineReceived, this, [this](const QByteArray &line) {
        m_consoleOut->appendPlainText(u"< "_s + QString::fromUtf8(line));
    });
}

QWidget *DiagnosticsTab::buildAnalysisPage()
{
    auto *page = new QWidget;
    auto *root = new QVBoxLayout(page);
    auto *grid = new QGridLayout;
    m_scan = new QPushButton(tr("Sector scan (MIFARE Classic)"), page);
    m_scan->setObjectName(u"scanButton"_s);
    m_scan->setToolTip(tr("Tests keys, read and write access for every sector."));
    m_tagInfo = new QPushButton(tr("Tag info and magic card detection"), page);
    m_tagInfo->setObjectName(u"tagInfoButton"_s);
    m_tagInfo->setToolTip(tr("Chip, UID, magic card features and the modes that fit the tag."));
    m_analyse = new QPushButton(tr("Analyse tag"), page);
    m_analyse->setObjectName(u"analyseButton"_s);
    m_analyse->setToolTip(tr("Reads the tag with the known keys: content, keys, access bits in "
                             "plain text and whether it can be reset. Never writes."));
    grid->addWidget(m_tagInfo, 0, 0);
    grid->addWidget(m_scan, 0, 1);
    grid->addWidget(m_analyse, 0, 2);
    m_ntag = new QPushButton(tr("NTAG details"), page);
    m_ntag->setObjectName(u"ntagButton"_s);
    m_ntag->setToolTip(tr("Type, protection, lock bits and memory of an NTAG213/215/216."));
    grid->addWidget(m_ntag, 1, 0);
    root->addLayout(grid);

    auto *hint = new QLabel(tr("Tag info identifies the chip and probes for magic card "
                               "features (Gen 1a/1b, USCUID/UFUID, Gen 2/CUID, FUID, Gen 3, "
                               "Gen 4 GTU, GDM). The probes never write."), page);
    hint->setWordWrap(true);
    root->addWidget(hint);

    m_analysisOut = ui::outputView(page);
    m_analysisOut->setObjectName(u"analysisOutput"_s);
    root->addWidget(m_analysisOut, 1);
    connect(m_tagInfo, &QPushButton::clicked, this, &DiagnosticsTab::tagInfo);
    connect(m_scan, &QPushButton::clicked, this, &DiagnosticsTab::scanSectors);
    connect(m_ntag, &QPushButton::clicked, this, &DiagnosticsTab::ntagDetails);
    connect(m_analyse, &QPushButton::clicked, this, &DiagnosticsTab::analyseTag);
    return page;
}

QWidget *DiagnosticsTab::buildToolsPage()
{
    auto *page = new QWidget;
    auto *root = new QVBoxLayout(page);

    auto *keyBox = new QGroupBox(tr("Key test"), page);
    auto *keyRow = new QHBoxLayout(keyBox);
    auto *key = new QLineEdit(keyBox);
    key->setPlaceholderText(tr("Own key, 12 hex digits (optional)"));
    key->setEnabled(false);
    keyRow->addWidget(key, 1);
    keyRow->addWidget(ui::plannedButton(tr("Test keys"), keyBox));
    root->addWidget(keyBox);

    auto *dumpBox = new QGroupBox(tr("Dumps (Proxmark format hf-mf-UID-dump.json)"), page);
    auto *dumpRow = new QHBoxLayout(dumpBox);
    dumpRow->addWidget(ui::plannedButton(tr("Save dump"), dumpBox));
    dumpRow->addWidget(ui::plannedButton(tr("Load dump"), dumpBox));
    dumpRow->addWidget(ui::plannedButton(tr("Compare two dumps"), dumpBox));
    dumpRow->addStretch(1);
    root->addWidget(dumpBox);

    auto *antennaBox = new QGroupBox(tr("Antenna and range"), page);
    auto *antennaRow = new QHBoxLayout(antennaBox);
    auto *antennaHint = new QLabel(tr("Reads continuously and shows the hit rate."), antennaBox);
    antennaRow->addWidget(antennaHint, 1);
    antennaRow->addWidget(ui::plannedButton(tr("Start range test"), antennaBox));
    root->addWidget(antennaBox);

    auto *resetBox = new QGroupBox(tr("Reset tag"), page);
    auto *resetRow = new QHBoxLayout(resetBox);
    auto *resetHint = new QLabel(tr("Analyses the tag first and shows what will be written and "
                                    "what stays. MIFARE Classic: keys FFFFFFFFFFFF, access bits "
                                    "FF0780, data 00; NTAG213/215/216: delivery content, no "
                                    "password. The UID and one-time programmable parts stay."),
                                 resetBox);
    resetHint->setWordWrap(true);
    m_reset = new QPushButton(tr("Reset tag"), resetBox);
    m_reset->setObjectName(u"resetTagButton"_s);
    resetRow->addWidget(resetHint, 1);
    resetRow->addWidget(m_reset);
    root->addWidget(resetBox);
    root->addWidget(buildCloneBox(page));
    m_nfcVBox = buildNfcVBox(page);
    root->addWidget(m_nfcVBox);

    m_toolsOut = ui::outputView(page);
    m_toolsOut->setObjectName(u"toolsOutput"_s);
    root->addWidget(m_toolsOut, 1);
    connect(m_reset, &QPushButton::clicked, this, &DiagnosticsTab::resetTag);
    return page;
}

QGroupBox *DiagnosticsTab::buildCloneBox(QWidget *page)
{
    auto *box = new QGroupBox(tr("Clone tag"), page);
    box->setObjectName(u"cloneBox"_s);
    auto *row = new QHBoxLayout(box);
    m_cloneSource = new QLabel(box);
    m_cloneSource->setObjectName(u"cloneSource"_s);
    m_cloneSource->setWordWrap(true);
    m_cloneRead = new QPushButton(tr("Read source"), box);
    m_cloneRead->setObjectName(u"cloneReadButton"_s);
    m_cloneRead->setToolTip(tr("Reads the whole tag with the known keys. Never writes."));
    m_cloneWrite = new QPushButton(tr("Write to target"), box);
    m_cloneWrite->setObjectName(u"cloneWriteButton"_s);
    m_cloneWrite->setToolTip(tr("Checks whether the tag on the reader fits and can be written, asks, "
                                "writes and compares. The UID is copied only onto magic tags."));
    row->addWidget(m_cloneSource, 1);
    row->addWidget(m_cloneRead);
    row->addWidget(m_cloneWrite);
    return box;
}

void DiagnosticsTab::onCloneFinished()
{
    const tagclone::Source &source = m_cloneFlow->source();
    m_cloneSource->setText(
        source.isValid()
            ? tr("Source: %1. Place a target tag; several in a row are possible.")
                  .arg(tagid::describe(source.identity))
            : tr("Read the source tag, then place the target tag and write. Works between tags of the "
                 "same kind: MIFARE Classic, NTAG213/215/216, NFC-V."));
}

QGroupBox *DiagnosticsTab::buildNfcVBox(QWidget *page)
{
    auto *box = new QGroupBox(tr("NFC-V tags (ISO 15693)"), page);
    box->setObjectName(u"nfcVBox"_s);
    auto *row = new QHBoxLayout(box);
    m_nfcVRead = new QPushButton(tr("Read memory"), box);
    m_nfcVRead->setObjectName(u"nfcVReadButton"_s);
    m_nfcVRead->setToolTip(tr("All blocks with their lock status. Never writes."));
    m_nfcVBlock = new QSpinBox(box);
    m_nfcVBlock->setObjectName(u"nfcVBlock"_s);
    m_nfcVBlock->setRange(0, 255);
    m_nfcVHex = new QLineEdit(box);
    m_nfcVHex->setObjectName(u"nfcVHex"_s);
    m_nfcVHex->setPlaceholderText(tr("New bytes in hex, e.g. 01 02 03 04"));
    m_nfcVHex->setValidator(new QRegularExpressionValidator(
        QRegularExpression(u"[0-9A-Fa-f :-]*"_s), m_nfcVHex));
    m_nfcVWrite = new QPushButton(tr("Write block"), box);
    m_nfcVWrite->setObjectName(u"nfcVWriteButton"_s);
    m_nfcVWrite->setToolTip(tr("Checks the tag, asks, writes one block and reads it back. "
                               "Locked blocks are refused."));
    row->addWidget(m_nfcVRead);
    row->addSpacing(12);
    row->addWidget(new QLabel(tr("Block"), box));
    row->addWidget(m_nfcVBlock);
    row->addWidget(m_nfcVHex, 1);
    row->addWidget(m_nfcVWrite);
    connect(m_nfcVRead, &QPushButton::clicked, this, &DiagnosticsTab::readNfcV);
    connect(m_nfcVWrite, &QPushButton::clicked, this, &DiagnosticsTab::writeNfcVBlock);
    return box;
}

void DiagnosticsTab::updateNfcVBox()
{
    m_nfcVBox->setVisible(m_connection->isOpen()
                          && m_connection->readerInfo().hasRf(proto::str(SP_RF_15693)));
}

void DiagnosticsTab::readNfcV()
{
    QString error;
    if (m_nfcVReader->start(&error))
        m_toolsOut->appendPlainText(tr("Reading the NFC-V memory ..."));
    else if (!error.isEmpty() && m_connection->isOpen())
        m_toolsOut->appendPlainText(error);
}

void DiagnosticsTab::onNfcVRead(bool ok, const QString &error)
{
    if (!ok) {
        m_toolsOut->appendPlainText(tr("Error: %1").arg(error));
        return;
    }
    const taganalysis::Report &report = m_nfcVReader->report();
    if (report.family != taganalysis::Family::Type5) {
        m_toolsOut->appendPlainText(
            tr("This is no NFC-V tag (ISO 15693): %1").arg(tagid::describe(report.identity)));
        return;
    }
    m_toolsOut->appendPlainText(tagreport::type5Lines(report).join(u'\n'));
}

void DiagnosticsTab::writeNfcVBlock()
{
    static const QRegularExpression separators(u"[ :-]"_s);
    const QString hex = m_nfcVHex->text().remove(separators);
    if (hex.isEmpty() || hex.size() % 2 != 0) {
        m_toolsOut->appendPlainText(tr("Enter the new bytes as hex digits, two per byte."));
        return;
    }
    m_nfcVWriter->start(m_nfcVBlock->value(), QByteArray::fromHex(hex.toLatin1()));
}

QWidget *DiagnosticsTab::buildDevicePage()
{
    auto *page = new QWidget;
    auto *root = new QVBoxLayout(page);

    auto *buttons = new QHBoxLayout;
    m_ping = new QPushButton(tr("Ping and firmware version"), page);
    m_ping->setObjectName(u"pingButton"_s);
    buttons->addWidget(m_ping);
    buttons->addWidget(ui::plannedButton(tr("Reader chip version and self-test"), page));
    buttons->addStretch(1);
    root->addLayout(buttons);

    auto *kdfBox = new QGroupBox(tr("Derive Bambu keys from a UID (no tag needed)"), page);
    auto *kdfRow = new QHBoxLayout(kdfBox);
    m_kdfUid = new QLineEdit(kdfBox);
    m_kdfUid->setObjectName(u"kdfUid"_s);
    m_kdfUid->setPlaceholderText(tr("UID in hex, e.g. 4DD364F4"));
    m_kdf = new QPushButton(tr("Derive keys"), kdfBox);
    m_kdf->setObjectName(u"kdfButton"_s);
    kdfRow->addWidget(m_kdfUid, 1);
    kdfRow->addWidget(m_kdf);
    root->addWidget(kdfBox);

    m_deviceOut = ui::outputView(page);
    m_deviceOut->setObjectName(u"deviceOutput"_s);
    root->addWidget(m_deviceOut, 1);
    connect(m_ping, &QPushButton::clicked, this, &DiagnosticsTab::ping);
    connect(m_kdf, &QPushButton::clicked, this, &DiagnosticsTab::deriveBambuKeys);
    return page;
}

QWidget *DiagnosticsTab::buildConsolePage()
{
    auto *page = new QWidget;
    auto *root = new QVBoxLayout(page);
    auto *hint = new QLabel(tr("Sends JSON commands to the reader as they are and shows every "
                               "line in both directions (> sent, < received)."), page);
    hint->setWordWrap(true);
    root->addWidget(hint);
    m_consoleOut = ui::outputView(page);
    m_consoleOut->setObjectName(u"consoleOutput"_s);
    root->addWidget(m_consoleOut, 1);
    auto *row = new QHBoxLayout;
    m_consoleInput = new QLineEdit(page);
    m_consoleInput->setObjectName(u"consoleInput"_s);
    m_consoleInput->setPlaceholderText(u"{\"cmd\":\"ping\"}"_s);
    m_consoleSend = new QPushButton(tr("Send"), page);
    m_consoleSend->setObjectName(u"consoleSend"_s);
    row->addWidget(m_consoleInput, 1);
    row->addWidget(m_consoleSend);
    root->addLayout(row);
    connect(m_consoleSend, &QPushButton::clicked, this, &DiagnosticsTab::sendConsoleLine);
    connect(m_consoleInput, &QLineEdit::returnPressed, this, &DiagnosticsTab::sendConsoleLine);
    return page;
}

void DiagnosticsTab::tagInfo()
{
    if (const QString reason = m_connection->notReadyMessage();
        m_connection->isOpen() && !reason.isEmpty()) {
        m_analysisOut->appendPlainText(reason);
        return;
    }
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
    if (m_connection->startAction(ActionTagInfo, tr("Tag info"), cmd)) {
        m_waiting = ActionTagInfo;
        m_analysisOut->appendPlainText(tr("Identifying tag ..."));
    }
}

void DiagnosticsTab::showTagInfo(const QJsonObject &response)
{
    const tagid::Identity identity = tagid::fromResponse(response);
    for (const QString &line : tagreport::tagInfoLines(identity))
        m_analysisOut->appendPlainText(line);
    emit logMessage(tr("Tag info: %1").arg(tagid::describe(identity)));
}

void DiagnosticsTab::scanSectors()
{
    if (m_sectorScan->start()) {
        m_analysisOut->appendPlainText(tr("Scanning tag (checks read and write per sector, "
                                          "takes a few seconds) ..."));
    }
}

void DiagnosticsTab::onScanFinished(bool ok)
{
    const SectorScan::Result &r = m_sectorScan->result();
    if (ok)
        showScan(r.response);
    else if (!r.message.isEmpty())
        m_analysisOut->appendPlainText(tr("Error: %1").arg(r.message));
}

void DiagnosticsTab::ntagDetails()
{
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}};
    if (m_connection->startAction(ActionNtag, tr("NTAG details"), cmd)) {
        m_waiting = ActionNtag;
        m_analysisOut->appendPlainText(tr("Reading NTAG ..."));
    }
}

void DiagnosticsTab::ping()
{
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_PING)}};
    if (m_connection->startAction(ActionPing, tr("Ping"), cmd))
        m_waiting = ActionPing;
}

void DiagnosticsTab::deriveBambuKeys()
{
    static const QRegularExpression hexUid(u"^([0-9A-Fa-f]{2}){4,10}$"_s);
    const QString uid = m_kdfUid->text().trimmed().remove(u':').remove(u' ');
    if (!hexUid.match(uid).hasMatch()) {
        m_deviceOut->appendPlainText(tr("Invalid UID: enter 8 to 20 hex digits."));
        return;
    }
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::CmdBambuKeys},
                          {proto::str(SP_KEY_UID), uid.toUpper()}};
    if (m_connection->startAction(ActionKdf, tr("Derive Bambu keys"), cmd))
        m_waiting = ActionKdf;
}

void DiagnosticsTab::sendConsoleLine()
{
    const QByteArray line = m_consoleInput->text().trimmed().toUtf8();
    if (line.isEmpty())
        return;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        m_consoleOut->appendPlainText(tr("Not a JSON object: %1").arg(err.errorString()));
        return;
    }
    if (m_connection->sendRaw(line))
        m_consoleInput->clear();
}

void DiagnosticsTab::analyseTag()
{
    if (startAnalysis())
        m_analysisOut->appendPlainText(tr("Analysing tag (reads with the known keys, writes "
                                          "nothing) ..."));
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
            m_toolsOut->appendPlainText(error);
        return;
    }
    m_toolsOut->appendPlainText(tr("Analysing tag before the reset ..."));
}

void DiagnosticsTab::analyseFromLink()
{
    m_pages->setCurrentIndex(0);
    if (readyForLink())
        analyseTag();
}

void DiagnosticsTab::resetFromLink(const QString &uid)
{
    m_pages->setCurrentIndex(1);
    if (readyForLink())
        startReset(uid);
}

bool DiagnosticsTab::readyForLink()
{
    if (!m_connection->isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return false;
    }
    if (m_connection->isTaskRunning()) {
        emit logMessage(tr("Another action is still running (%1).").arg(m_connection->runningTask()));
        return false;
    }
    return true;
}

bool DiagnosticsTab::startAnalysis()
{
    if (m_analyzer->isRunning() || m_resetFlow->isRunning())
        return false;
    QString error;
    if (!m_analyzer->start(&error)) {
        if (!error.isEmpty() && m_connection->isOpen())
            m_analysisOut->appendPlainText(error);
        return false;
    }
    return true;
}

void DiagnosticsTab::onAnalysisFinished(bool ok, const QString &error)
{
    if (!ok) {
        m_analysisOut->appendPlainText(tr("Error: %1").arg(error));
        return;
    }
    const taganalysis::Report &report = m_analyzer->report();
    showAnalysis(m_analysisOut, report, tagreset::plan(report));
}

void DiagnosticsTab::showAnalysis(QPlainTextEdit *out, const taganalysis::Report &report,
                                  const tagreset::Plan &plan)
{
    const int first = out->document()->isEmpty() ? 0 : out->document()->blockCount();
    out->appendPlainText(taganalysis::describe(report, {tagreset::summary(plan)}).join(u'\n'));
    // Show the summary, not the end
    out->moveCursor(QTextCursor::End);
    out->setTextCursor(QTextCursor(out->document()->findBlockByNumber(first)));
    out->ensureCursorVisible();
    emit logMessage(tr("Tag analysis: %1, content %2.")
                        .arg(tagid::describe(report.identity),
                             taganalysis::contentName(report.content)));
}

void DiagnosticsTab::onResetFinished(bool ok)
{
    const TagResetFlow::Result &r = m_resetFlow->result();
    // Where each outcome is shown, as before
    if (ok || r.code == u"reset_failed"_s || r.code == u"tag_mismatch"_s) {
        m_toolsOut->appendPlainText(r.message);
        emit logMessage(r.message);
    } else if (r.code == u"not_possible"_s) {
        emit logMessage(r.message);
    } else if (r.code == u"failed"_s) {
        m_toolsOut->appendPlainText(tr("Error: %1").arg(r.message));
    } else {
        m_toolsOut->appendPlainText(r.message);
    }
}

void DiagnosticsTab::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId == m_waiting)
        m_waiting.clear();
    const QString status = response.value(proto::str(SP_KEY_STATUS)).toString();
    const bool error = status == proto::str(SP_ST_ERROR);
    const QString errorText = response.value(proto::str(SP_KEY_ERROR)).toString();

    if (actionId == ActionTagInfo) {
        if (error)
            m_analysisOut->appendPlainText(tr("Error: %1").arg(errorText));
        else
            showTagInfo(response);
    } else if (actionId == ActionNtag) {
        if (error)
            m_analysisOut->appendPlainText(tr("Error: %1").arg(errorText));
        else
            showNtag(response);
    } else if (actionId == ActionPing) {
        m_deviceOut->appendPlainText(
            error ? tr("Error: %1").arg(errorText)
                  : tr("Ping OK: %1, firmware v%2")
                        .arg(response.value(proto::str(SP_KEY_DEVICE)).toString(),
                             response.value(proto::str(SP_KEY_FW)).toVariant().toString()));
    } else if (actionId == ActionKdf) {
        if (error) {
            m_deviceOut->appendPlainText(tr("Error: %1").arg(errorText));
            return;
        }
        QStringList keys;
        for (const QJsonValue &k : response.value(proto::str(SP_KEY_KEYS)).toArray())
            keys << k.toString();
        for (const QString &line : tagreport::bambuKeyLines(
                 response.value(proto::str(SP_KEY_UID)).toString(), keys))
            m_deviceOut->appendPlainText(line);
    }
}

void DiagnosticsTab::showScan(const QJsonObject &response)
{
    for (const QString &line : tagreport::scanLines(response))
        m_analysisOut->appendPlainText(line);
    emit logMessage(tr("Sector scan finished: %1 of %2 sectors writable.")
                        .arg(tagreport::scanWritable(response))
                        .arg(response.value(proto::str(SP_KEY_SECTORS)).toArray().size()));
}

void DiagnosticsTab::showNtag(const QJsonObject &response)
{
    const ntag::TagInfo tag = ntag::fromResponse(response);
    if (!tag.isValid()) {
        m_analysisOut->appendPlainText(tr("Unexpected answer from the reader (NTAG data)."));
        return;
    }
    for (const QString &line : tagreport::ntagLines(tag))
        m_analysisOut->appendPlainText(line);
}

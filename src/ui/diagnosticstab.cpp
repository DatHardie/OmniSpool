#include "diagnosticstab.h"

#include "core/ndef.h"
#include "core/ntag.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/taganalyzer.h"
#include "core/tagidentity.h"
#include "uihelpers.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTabWidget>
#include <QTextBlock>
#include <QTextDocument>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {
const auto ActionTagInfo = "diag_taginfo"_L1;
const auto ActionScan = "diag_scan"_L1;
const auto ActionNtag = "diag_ntag"_L1;
const auto ActionPing = "diag_ping"_L1;
const auto ActionKdf = "diag_kdf"_L1;
}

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
    m_resetJob = new TagResetJob(m_connection, this);
    connect(m_resetJob, &TagResetJob::finished, this, &DiagnosticsTab::onResetFinished);

    for (QPushButton *b : {m_tagInfo, m_scan, m_ntag, m_ping, m_kdf, m_consoleSend, m_analyse,
                           m_reset})
        ui::needsReader(b, m_connection);
    connect(m_connection, &ReaderConnection::actionFinished,
            this, &DiagnosticsTab::onActionFinished);
    connect(m_connection, &ReaderConnection::lineSent, this, [this](const QByteArray &line) {
        m_consoleOut->appendPlainText(u"> "_s + QString::fromUtf8(line));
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
                               "Gen 4 GTU, GDM). The probes never write. Needs reader firmware "
                               "12 or newer."), page);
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

    m_toolsOut = ui::outputView(page);
    m_toolsOut->setObjectName(u"toolsOutput"_s);
    root->addWidget(m_toolsOut, 1);
    connect(m_reset, &QPushButton::clicked, this, &DiagnosticsTab::resetTag);
    return page;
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
    if (m_connection->isOpen() && !m_connection->readerInfo().isValid()) {
        m_analysisOut->appendPlainText(ReaderConnection::notIdentifiedMessage());
        return;
    }
    if (m_connection->isOpen() && !m_connection->readerInfo().supports(proto::str(SP_CMD_SELECT))) {
        m_analysisOut->appendPlainText(tr("The reader firmware cannot identify tags yet; "
                                          "firmware 12 and newer can."));
        return;
    }
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
    if (m_connection->startAction(ActionTagInfo, tr("Tag info"), cmd))
        m_analysisOut->appendPlainText(tr("Identifying tag ..."));
}

void DiagnosticsTab::showTagInfo(const QJsonObject &response)
{
    const tagid::Identity identity = tagid::fromResponse(response);
    m_analysisOut->appendPlainText(tagid::describe(identity));
    for (const QString &line : tagid::magicDescriptions(identity))
        m_analysisOut->appendPlainText(u"  "_s + line);
    m_analysisOut->appendPlainText(tr("Modes:"));
    for (const tagid::ModeFit &fit : tagid::modes(identity)) {
        //: %1 = mode, %2 = possible or not, %3 = note
        m_analysisOut->appendPlainText(tr("  %1: %2 (%3)")
                                           .arg(tagid::modeName(fit.mode),
                                                fit.possible ? tr("possible") : tr("not possible"),
                                                fit.note));
    }
    emit logMessage(tr("Tag info: %1").arg(tagid::describe(identity)));
}

void DiagnosticsTab::scanSectors()
{
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SCAN)}};
    if (m_connection->startAction(ActionScan, tr("Sector scan"), cmd)) {
        m_analysisOut->appendPlainText(tr("Scanning tag (checks read and write per sector, "
                                          "takes a few seconds) ..."));
    }
}

void DiagnosticsTab::ntagDetails()
{
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}};
    if (m_connection->startAction(ActionNtag, tr("NTAG details"), cmd))
        m_analysisOut->appendPlainText(tr("Reading NTAG ..."));
}

void DiagnosticsTab::ping()
{
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_PING)}};
    m_connection->startAction(ActionPing, tr("Ping"), cmd);
}

void DiagnosticsTab::deriveBambuKeys()
{
    static const QRegularExpression hexUid(u"^([0-9A-Fa-f]{2}){4,10}$"_s);
    const QString uid = m_kdfUid->text().trimmed().remove(u':').remove(u' ');
    if (!hexUid.match(uid).hasMatch()) {
        m_deviceOut->appendPlainText(tr("Invalid UID: enter 8 to 20 hex digits."));
        return;
    }
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_BAMBU_KDF)},
                          {proto::str(SP_KEY_UID), uid.toUpper()}};
    m_connection->startAction(ActionKdf, tr("Derive Bambu keys"), cmd);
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
    if (startAnalysis(false))
        m_analysisOut->appendPlainText(tr("Analysing tag (reads with the known keys, writes "
                                          "nothing) ..."));
}

void DiagnosticsTab::resetTag()
{
    startReset({});
}

void DiagnosticsTab::startReset(const QString &uid)
{
    const QString previous = m_expectedUid;
    m_expectedUid = uid;
    if (startAnalysis(true))
        m_toolsOut->appendPlainText(tr("Analysing tag before the reset ..."));
    else
        m_expectedUid = previous; // belongs to a running analysis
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
    const ProcessTracker *p = m_connection->processes();
    if (m_connection->isBusy() || p->isActive()) {
        emit logMessage(tr("Another action is still running (%1).")
                            .arg(p->isActive() ? p->name() : m_connection->currentAction()));
        return false;
    }
    return true;
}

bool DiagnosticsTab::startAnalysis(bool forReset)
{
    if (m_analyzer->isRunning() || m_resetJob->isRunning())
        return false;
    QPlainTextEdit *out = forReset ? m_toolsOut : m_analysisOut;
    QString error;
    m_analysisForReset = forReset;
    if (!m_analyzer->start(&error)) {
        if (!error.isEmpty() && m_connection->isOpen())
            out->appendPlainText(error);
        return false;
    }
    return true;
}

void DiagnosticsTab::onAnalysisFinished(bool ok, const QString &error)
{
    QPlainTextEdit *out = m_analysisForReset ? m_toolsOut : m_analysisOut;
    if (!ok) {
        out->appendPlainText(tr("Error: %1").arg(error));
        return;
    }
    const taganalysis::Report &report = m_analyzer->report();
    const tagreset::Plan plan = tagreset::plan(report);
    const int first = out->document()->isEmpty() ? 0 : out->document()->blockCount();
    out->appendPlainText(taganalysis::describe(report, {tagreset::summary(plan)}).join(u'\n'));
    // Show the summary, not the end
    out->moveCursor(QTextCursor::End);
    out->setTextCursor(QTextCursor(out->document()->findBlockByNumber(first)));
    out->ensureCursorVisible();
    emit logMessage(tr("Tag analysis: %1, content %2.")
                        .arg(tagid::describe(report.identity),
                             taganalysis::contentName(report.content)));
    if (!m_analysisForReset)
        return;
    if (!m_expectedUid.isEmpty() && report.identity.uid != m_expectedUid) {
        //: %1 = UID on the reader, %2 = UID of the hint
        const QString text = tr("Tag %1 is on the reader, but the hint was for tag %2; nothing "
                                "was reset.")
                                 .arg(report.identity.uid, m_expectedUid);
        out->appendPlainText(text);
        emit logMessage(text);
        return;
    }
    if (!plan.possible()) {
        emit logMessage(tr("Reset not possible: %1").arg(plan.blockers.join(u' ')));
        return;
    }
    m_resetUid = report.identity.uid;
    if (!confirmReset(plan)) {
        out->appendPlainText(tr("Reset cancelled; the tag was not changed."));
        return;
    }
    QString startError;
    if (!m_resetJob->start(plan, &startError)) {
        out->appendPlainText(startError);
        return;
    }
    out->appendPlainText(tr("Resetting tag %1 ...").arg(m_resetUid));
}

bool DiagnosticsTab::confirmReset(const tagreset::Plan &plan)
{
    QMessageBox box(QMessageBox::Warning, tr("Reset tag"), QString(), QMessageBox::Cancel, this);
    QPushButton *reset = box.addButton(tr("Reset"), QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    QStringList keeps;
    for (const QString &k : plan.keeps)
        keeps << u"- "_s + k;
    //: %1 = UID, %2 = what is written, %3 = what stays
    box.setText(tr("Reset tag %1?\n\n%2\n\nStays:\n%3")
                    .arg(m_resetUid, plan.steps.join(u'\n'), keeps.join(u'\n')));
    if (plan.strongConfirm) {
        auto *check = new QCheckBox(tr("I know what I am doing and want to erase this tag."),
                                    &box);
        box.setCheckBox(check);
        reset->setEnabled(false);
        connect(check, &QCheckBox::toggled, reset, &QPushButton::setEnabled);
    }
    box.exec();
    return box.clickedButton() == reset;
}

void DiagnosticsTab::onResetFinished(bool ok, const QString &error)
{
    const QString text = ok ? tr("Tag %1 reset.").arg(m_resetUid)
                            : tr("Reset of tag %1 stopped: %2 Place the tag again and repeat "
                                 "the reset to continue.")
                                  .arg(m_resetUid, error);
    m_toolsOut->appendPlainText(text);
    emit logMessage(text);
}

void DiagnosticsTab::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    const QString status = response.value(proto::str(SP_KEY_STATUS)).toString();
    const bool error = status == proto::str(SP_ST_ERROR);
    const QString errorText = response.value(proto::str(SP_KEY_ERROR)).toString();

    if (actionId == ActionTagInfo) {
        if (error)
            m_analysisOut->appendPlainText(tr("Error: %1").arg(errorText));
        else
            showTagInfo(response);
    } else if (actionId == ActionScan) {
        if (error)
            m_analysisOut->appendPlainText(tr("Error: %1").arg(errorText));
        else
            showScan(response);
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
        m_deviceOut->appendPlainText(tr("Bambu keys (key A) for UID %1:")
                                         .arg(response.value(proto::str(SP_KEY_UID)).toString()));
        const QJsonArray keys = response.value(proto::str(SP_KEY_KEYS)).toArray();
        for (qsizetype i = 0; i < keys.size(); ++i) {
            m_deviceOut->appendPlainText(tr("  Sector %1: %2")
                                             .arg(i, 2, 10, QLatin1Char(' '))
                                             .arg(keys.at(i).toString()));
        }
    }
}

void DiagnosticsTab::showScan(const QJsonObject &response)
{
    m_analysisOut->appendPlainText(tr("Scan of tag UID %1, type %2:")
                                       .arg(response.value(proto::str(SP_KEY_UID)).toString(),
                                            response.value(proto::str(SP_KEY_TYPE)).toString()));
    const QJsonArray sectors = response.value(proto::str(SP_KEY_SECTORS)).toArray();
    int writable = 0;
    for (const QJsonValue &v : sectors) {
        const QJsonObject s = v.toObject();
        const bool canWrite = s.value(proto::str(SP_KEY_WRITE)).toBool();
        if (canWrite)
            ++writable;
        m_analysisOut->appendPlainText(
            tr("  Sector %1: key %2 (%3), read: %4, write: %5")
                .arg(s.value(proto::str(SP_KEY_SECTOR)).toInt(), 2, 10, QLatin1Char(' '))
                .arg(s.value(proto::str(SP_KEY_KEY)).toString(), 12, QLatin1Char(' '))
                .arg(s.value(proto::str(SP_KEY_SLOT)).toString(),
                     s.value(proto::str(SP_KEY_READ)).toBool() ? tr("yes") : tr("NO"),
                     canWrite ? tr("yes") : tr("NO")));
    }
    m_analysisOut->appendPlainText(tr("%1 of %2 sectors writable.")
                                       .arg(writable)
                                       .arg(sectors.size()));
    emit logMessage(tr("Sector scan finished: %1 of %2 sectors writable.")
                        .arg(writable)
                        .arg(sectors.size()));
}

void DiagnosticsTab::showNtag(const QJsonObject &response)
{
    const ntag::TagInfo tag = ntag::fromResponse(response);
    if (!tag.isValid()) {
        m_analysisOut->appendPlainText(tr("Unexpected answer from the reader (NTAG data)."));
        return;
    }
    const auto hex = [](const QByteArray &b) { return QString::fromLatin1(b.toHex(' ').toUpper()); };
    m_analysisOut->appendPlainText(ntag::describe(tag));
    m_analysisOut->appendPlainText(tr("  Capability container: %1").arg(hex(tag.cc)));
    m_analysisOut->appendPlainText(tr("  Lock bytes (static, dynamic): %1").arg(hex(tag.lock)));
    //: ACCESS byte bits of the NTAG configuration (datasheet table 10)
    m_analysisOut->appendPlainText(tr("  AUTH0 %1, ACCESS %2 (PROT %3, CFGLCK %4, AUTHLIM %5)")
                                       .arg(tag.auth0)
                                       .arg(tag.access, 2, 16, QLatin1Char('0'))
                                       .arg((tag.access >> 7) & 1)
                                       .arg((tag.access >> 6) & 1)
                                       .arg(tag.access & 7));
    bool found = false;
    const QByteArray message = ndef::findTlvMessage(tag.data, &found);
    bool ok = false;
    const QList<ndef::Record> records = ndef::decodeMessage(message, &ok);
    if (!found)
        m_analysisOut->appendPlainText(tr("  No NDEF message."));
    else if (!ok)
        m_analysisOut->appendPlainText(tr("  NDEF message (%1 bytes) is empty or damaged.")
                                           .arg(message.size()));
    for (const ndef::Record &r : records) {
        m_analysisOut->appendPlainText(tr("  NDEF record: TNF %1, type \"%2\", %3 bytes")
                                           .arg(r.tnf)
                                           .arg(QString::fromUtf8(r.type))
                                           .arg(r.payload.size()));
    }
    // Speicher seitenweise, ab Seite 4
    for (qsizetype i = 0; i + 4 <= tag.data.size(); i += 16) {
        m_analysisOut->appendPlainText(u"  %1: %2"_s.arg(4 + i / 4, 3)
                                           .arg(hex(tag.data.mid(i, 16))));
    }
}

#include "core/corebridge.h"
#include "core/readerconnection.h"
#include "core/secretbackend.h"
#include "core/spoolmanclient.h"
#include "core/spoolmanlink.h"
#include "core/spoolmantransfer.h"
#include "fakentag.h"
#include "fakeserial.h"
#include "fakespoolman.h"
#include "loopbackdevice.h"
#include "ui/locationdialog.h"
#include "ui/newspooldialog.h"
#include "ui/spoolcard.h"
#include "ui/spoolmantab.h"
#include "ui/weighdialog.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHash>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QQueue>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTableWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include <algorithm>
#include <functional>
#include <tuple>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

const auto Uid = "04A1B2C3D4E5F6"_L1;
const QByteArray Info027 = R"({"version":"0.27.1","debug_mode":false})"_ba;
const QByteArray ReadyWithSelect =
    R"({"status":"ready","device":"T","fw":32,"proto":16,"cmds":["ping","select"]})"_ba;

// Reads whole tags
const QByteArray ReadyForTags = R"({"status":"ready","device":"T","fw":33,"proto":)"
    + QByteArray::number(SP_PROTOCOL_VERSION) + R"(,"cmds":["ping","select","ntagread","ntagwrite","raw"],)"
      R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"]}],)"
      R"("maxline":8192,"maxdata":8192})";

// Two spools; the second is archived
const QByteArray SpoolList = R"([
 {"id":5,"registered":"2026-01-01T00:00:00Z",
  "filament":{"id":2,"name":"Test PLA","material":"PLA","color_hex":"FF8800",
              "vendor":{"id":1,"name":"Vendor A"}},
  "remaining_weight":742.5,"archived":false,"extra":{},
  "tags":[{"uid":"04A1B2C3D4E5F6","format":"ntag","added":"2026-01-02T00:00:00Z"}]},
 {"id":6,"filament":{"id":3,"name":"Test Silk","multi_color_hexes":"FF0000,00FF00"},
  "archived":true,"extra":{},"tags":[]}
])"_ba;

// Two have a tag, two a location
const QByteArray Shelves = R"([
 {"id":13,"location":"Shelf 1","last_used":"2026-12-28T12:00:00Z","remaining_weight":640,
  "filament":{"id":2,"name":"Jungle Green","material":"PETG","vendor":{"id":1,"name":"Acme"}},
  "tags":[{"uid":"04A1B2C3D4E513"}]},
 {"id":14,"remaining_weight":1000,"tags":null,
  "filament":{"id":3,"name":"Orange","material":"ABS","vendor":{"id":2,"name":"Zeta"}}},
 {"id":17,"location":"Shelf 2","last_used":"2026-12-30T12:00:00Z","remaining_weight":215,
  "filament":{"id":4,"name":"Chalky Blue","material":"PETG","vendor":{"id":1,"name":"Acme"}},
  "tags":[{"uid":"04A1B2C3D4E517"}]},
 {"id":18,"archived":true,"remaining_weight":870,
  "filament":{"id":5,"name":"Mango Yellow","material":"ABS","vendor":{"id":1,"name":"Acme"}}}
])"_ba;
const QByteArray Places = "{\"value\":\"[\\\"Dry box\\\"]\"}"_ba; // moc: not raw

// Of the same filament
const QByteArray Twins = R"([
 {"id":21,"remaining_weight":500,
  "filament":{"id":2,"name":"Sky","material":"PLA","vendor":{"id":1,"name":"Acme"}}},
 {"id":22,"remaining_weight":500,
  "filament":{"id":2,"name":"Sky","material":"PLA","vendor":{"id":1,"name":"Acme"}}}
])"_ba;

// Linked filament first, unrelated one second
const QByteArray FilamentList = R"([
 {"id":7,"registered":"2026-01-01T00:00:00Z","name":"Test Silk","material":"PLA",
  "vendor":{"id":1,"name":"Vendor A"},"density":1.24,"diameter":1.75,"extra":{},
  "tags":[{"uid":"04:a1:b2:c3:d4:e5:f6","added":"2026-01-02T00:00:00Z"}]},
 {"id":8,"density":1.24,"diameter":1.75,"extra":{},"tags":[{"uid":"AABB"}]}
])"_ba;

// Without a tag, one of greenTag()'s filament
const QByteArray Rolls = R"([
 {"id":30,"remaining_weight":640,"tags":[],
  "filament":{"id":2,"name":"Jungle Green","material":"PETG","weight":1000,"vendor":{"id":1,"name":"Acme"}}},
 {"id":31,"remaining_weight":215,"tags":[],
  "filament":{"id":3,"name":"Orange","material":"ABS","weight":750,"vendor":{"id":2,"name":"Zeta"}}}
])"_ba;
const QByteArray Green = R"({"id":2,"name":"Jungle Green","material":"PETG","color_hex":"1B7A3E","weight":1000,
  "diameter":1.75,"density":1.27,"vendor":{"id":1,"name":"Acme"}})"_ba;
// None fits greenTag()
const QByteArray Others = R"({"id":3,"name":"Orange","material":"ABS","color_hex":"FF6600","weight":750,
  "diameter":1.75,"density":1.04,"vendor":{"id":2,"name":"Zeta"}},
 {"id":4,"name":"Chalky Blue","material":"PETG","color_hex":"5B7FA6","weight":1000,
  "diameter":1.75,"density":1.27,"vendor":{"id":1,"name":"Acme"}})"_ba;

QByteArray listOf(const QByteArrayList &entries)
{
    return '[' + entries.join(',') + ']';
}

// Rolls and the one just created
QByteArray rollsWith(int id, const QByteArray &tags)
{
    const QByteArray made = "{\"id\":" + QByteArray::number(id) + ",\"initial_weight\":1000,\"filament\":" + Green
        + ",\"tags\":" + tags + '}';
    return Rolls.chopped(1) + ',' + made + ']';
}

FakeNtag greenTag()
{
    OpenSpoolData d;
    d.brand = u"Acme"_s;
    d.type = d.material = u"PETG"_s;
    d.colorName = u"Jungle Green"_s;
    d.colorHex = u"1B7A3E"_s;
    d.minTemp = 230;
    d.maxTemp = 250;
    d.weight = u"1000"_s;
    d.diameter = u"1.75"_s;
    const QByteArray content = ndef::wrapTlv(openspool::toNdefMessage(d));
    FakeNtag tag(u"NTAG215"_s);
    tag.data.replace(0, content.size(), content);
    return tag;
}

using Flow = osc::spoolman::Flow;
using Response = osc::spoolman::Response;
using osc::spoolman::Choice;

Response answered(int status, const char *body = "")
{
    return {Response::Kind::Answer, status, body, {}, {}};
}

} // namespace

// One core job at a time through SpoolmanClient
class SpoolmanJobs : public SpoolmanClient
{
    Q_OBJECT

public:
    using Error = osc::spoolman::Error;
    struct Result
    {
        Error error = Error::None;
        int httpStatus = 0;
        QString message;
        Holder holder;
        bool ok() const { return error == Error::None; }
    };
    using Done = std::function<void(const Result &result)>;
    using InfoDone = std::function<void(const Result &result, const QString &version)>;
    using SpoolsDone = std::function<void(const Result &result, const QList<SpoolmanSpool> &spools)>;
    using FilamentsDone = std::function<void(const Result &result, const QList<SpoolmanFilament> &filaments)>;

    static bool versionAtLeast(const QString &version, int major, int minor, int patch)
    {
        return osc::spoolman::versionAtLeast(corebridge::toStd(version), major, minor, patch);
    }
    static QList<SpoolmanSpool> parseSpools(const QByteArray &json, bool *ok)
    {
        std::vector<osc::spoolman::Spool> spools;
        *ok = parser().spools(corebridge::toBytes(json), &spools);
        return fromCore(spools);
    }
    static QList<SpoolmanFilament> parseFilaments(const QByteArray &json, bool *ok)
    {
        std::vector<osc::spoolman::Filament> filaments;
        *ok = parser().filaments(corebridge::toBytes(json), &filaments);
        return fromCore(filaments);
    }

    void checkServer(InfoDone done);
    void fetchSpools(bool withArchived, SpoolsDone done);
    void findSpoolsByTag(const QString &uid, SpoolsDone done);
    void findFilamentsByTag(const QString &uid, FilamentsDone done);
    void linkTag(int spoolId, const QString &uid, const QString &format, Done done);
    void moveTag(const Holder &from, int spoolId, const QString &uid, const QString &format, Done done);
    void unlinkTags(int spoolId, const QStringList &uids, Done done);

signals:
    void logMessage(const QString &text);

private:
    using Job = osc::spoolman::Job;

    void run(const std::shared_ptr<Job> &job, const Job::Next &next, const Done &done);
};

void SpoolmanJobs::run(const std::shared_ptr<Job> &job, const Job::Next &next, const Done &done)
{
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    if (next.finished) {
        const osc::spoolman::Result &r = job->result();
        done({r.error, r.httpStatus, corebridge::toQString(r.message), r.holder});
        return;
    }
    exchange(next.request, [this, job, done](const osc::spoolman::Response &response) {
        run(job, job->answered(response), done);
    });
}

void SpoolmanJobs::checkServer(InfoDone done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->check(), [job, done](const Result &r) { done(r, corebridge::fromStd(job->version())); });
}

void SpoolmanJobs::fetchSpools(bool withArchived, SpoolsDone done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->fetchSpools(withArchived), [job, done](const Result &r) { done(r, fromCore(job->spools())); });
}

void SpoolmanJobs::findSpoolsByTag(const QString &uid, SpoolsDone done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->findSpools(corebridge::toStd(uid)),
        [job, done](const Result &r) { done(r, fromCore(job->spools())); });
}

void SpoolmanJobs::findFilamentsByTag(const QString &uid, FilamentsDone done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->findFilaments(corebridge::toStd(uid)),
        [job, done](const Result &r) { done(r, fromCore(job->filaments())); });
}

void SpoolmanJobs::linkTag(int spoolId, const QString &uid, const QString &format, Done done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->link(spoolId, corebridge::toStd(uid), corebridge::toStd(format)), done);
}

void SpoolmanJobs::moveTag(const Holder &from, int spoolId, const QString &uid,
                             const QString &format, Done done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->move(from, spoolId, corebridge::toStd(uid), corebridge::toStd(format)), done);
}

void SpoolmanJobs::unlinkTags(int spoolId, const QStringList &uids, Done done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->unlink(spoolId, corebridge::toStrings(uids)), done);
}

class TestSpoolman : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void versionAtLeast_data();
    void versionAtLeast();
    void supportsTags();
    void serverUrl_data();
    void serverUrl();
    void serverUrlHidesPassword();
    void deviceServer_data();
    void deviceServer();
    void deviceProblem();
    void serverOrigin();
    void flowOrder();
    void flowUnlink();
    void loginStep();
    void noCredentials();
    void flowAgain();
    void flowWeigh_data();
    void flowWeigh();
    void flowWeighFails();
    void flowRetire_data();
    void flowRetire();
    void flowRetireFails();
    void flowWeighNoReel();
    void flowWeighOfFilament();
    void weighProblem();
    void emptySpoolOfMaker();
    void normalizeUid_data();
    void normalizeUid();
    void parseSpools();
    void parseSpoolsInvalid_data();
    void parseSpoolsInvalid();
    void parseFilaments();
    void parseFilamentsInvalid_data();
    void parseFilamentsInvalid();
    void lastUsed_data();
    void lastUsed();
    void location_data();
    void location();
    void sortSpools_data();
    void sortSpools();
    void sortKeepsSpools();
    void orders();
    void nothingText();
    void knownLocations();
    void flowScan_data();
    void flowScan();
    void flowScanInvalid_data();
    void flowScanInvalid();
    void flowScanFails();
    void flowLocations_data();
    void flowLocations();
    void flowLocationsFails();
    void flowRelocate_data();
    void flowRelocate();
    void flowRelocateFails();
    void linkLocations();

    void checkServer();
    void basePath();
    void fetchSpools();
    void fetchArchived();
    void linkTooOld_data();
    void linkTooOld();
    void moveTooOld_data();
    void moveTooOld();
    void linkCreated();
    void linkWithFormat();
    void linkConflictSpool();
    void linkConflictFilament();
    void linkConflictWithoutHolder();
    void linkInvalidInput();
    void moveFromSpool();
    void moveFromFilament();
    void moveUnlinkFails();
    void moveLinkFails();
    void unlink();
    void unlinkNotFound();
    void findByTag();
    void findInvalidUid();
    void findFilamentByTag();
    void findFilamentInvalid();
    void basicAuth_data();
    void basicAuth();
    void noAuthWithoutUser();
    void wrongPassword();
    void malformedJson_data();
    void malformedJson();
    void httpError_data();
    void httpError();
    void redirectNotFollowed();
    void connectionRefused();
    void timeout();
    void answerTooLong();
    void noServer();

    void tabButtonsNeedReader();
    void tabNeedsFirmware();
    void tabSearch();
    void tabWithoutTag();
    void tabWithoutTagLink();
    void tabWithoutTagFind();
    void tabOrder();
    void tabOrderStored();
    void tabLocation();
    void tabLocationFails();
    void locationDialog();
    void fullWeight_data();
    void fullWeight();
    void tabReadUidInvalid();
    void tabServerVersion();
    void tabLinkNeedsNewServer();
    void tabUnlinkNeedsNewServer();
    void tabLinkAndRefresh();
    void tabMoveAfterConflict();
    void tabMoveDeclined();
    void tabMarkLink();
    void tabMarkNoTag();
    void tabMarkUnlink();
    void tabMarkChangeFails();
    void tabMarkGoes();
    void tabWrittenNotLinked();
    void tabUnlink();
    void tabUnlinkNotLinked();
    void tabUnlinkFilament();
    void tabUnlinkDeclined();
    void tabUnlinkUnreachable();
    void tabUnlinkWithoutReader();
    void tabChecksAddressFirst();
    void tabFindWhileBusy();
    void tabFindSpool();
    void tabFindArchived();
    void tabFindFilament();
    void tabWeigh();
    void tabRetire();
    void weighDialog();
    void tabNewSpoolButton();
    void tabNewSpoolUnread();
    void tabNewSpool();
    void tabNewSpoolUnknown();
    void tabNewSpoolSecondTag();
    void tabNewSpoolUsed();
    void tabNewSpoolWithoutList();
    void tabNewSpoolChosenMeanwhile();
    void newSpoolKeys();
    void tabNewSpoolLinks();
    void tabNewSpoolOther();
    void tabNewSpoolOwner();
    void tabNewSpoolTryAgain();
    void tabNewSpoolOtherServer();
    void tabNewSpoolCancel();
    void newSpoolDialog();
    void tabFindNothing();
    void tabPlainHttpWarning();
    void tabPasswordStaysWithServer();
    void passwordServer_data();
    void passwordServer();
    void tabHttpsWithoutWarning();
    void tabRejectsUrlWithPassword();
    void tabSendButton();
    void tabSend();
    void tabSendFails();
    void tabSendUnplugged();
    void sendUnreadablePassword();
    void sendLosesReader_data();
    void sendLosesReader();

private:
    static bool logContains(const QSignalSpy &spy, const QString &text);
    static void answerNextDialog(QMessageBox::StandardButton button, const QString &text = {});
    SpoolmanJobs::Result linkAndWait(int spoolId, const QString &uid, const QString &format = {});
    void attachReader(const QByteArray &readyLine);
    // Clicks button; the reader answers with uid
    void readInTab(SpoolmanTab *tab, const QString &button, const QByteArray &uid = "04A1B2C3D4E5F6");
    void loadListInTab(SpoolmanTab *tab);
    // Loads this list, from the same server
    void showInTab(SpoolmanTab *tab, const QByteArray &list);
    // Numbers of the rows, top to bottom
    static QStringList inView(SpoolmanTab *tab);
    static QString chosenIn(SpoolmanTab *tab);
    static ui::Outcome markIn(SpoolmanTab *tab);
    // Clicks "New spool"; the reader reads this tag
    void readForNew(SpoolmanTab *tab, FakeNtag tag);
    // The same with greenTag() and these answers
    NewSpoolDialog *offerInTab(SpoolmanTab *tab, const QByteArrayList &answers);
    // "*" marks the chosen one
    static QStringList rowsIn(const NewSpoolDialog *dialog);
    static QString noteIn(const NewSpoolDialog *dialog);

    QTemporaryDir m_settingsDir;
    FakeSpoolman *m_fake = nullptr;
    SpoolmanJobs *m_client = nullptr;
    ReaderConnection *m_reader = nullptr;
    LoopbackDevice *m_device = nullptr;
};

bool TestSpoolman::logContains(const QSignalSpy &spy, const QString &text)
{
    for (const QList<QVariant> &args : spy) {
        if (args.at(0).toString().contains(text))
            return true;
    }
    return false;
}

void TestSpoolman::answerNextDialog(QMessageBox::StandardButton button, const QString &text)
{
    // Poll until the modal question appears
    auto *timer = new QTimer(qApp);
    timer->setInterval(20);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, button, text] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        timer->stop();
        timer->deleteLater();
        QVERIFY2(box->text().startsWith(text), qPrintable(box->text()));
        box->button(button)->click();
    });
    timer->start();
}

// Answers every message box, counts them
class DialogGuard
{
public:
    explicit DialogGuard(QMessageBox::StandardButton button)
    {
        m_timer.setInterval(20);
        QObject::connect(&m_timer, &QTimer::timeout, &m_timer, [this, button] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box || !box->isVisible())
                return;
            ++count;
            text = box->text();
            box->button(button)->click();
        });
        m_timer.start();
    }
    int count = 0;
    QString text; // of the last one

private:
    QTimer m_timer;
};

SpoolmanJobs::Result TestSpoolman::linkAndWait(int spoolId, const QString &uid,
                                                  const QString &format)
{
    SpoolmanJobs::Result result;
    result.message = u"no answer"_s;
    bool done = false;
    m_client->linkTag(spoolId, uid, format, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    if (!QTest::qWaitFor([&] { return done; }, 5000))
        result.error = SpoolmanJobs::Error::Timeout;
    return result;
}

void TestSpoolman::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    // Never touch the real keychain
    qputenv("OMNISPOOL_NO_KEYCHAIN", "1");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"SpoolmanTest"_s);
}

void TestSpoolman::init()
{
    QSettings().clear();
    m_fake = new FakeSpoolman;
    QVERIFY(m_fake->isListening());
    m_client = new SpoolmanJobs;
    QVERIFY(m_client->setServer(m_fake->url()));
    m_reader = new ReaderConnection;
}

void TestSpoolman::cleanup()
{
    delete m_client;
    m_client = nullptr;
    delete m_reader;
    m_reader = nullptr;
    m_device = nullptr;
    delete m_fake;
    m_fake = nullptr;
}

// ---------------------------------------------------------------------------
// Static helpers
// ---------------------------------------------------------------------------
void TestSpoolman::versionAtLeast_data()
{
    QTest::addColumn<QString>("version");
    QTest::addColumn<bool>("expected");
    QTest::newRow("minimum") << u"0.27.0"_s << true;
    QTest::newRow("patch newer") << u"0.27.1"_s << true;
    QTest::newRow("minor newer") << u"0.28.0"_s << true;
    QTest::newRow("major newer") << u"1.0.0"_s << true;
    QTest::newRow("two parts") << u"0.27"_s << true;
    QTest::newRow("v prefix") << u"v0.27.0"_s << true;
    QTest::newRow("spaces") << u" 0.27.0 "_s << true;
    QTest::newRow("build metadata") << u"0.27.0+abc"_s << true;
    QTest::newRow("newer pre-release") << u"0.27.1-dev"_s << true;
    QTest::newRow("newer dev, dotted") << u"0.28.0.dev0"_s << true;
    QTest::newRow("older patch") << u"0.26.1"_s << false;
    QTest::newRow("older minor") << u"0.9.9"_s << false;
    QTest::newRow("pre-release of minimum") << u"0.27.0-dev"_s << false;
    QTest::newRow("dev of minimum") << u"0.27.0.dev0"_s << false;
    QTest::newRow("unknown") << u"unknown"_s << false;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("double dot") << u"0..27"_s << false;
    QTest::newRow("negative") << u"-1.0.0"_s << false;
    QTest::newRow("overflow") << u"99999999999.0.0"_s << false;
}

void TestSpoolman::versionAtLeast()
{
    QFETCH(QString, version);
    QFETCH(bool, expected);
    QCOMPARE(SpoolmanJobs::versionAtLeast(version, 0, 27, 0), expected);
}

void TestSpoolman::supportsTags()
{
    QVERIFY(SpoolmanClient::supportsTags(u"0.27.0"_s));
    QVERIFY(!SpoolmanClient::supportsTags(u"0.26.1"_s));
    QVERIFY(!SpoolmanClient::supportsTags(u"unknown"_s));
    QCOMPARE(SpoolmanClient::minimumVersion(), u"0.27.0"_s);
}

void TestSpoolman::serverUrl_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("expected"); // empty = invalid
    QTest::newRow("host and port") << u"http://spoolman.local:7912"_s
                                   << u"http://spoolman.local:7912"_s;
    QTest::newRow("trailing slash") << u"http://spoolman.local:7912/"_s
                                    << u"http://spoolman.local:7912"_s;
    QTest::newRow("base path") << u"  https://example.org/spoolman//  "_s
                               << u"https://example.org/spoolman"_s;
    QTest::newRow("upper-case scheme") << u"HTTP://10.0.0.2"_s << u"http://10.0.0.2"_s;
    QTest::newRow("ipv6") << u"http://[::1]:7912"_s << u"http://[::1]:7912"_s;
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("no scheme") << u"spoolman.local:7912"_s << QString();
    QTest::newRow("ftp") << u"ftp://spoolman.local"_s << QString();
    QTest::newRow("no host") << u"http://"_s << QString();
    QTest::newRow("user info") << u"http://user:pw@spoolman.local"_s << QString();
    QTest::newRow("query") << u"http://spoolman.local/?a=1"_s << QString();
    QTest::newRow("fragment") << u"http://spoolman.local/#x"_s << QString();
    QTest::newRow("umlaut") << u"http://m\u00fcller.de"_s << u"http://m\u00fcller.de"_s;
    QTest::newRow("percent path") << u"http://h/%41"_s << u"http://h/A"_s;
    QTest::newRow("empty user info") << u"http://@h"_s << QString();
    QTest::newRow("user info, bad host") << u"http://user:pw@a b"_s << QString();
}

void TestSpoolman::serverUrl()
{
    QFETCH(QString, text);
    QFETCH(QString, expected);
    QString error;
    const QUrl url = SpoolmanClient::serverUrl(text, &error);
    QCOMPARE(url.toString(), expected);
    QCOMPARE(error.isEmpty(), !expected.isEmpty());
}

void TestSpoolman::serverUrlHidesPassword()
{
    QString error;
    QVERIFY(!m_client->setServer(u"http://alice:topsecret@spoolman.local"_s, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!error.contains(u"topsecret"_s));
    QVERIFY(!m_client->setServer(u"ftp://alice:topsecret@spoolman.local"_s, &error));
    QVERIFY(!error.contains(u"topsecret"_s));
}

// Same address as in the app, or refused
void TestSpoolman::deviceServer_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("expected"); // empty = refused
    for (const auto &[text, expected] : std::initializer_list<std::pair<QString, QString>>{
             {u"http://spoolman.local:7912"_s, u"http://spoolman.local:7912"_s},
             {u"http://spoolman.local:7912/"_s, u"http://spoolman.local:7912"_s},
             {u"  https://Example.org/Spool_man//  "_s, u"https://example.org/Spool_man"_s},
             {u"HTTP://10.0.0.2"_s, u"http://10.0.0.2"_s},
             {u"http://my_host"_s, u"http://my_host"_s},
             {u"http://a.1b:1"_s, u"http://a.1b:1"_s},
             {u"http://h:65535/a/b"_s, u"http://h:65535/a/b"_s},
             {QString(), {}},
             {u"   "_s, {}},
             {u"spoolman.local:7912"_s, {}},
             {u"ftp://spoolman.local"_s, {}},
             {u"httpx://spoolman.local"_s, {}},
             {u"http:/spoolman.local"_s, {}},
             {u"http://"_s, {}},
             {u"http://:7912"_s, {}},
             {u"http://user:pw@spoolman.local"_s, {}},
             {u"http://spoolman.local/?a=1"_s, {}},
             {u"http://spoolman.local?a=1"_s, {}},
             {u"http://spoolman.local/#x"_s, {}},
             {u"http://h:0"_s, {}},
             {u"http://h:65536"_s, {}},
             {u"http://h:"_s, {}},
             {u"http://h:80:81"_s, {}},
             {u"http://h:8a"_s, {}},
             {u"http://h:+8"_s, {}},
             {u"http://a..b"_s, {}},
             {u"http://a."_s, {}},
             {u"http://-a"_s, {}},
             {u"http://a b"_s, {}},
             {u"http://h/a b"_s, {}},
             {u"http://h/%41"_s, {}},
             {u"http://h\r\nHost: x"_s, {}},
             {u"http://h/a\r\nHost: x"_s, {}},
             {u"http://1.2.3"_s, {}},
             {u"http://010.0.0.1"_s, {}},
             {u"http://10.0.0.256"_s, {}},
             {u"http://0x10"_s, {}},
             {u"http://1.0b1"_s, {}},
             {u"http://[::1]:7912"_s, {}},
             {u"http://m\u00fcller.de"_s, {}},
             {u"http://"_s + QString(64, u'a'), {}},
             {u"http://"_s + u"a."_s.repeated(127) + u'a', {}},
         })
        QTest::newRow(qPrintable(text.left(60).simplified() + u' ' + QString::number(text.size()))) << text << expected;
}

void TestSpoolman::deviceServer()
{
    QFETCH(const QString, text);
    QFETCH(const QString, expected);
    osc::Text error;
    const osc::spoolman::Server server = osc::spoolman::parseServer(text.toStdString(), &error);
    QCOMPARE(QString::fromStdString(server.text()), expected);
    QCOMPARE(server.isValid(), !expected.isEmpty());
    QCOMPARE(error.isEmpty(), !expected.isEmpty());
    QVERIFY(!QString::fromStdString(error.render()).contains(u"pw"_s));
    QCOMPARE(server.secure, expected.startsWith(u"https"_s));
    if (!expected.isEmpty())
        QCOMPARE(SpoolmanClient::serverUrl(text).toString(), expected);
    // The same reason as in the app
    QString reason;
    if (SpoolmanClient::serverUrl(text, &reason).isEmpty())
        QCOMPARE(QString::fromStdString(error.render()), reason);
    QCOMPARE(osc::spoolman::parseServer(text.toStdString(), nullptr).text(), server.text());
}

void TestSpoolman::deviceProblem()
{
    using namespace osc::spoolman;
    struct Case { std::string server, user, password; };
    const std::string good = "http://spoolman.local:7912";
    const std::string path = '/' + std::string(MaxServer - good.size() - 1, 'a');
    const Case valid[] = {{good, "", ""}, {"https://192.0.2.7", "", ""},
                          {good + path, std::string(MaxUser, 'u'), std::string(MaxPassword, 'p')}};
    for (const Case &c : valid)
        QVERIFY2(osc::spoolman::deviceProblem(c.server, c.user, c.password).isEmpty(), c.server.c_str());
    const Case invalid[] = {{"", "", ""}, {"spoolman.local", "", ""}, {"http://a:b@h", "", ""}, {"http://[::1]", "", ""},
                            {"http://LOCALHOST:7912", "", ""}, {"http://127.0.0.1:7912", "", ""}, {good + path + 'a', "", ""},
                            {good, std::string(MaxUser + 1, 'u'), ""}, {good, "u", std::string(MaxPassword + 1, 'p')}};
    for (const Case &c : invalid)
        QVERIFY2(!osc::spoolman::deviceProblem(c.server, c.user, c.password).isEmpty(), c.server.c_str());
}

void TestSpoolman::serverOrigin()
{
    using namespace osc::spoolman;
    for (const auto &[address, expected] : {std::pair{"http://h:80/a", "http://h"}, std::pair{"https://h:443", "https://h"},
                                            std::pair{"http://h:443", "http://h:443"}, std::pair{"https://h:80", "https://h:80"},
                                            std::pair{"http://h:8080", "http://h:8080"}, std::pair{"http://h:180/", "http://h:180"},
                                            std::pair{"http://[::1]:80/x", "http://[::1]"}, std::pair{"", ""},
                                            std::pair{"h:80", ""}})
        QCOMPARE(origin(address), std::string(expected));
    QVERIFY(sameOrigin("http://h/a", "http://h:80/b"));
    for (const auto &[a, b] : {std::pair{"", ""}, std::pair{"http://h", "https://h"}, std::pair{"http://h", "http://h.evil"},
                               std::pair{"http://h:80", "http://h:81"}, std::pair{"https://h", "http://h:443"}})
        QVERIFY2(!sameOrigin(a, b), a);
    QCOMPARE(plainServer("http://h/a", "me", {}), std::string("http://h/a"));
    QCOMPARE(plainServer("http://h/a", "me", {"http://h"}), std::string("http://h/a")); // another path
    QVERIFY(plainServer("http://h/a", "me", {"http://x", "http://h/a"}).empty());
    QVERIFY(plainServer("http://h", "", {}).empty());
    QVERIFY(plainServer("https://h", "me", {}).empty());
}

// Calls that are not due change nothing
void TestSpoolman::flowOrder()
{
    using Kind = Flow::Next::Kind;
    const Response info = answered(200, R"({"version":"0.27.1"})");
    Flow flow(SpoolmanClient::parser());
    QVERIFY(flow.answered(info).kind == Kind::None);
    QVERIFY(flow.loggedIn().kind == Kind::None);
    flow.link(5, "04a1b2c3", "New One");
    QVERIFY(flow.begin("http://h").kind == Kind::Ask);
    QVERIFY(flow.loggedIn().kind == Kind::None);
    QVERIFY(flow.answer(true).kind == Kind::Login);
    QVERIFY(flow.answer(true).kind == Kind::None);
    QCOMPARE(flow.loggedIn().request.path, "/api/v1/info");
    QVERIFY(flow.loggedIn().kind == Kind::None);
    QCOMPARE(flow.answered(info).request.path, "/api/v1/spool/5/tag");
    // The question names both
    Flow::Next next = flow.answered(answered(409, R"({"message":"x","spool_id":3})"));
    QVERIFY(next.kind == Kind::Send);
    QCOMPARE(next.request.path + '?' + next.request.query, "/api/v1/spool?tag=04A1B2C3&allow_archived=true");
    next = flow.answered(answered(200, R"([{"id":3,"tags":[{"uid":"04A1B2C3"}],"filament":{"name":"PLA Old",)"
                                       R"("material":"PLA","vendor":{"name":"Maker"}}}])"));
    QVERIFY(next.kind == Kind::Ask);
    QCOMPARE(next.question.id, "spoolman-move");
    QCOMPARE(next.question.text.render(), "Tag 04A1B2C3 is linked to spool 3 (Maker PLA Old). Unlink it there and link "
                                          "it to spool 5 (New One)?");
    // A late reply is no success
    QVERIFY(flow.answered(answered(200, "{}")).kind == Kind::None);
    QCOMPARE(flow.outcome().code, "conflict");
    QCOMPARE(flow.answer(true).request.path, "/api/v1/info");
    QVERIFY(flow.answer(true).kind == Kind::None);
    next = flow.answered(info);
    QCOMPARE(next.request.verb, "DELETE");
    QCOMPARE(next.request.path, "/api/v1/spool/3/tag/04A1B2C3");
    next = flow.answered(answered(204));
    QCOMPARE(next.request.verb, "POST");
    QCOMPARE(next.request.body, R"({"uid":"04A1B2C3"})");
    next = flow.answered(answered(201, "{}"));
    QVERIFY(next.kind == Kind::Finished && flow.outcome().ok() && flow.outcome().moveTried);
    QVERIFY(flow.answered(answered(500)).kind == Kind::None);
    QVERIFY(flow.outcome().ok());
}

// The same flow a second time
void TestSpoolman::flowUnlink()
{
    using Kind = Flow::Next::Kind;
    const Response info = answered(200, R"({"version":"0.27.1"})");
    Flow flow(SpoolmanClient::parser());
    flow.unlink(5, {"04A1B2C3"});
    for (int i = 0; i < 2; ++i) { // asks each time
        Flow::Next next = flow.begin({});
        QVERIFY(next.kind == Kind::Ask && next.question.kind == osc::Question::Kind::Question);
        QCOMPARE(next.question.id, "spoolman-unlink");
        QCOMPARE(next.question.text.render(),
                 "Unlink tag 04A1B2C3 from spool 5 in Spoolman? The data on the tag stays.");
        QVERIFY(flow.loggedIn().kind == Kind::None && flow.answered(info).kind == Kind::None);
        QVERIFY(flow.answer(false).kind == Kind::Finished);
        QCOMPARE(flow.outcome().code, "declined");
        QVERIFY(flow.outcome().message.isEmpty() && !flow.outcome().sent);
    }
    flow.begin({});
    QVERIFY(flow.answer(true).kind == Kind::Login);
    QCOMPARE(flow.loggedIn().request.path, "/api/v1/info");
    QCOMPARE(flow.answered(info).request.verb, "DELETE");
    QVERIFY(flow.answered(answered(204, "")).kind == Kind::Finished);
    QVERIFY(flow.outcome().ok());
    // Then the question about http://
    for (const bool yes : {true, false}) {
        flow.begin("http://h");
        const Flow::Next next = flow.answer(true);
        QVERIFY(next.kind == Kind::Ask);
        QCOMPARE(next.question.id, "plain-http");
        QVERIFY(flow.answer(yes).kind == (yes ? Kind::Login : Kind::Finished));
        QCOMPARE(flow.outcome().code, yes ? "" : "declined");
        QCOMPARE(flow.outcome().message.isEmpty(), yes);
    }
    flow.unlink(5, {"04A1B2C3", "AABB"});
    QCOMPARE(flow.begin({}).question.text.render(),
             "Unlink these tags from spool 5 in Spoolman? The data on the tags stays.\n\n04A1B2C3\nAABB");
    flow.unlink(5, {});
    QVERIFY(flow.begin("http://h").kind == Kind::Finished);
    QCOMPARE(flow.outcome().code, "not_linked");
    QCOMPARE(flow.outcome().message.render(), "Spool 5 has no linked tag.");
}

// One keychain read, one hint per server
void TestSpoolman::loginStep()
{
    struct Counting : MemorySecretBackend
    {
        int reads = 0;
        bool hold = false, fails = false;
        Done waiting;
        void read(const QString &key, Done done) override
        {
            ++reads;
            if (hold)
                waiting = std::move(done);
            else if (fails)
                done(false, {}, u"locked"_s);
            else
                MemorySecretBackend::read(key, std::move(done));
        }
    } secrets;
    secrets.write(SpoolmanLink::passwordKey(), "saved", [](bool, const QByteArray &, const QString &) {});
    QSettings().setValue(SpoolmanLink::passwordServerKey(), u"https://a.example"_s);
    int next = 0;
    const auto go = [&](SpoolmanLink *link, const std::optional<QString> &typed = {}) {
        link->login(&secrets, typed, u"END"_s, [&next] { ++next; });
    };
    {
        SpoolmanLink link(nullptr);
        QSignalSpy log(&link, &SpoolmanLink::logMessage);
        link.setServer(u"https://a.example/x"_s);
        link.setUser(u" alice "_s);
        go(&link);
        go(&link);
        QCOMPARE(secrets.reads, 1);
        QCOMPARE(next, 2);
        QCOMPARE(log.count(), 0);
        // Another server: nothing of it
        link.setServer(u"https://b.example"_s);
        go(&link);
        go(&link);
        QCOMPARE(log.count(), 1);
        QVERIFY(log.at(0).at(0).toString().endsWith(u"no login is sent to this server. END"_s));
        link.setServer(u"https://c.example"_s);
        go(&link);
        QCOMPARE(log.count(), 2);
        QCOMPARE(secrets.reads, 1);
        QCOMPARE(next, 5);
    }
    {
        SpoolmanLink link(nullptr);
        QSignalSpy log(&link, &SpoolmanLink::logMessage);
        link.setServer(u"https://b.example"_s);
        go(&link); // no user
        link.setUser(u"alice"_s);
        go(&link, u"typed"_s);
        QCOMPARE(secrets.reads, 1);
        QCOMPARE(log.count(), 0);
        QCOMPARE(next, 7);
    }
    {
        SpoolmanLink link(nullptr);
        link.setServer(u"https://a.example"_s);
        link.setUser(u"alice"_s);
        secrets.fails = true;
        go(&link);
        QCOMPARE(next, 8); // goes on without
        QVERIFY(link.client()->password().isEmpty());
        QCOMPARE(link.loginError(), u"Reading the saved Spoolman password failed: locked"_s);
        // Unlocked meanwhile
        secrets.fails = false;
        go(&link);
        QCOMPARE(link.client()->password(), u"saved"_s);
        QVERIFY(link.loginError().isEmpty());
        const int reads = secrets.reads;
        go(&link);
        QCOMPARE(secrets.reads, reads);
        QCOMPARE(next, 10);
    }
    {
        // Every request without the password says why
        struct Yes : Asker
        {
            void ask(const Question &, std::function<void(bool)> answer) override { answer(true); }
        } asker;
        QSettings().setValue(SpoolmanLink::passwordServerKey(), m_fake->url());
        SpoolmanLink link(&asker);
        QSignalSpy log(&link, &SpoolmanLink::logMessage);
        link.setServer(m_fake->url());
        link.setUser(u"alice"_s);
        link.setCredentials([&](std::function<void()> then) { link.login(&secrets, {}, {}, std::move(then)); });
        const auto spools = [&] {
            bool ok = false;
            m_fake->reply(200, "[]"_ba);
            link.spools(false, [&ok](const SpoolmanLink::Result &r) { ok = r.ok(); });
            return QTest::qWaitFor([&ok] { return ok; });
        };
        secrets.fails = true;
        // Told once, also with the version check before
        bool checked = false;
        m_fake->reply(200, R"({"version":"0.27.1"})");
        link.check([&checked](const SpoolmanLink::Result &r) { checked = r.ok(); });
        QTRY_VERIFY(checked);
        QVERIFY(spools());
        QVERIFY(spools());
        const auto told = [&log] {
            return std::count_if(log.cbegin(), log.cend(), [](const QList<QVariant> &line) {
                return line.first().toString().startsWith(u"Reading the saved"_s);
            });
        };
        QCOMPARE(told(), 1);
        QCOMPARE(log.at(0).at(0).toString(), u"Reading the saved Spoolman password failed: locked"_s);
        // Unlocked: nothing to say
        secrets.fails = false;
        QVERIFY(spools());
        QCOMPARE(told(), 1);
        QCOMPARE(m_fake->requests.size(), 4);
        QSettings().setValue(SpoolmanLink::passwordServerKey(), u"https://a.example"_s);
    }
    {
        // Nothing saved is no failure
        SpoolmanLink link(nullptr);
        link.setServer(u"https://a.example"_s);
        link.setUser(u"alice"_s);
        MemorySecretBackend empty;
        link.login(&empty, {}, {}, [&next] { ++next; });
        QCOMPARE(next, 11);
        QVERIFY(link.loginError().isEmpty());
    }
    {
        auto link = std::make_unique<SpoolmanLink>(nullptr);
        link->setServer(u"https://a.example"_s);
        link->setUser(u"alice"_s);
        secrets.hold = true;
        go(link.get());
        link.reset();
        secrets.waiting(true, "late", {});
        QCOMPARE(next, 11);
    }
}

// Address and user alone are never sent
void TestSpoolman::noCredentials()
{
    QSettings().setValue(SpoolmanLink::passwordServerKey(), m_fake->url());
    SpoolmanLink link(nullptr); // would crash on a question
    link.setServer(m_fake->url());
    link.setUser(u"alice"_s);
    link.client()->setUser(u"alice"_s);
    link.client()->setPassword(u"s3cret"_s);
    m_fake->reply(200, "[]"_ba);
    bool ok = false;
    link.spools(false, [&ok](const SpoolmanLink::Result &r) { ok = r.ok(); });
    QTRY_VERIFY(ok);
    QVERIFY(!m_fake->requests.last().headers.contains("authorization"_ba));
}

void TestSpoolman::flowAgain()
{
    using Kind = Flow::Next::Kind;
    const Response info = answered(200, R"({"version":"0.27.1"})");
    Flow flow(SpoolmanClient::parser());
    flow.find("04a1b2c3");
    for (int i = 0; i < 2; ++i) {
        flow.begin({});
        flow.loggedIn();
        QCOMPARE(flow.answered(info).request.path, "/api/v1/spool");
        QCOMPARE(flow.answered(answered(200, "[]")).request.path, "/api/v1/info");
        QCOMPARE(flow.answered(info).request.path, "/api/v1/filament");
        QVERIFY(flow.answered(answered(200, "[]")).kind == Kind::Finished);
        QVERIFY(flow.outcome().ok() && flow.outcome().spools.empty());
    }
    flow.link(5, "04a1b2c3");
    for (int i = 0; i < 2; ++i) {
        flow.begin({});
        flow.loggedIn();
        QCOMPARE(flow.answered(info).request.verb, "POST");
        QCOMPARE(flow.answered(answered(409, R"({"filament_id":7})")).request.path, "/api/v1/filament");
        // Without its name: asked all the same
        const Flow::Next next = i ? flow.answered(answered(500)) : flow.answered(answered(200, "[]"));
        QVERIFY(next.kind == Kind::Ask);
        QCOMPARE(next.question.text.render(),
                 "Tag 04A1B2C3 is linked to filament 7. Unlink it there and link it to spool 5?");
        QCOMPARE(flow.outcome().code, "conflict");
        flow.answer(true);
        QCOMPARE(flow.answered(info).request.path, "/api/v1/filament/7/tag/04A1B2C3");
        QVERIFY(flow.answered({Response::Kind::Timeout, 0, {}, {}, osc::Text("", "10")}).kind == Kind::Finished);
        QCOMPARE(flow.outcome().code, "timeout");
        QVERIFY(flow.outcome().moveTried && flow.outcome().sent); // it may be off
    }
}

void TestSpoolman::flowWeigh_data()
{
    QTest::addColumn<double>("full");
    QTest::addColumn<double>("known"); // empty spool, below 0: unknown
    QTest::addColumn<QByteArray>("patch"); // empty: none
    QTest::newRow("known") << 1000. << 193. << QByteArray();
    QTest::newRow("other spool") << 1000. << 250. << R"({"spool_weight":193})"_ba;
    QTest::newRow("unknown spool") << 1000. << -1. << R"({"spool_weight":193})"_ba;
    QTest::newRow("no full weight") << 0. << 193. << R"({"initial_weight":215.5})"_ba;
    QTest::newRow("nothing known") << 0. << -1. << R"({"initial_weight":215.5,"spool_weight":193})"_ba;
}

// Else Spoolman tells 0 g left
void TestSpoolman::flowWeighOfFilament()
{
    for (const auto &[own, patched] : {std::pair{"0", true}, std::pair{"null", true}, std::pair{"750", false}}) {
        const QByteArray json = R"([{"id":5,"initial_weight":)" + QByteArray(own)
                                + R"(,"spool_weight":193,"filament":{"id":1,"weight":1000}}])";
        std::vector<osc::spoolman::Spool> spools;
        QVERIFY(SpoolmanClient::parser().spools(corebridge::toBytes(json), &spools) && spools.size() == 1);
        QCOMPARE(spools[0].fullWeight, patched ? 1000. : 750.);
        Flow flow(SpoolmanClient::parser());
        flow.weigh(spools[0], 408, 193);
        flow.begin({});
        const Flow::Next next = flow.loggedIn();
        QCOMPARE(next.request.verb, patched ? "PATCH" : "PUT");
        QCOMPARE(next.request.body, patched ? R"({"initial_weight":1000})" : R"({"weight":408})");
    }
}

void TestSpoolman::flowWeigh()
{
    QFETCH(double, full);
    QFETCH(double, known);
    QFETCH(QByteArray, patch);
    using Kind = Flow::Next::Kind;
    osc::spoolman::Spool spool;
    spool.id = 5;
    spool.fullWeight = full;
    if (known >= 0)
        spool.values.emptySpool = known;
    Flow flow(SpoolmanClient::parser());
    flow.weigh(spool, 408.5, 193);
    QVERIFY(flow.begin({}).kind == Kind::Login);
    Flow::Next next = flow.loggedIn();
    if (!patch.isEmpty()) {
        QCOMPARE(next.request.verb, "PATCH");
        QCOMPARE(next.request.path, "/api/v1/spool/5");
        QCOMPARE(QJsonDocument::fromJson(QByteArray::fromStdString(next.request.body)), QJsonDocument::fromJson(patch));
        next = flow.answered(answered(200, "{}"));
    }
    QCOMPARE(next.request.verb, "PUT");
    QCOMPARE(next.request.path, "/api/v1/spool/5/measure");
    QCOMPARE(next.request.body, R"({"weight":408.5})");
    // The answer of the server counts
    next = flow.answered(answered(200, R"({"id":5,"remaining_weight":214.25})"));
    QVERIFY(next.kind == Kind::Finished && flow.outcome().ok() && flow.outcome().sent);
    QCOMPARE(flow.outcome().remaining, 214.25);
    QCOMPARE(flow.outcome().message.render(), "Spool 5: 214 g left.");
}

void TestSpoolman::flowWeighFails()
{
    using Kind = Flow::Next::Kind;
    osc::spoolman::Spool spool;
    spool.id = 5;
    spool.fullWeight = 1000;
    Flow flow(SpoolmanClient::parser());
    // First step refused: not weighed
    flow.weigh(spool, 408, 193);
    flow.begin({});
    QCOMPARE(flow.loggedIn().request.verb, "PATCH");
    QVERIFY(flow.answered(answered(422, R"({"message":"no"})")).kind == Kind::Finished);
    QCOMPARE(flow.outcome().code, "http");
    QCOMPARE(flow.outcome().message.render(), "The Spoolman server answered with HTTP 422: no");
    // Again, second step refused
    flow.begin({});
    flow.loggedIn();
    QCOMPARE(flow.answered(answered(200, "{}")).request.verb, "PUT");
    flow.answered(answered(400, R"({"message":"Initial weight is not set."})"));
    QVERIFY(!flow.outcome().ok() && flow.outcome().sent);
    // Taken, but the answer says nothing
    for (const char *body : {"", "[]", R"({"remaining_weight":null})", R"({"remaining_weight":"x"})"}) {
        flow.begin({});
        flow.loggedIn();
        flow.answered(answered(200, "{}"));
        flow.answered(answered(200, body));
        QVERIFY2(flow.outcome().ok(), body);
        QCOMPARE(flow.outcome().remaining, 215.);
    }
    // Lighter than its spool: nothing left
    spool.values.emptySpool = 193;
    flow.weigh(spool, 100, 193);
    flow.begin({});
    QCOMPARE(flow.loggedIn().request.verb, "PUT");
    flow.answered(answered(200, "{}"));
    QCOMPARE(flow.outcome().remaining, 0.);
}

void TestSpoolman::flowRetire_data()
{
    QTest::addColumn<double>("full");
    QTest::addColumn<int>("tags");
    QTest::addColumn<QByteArray>("patch");
    QTest::newRow("tag") << 1000. << 1 << R"({"archived":true,"used_weight":1000})"_ba;
    QTest::newRow("two tags") << 750.5 << 2 << R"({"archived":true,"used_weight":750.5})"_ba;
    QTest::newRow("no tag") << 1000. << 0 << R"({"archived":true,"used_weight":1000})"_ba;
    QTest::newRow("no weight") << 0. << 0 << R"({"archived":true})"_ba;
}

void TestSpoolman::flowRetire()
{
    QFETCH(double, full);
    QFETCH(int, tags);
    QFETCH(QByteArray, patch);
    using Kind = Flow::Next::Kind;
    osc::spoolman::Spool spool;
    spool.id = 17;
    spool.vendor = "Prusament";
    spool.material = "PETG";
    spool.filament = "Chalky Blue";
    spool.fullWeight = full;
    for (int i = 0; i < tags; ++i)
        spool.tags.push_back("04A1B2C" + std::to_string(i));
    Flow flow(SpoolmanClient::parser());
    flow.retire(spool);
    Flow::Next next = flow.begin({});
    QVERIFY(next.kind == Kind::Ask);
    QCOMPARE(next.question.id, "spoolman-empty");
    QCOMPARE(next.question.text.render(),
             "This puts spool 17 (Prusament PETG Chalky Blue) into the archive of Spoolman with 0 g left."
                 + std::string(tags > 1 ? " Its tags can then be linked to new spools."
                               : tags   ? " Its tag can then be linked to a new spool."
                                        : ""));
    // No: nothing sent
    QVERIFY(flow.answer(false).kind == Kind::Finished);
    QCOMPARE(flow.outcome().code, "declined");
    QVERIFY(!flow.outcome().sent);
    flow.begin({});
    QVERIFY(flow.answer(true).kind == Kind::Login);
    next = flow.loggedIn();
    for (int i = 0; i < tags; ++i) {
        QCOMPARE(next.request.verb, "DELETE");
        QCOMPARE(next.request.path, "/api/v1/spool/17/tag/04A1B2C" + std::to_string(i));
        next = flow.answered(answered(i ? 404 : 204)); // one was gone already
    }
    QCOMPARE(next.request.verb, "PATCH");
    QCOMPARE(next.request.path, "/api/v1/spool/17");
    QCOMPARE(QJsonDocument::fromJson(QByteArray::fromStdString(next.request.body)), QJsonDocument::fromJson(patch));
    QVERIFY(flow.answered(answered(200, "{}")).kind == Kind::Finished);
    QVERIFY(flow.outcome().ok());
    QCOMPARE(flow.outcome().message.render(), "Spool 17 is in the archive.");
}

void TestSpoolman::flowRetireFails()
{
    using Kind = Flow::Next::Kind;
    osc::spoolman::Spool spool;
    spool.id = 17;
    spool.fullWeight = 1000;
    spool.tags = {"04A1B2C3"};
    Flow flow(SpoolmanClient::parser());
    flow.retire(spool);
    flow.begin({});
    flow.answer(true);
    QCOMPARE(flow.loggedIn().request.verb, "DELETE");
    // Still linked: not archived either
    QVERIFY(flow.answered(answered(500)).kind == Kind::Finished);
    QCOMPARE(flow.outcome().code, "http");
    flow.begin({});
    flow.answer(true);
    flow.loggedIn();
    QCOMPARE(flow.answered(answered(204)).request.verb, "PATCH");
    QVERIFY(flow.answered({Response::Kind::Unreachable, 0, {}, {}, osc::Text("", "x")}).kind == Kind::Finished);
    QCOMPARE(flow.outcome().code, "network");
    QVERIFY(flow.outcome().sent); // the tag is off: load again
    flow.begin({});
    flow.answer(true);
    flow.loggedIn();
    flow.answered({Response::Kind::Unreachable, 0, {}, {}, osc::Text("", "x")});
    QVERIFY(!flow.outcome().sent);
    // No answer in time: it may be off
    flow.begin({});
    flow.answer(true);
    flow.loggedIn();
    flow.answered({Response::Kind::Timeout, 0, {}, {}, osc::Text("", "10")});
    QCOMPARE(flow.outcome().code, "timeout");
    QVERIFY(flow.outcome().sent);
}

// Spoolman 0.27.0 weighs with the maker's spool then
void TestSpoolman::flowWeighNoReel()
{
    using Kind = Flow::Next::Kind;
    osc::spoolman::Spool spool;
    spool.id = 5;
    for (const auto &[full, known, scale, patch] :
         {std::tuple{1000., 0., 750., R"({"initial_weight":1000,"remaining_weight":750})"},
          std::tuple{1000., 250., 750., R"({"initial_weight":1000,"remaining_weight":750,"spool_weight":0})"},
          std::tuple{1000., 0., 1010.5, R"({"initial_weight":1010.5,"remaining_weight":1010.5})"},
          std::tuple{0., 0., 750., R"({"initial_weight":750,"remaining_weight":750})"},
          std::tuple{1000., 0., 0., R"({"initial_weight":1000,"remaining_weight":0})"}}) {
        spool.fullWeight = full;
        spool.values.emptySpool = known;
        Flow flow(SpoolmanClient::parser());
        flow.weigh(spool, scale, 0);
        flow.begin({});
        const Flow::Next next = flow.loggedIn();
        QCOMPARE(next.request.verb, "PATCH");
        QCOMPARE(QJsonDocument::fromJson(QByteArray::fromStdString(next.request.body)), QJsonDocument::fromJson(patch));
        QVERIFY(flow.answered(answered(200, "{}")).kind == Kind::Finished);
        QVERIFY(flow.outcome().ok());
        QCOMPARE(flow.outcome().remaining, scale);
    }
}

void TestSpoolman::weighProblem()
{
    osc::spoolman::Spool spool;
    const auto problem = [&spool](double scale, double reel) {
        return QString::fromStdString(osc::spoolman::weighProblem(spool, scale, reel).render());
    };
    for (const double full : {1000., 0.}) {
        spool.fullWeight = full;
        QCOMPARE(problem(193.5, 193), QString());
        QCOMPARE(problem(1, 0), QString());
        QCOMPARE(problem(192.9, 193), u"Lighter than the empty spool"_s);
        for (const double reel : {193., 0.})
            QCOMPARE(problem(reel, reel), full > 0 ? QString() : u"Nothing left: use \"Spool empty\""_s);
    }
}

// Its own, the filament's, then the maker's
void TestSpoolman::emptySpoolOfMaker()
{
    const auto empty = [](const QByteArray &spool, const QByteArray &filament, const QByteArray &vendor) {
        bool ok = false;
        const QList<SpoolmanSpool> list = SpoolmanJobs::parseSpools(
            R"([{"id":1,"spool_weight":)" + spool + R"(,"filament":{"id":1,"spool_weight":)" + filament
            + R"(,"vendor":)" + vendor + "}}]", &ok);
        return list.value(0).core.values.emptySpool;
    };
    const QByteArray maker = R"({"id":1,"empty_spool_weight":230})"_ba;
    QCOMPARE(empty("193", "200", maker), std::optional<double>(193));
    QCOMPARE(empty("0", "200", maker), std::optional<double>(0));
    QCOMPARE(empty("null", "200", maker), std::optional<double>(200));
    QCOMPARE(empty("null", "null", maker), std::optional<double>(230));
    QCOMPARE(empty("null", "null", R"({"id":1,"empty_spool_weight":-5})"), std::optional<double>());
    QCOMPARE(empty("null", "null", R"({"id":1})"), std::optional<double>());
    QCOMPARE(empty("null", "null", "null"), std::optional<double>());
}

void TestSpoolman::normalizeUid_data()
{
    QTest::addColumn<QString>("uid");
    QTest::addColumn<QString>("expected");
    QTest::newRow("reader form") << u"04A1B2C3D4E5F6"_s << u"04A1B2C3D4E5F6"_s;
    QTest::newRow("colons, lower case") << u"04:a1:b2:c3"_s << u"04A1B2C3"_s;
    QTest::newRow("0x prefix") << u"0x04a1"_s << u"04A1"_s;
    QTest::newRow("mixed separators") << u" 04-A1_B2.C3 D4 "_s << u"04A1B2C3D4"_s;
    QTest::newRow("64 digits") << QString(64, u'A') << QString(64, u'A');
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("only prefix") << u"0x"_s << QString();
    QTest::newRow("odd length") << u"04A"_s << QString();
    QTest::newRow("not hex") << u"04G1"_s << QString();
    QTest::newRow("65+ digits") << QString(66, u'A') << QString();
    QTest::newRow("slash") << u"04/A1"_s << QString();
    QTest::newRow("ligature") << u"04a1b2\uFB00"_s << u"04A1B2FF"_s;
}

void TestSpoolman::normalizeUid()
{
    QFETCH(QString, uid);
    QFETCH(QString, expected);
    QCOMPARE(SpoolmanClient::normalizeUid(uid), expected);
}

void TestSpoolman::parseSpools()
{
    bool ok = false;
    const QList<SpoolmanSpool> spools = SpoolmanJobs::parseSpools(SpoolList, &ok);
    QVERIFY(ok);
    QCOMPARE(spools.size(), 2);
    const SpoolmanSpool &a = spools.at(0);
    QCOMPARE(a.id, 5);
    QCOMPARE(a.filament, u"Test PLA"_s);
    QCOMPARE(a.vendor, u"Vendor A"_s);
    QCOMPARE(a.material, u"PLA"_s);
    QCOMPARE(a.colorHex, u"FF8800"_s);
    QCOMPARE(a.firstColor, u"FF8800"_s);
    QVERIFY(a.remainingWeight.has_value());
    QCOMPARE(*a.remainingWeight, 742.5);
    QVERIFY(!a.archived);
    QCOMPARE(a.tags, QStringList{Uid});
    const SpoolmanSpool &b = spools.at(1);
    QCOMPARE(b.id, 6);
    QVERIFY(b.vendor.isEmpty());
    QVERIFY(b.material.isEmpty());
    QCOMPARE(b.colorHex, u"FF0000,00FF00"_s);
    QCOMPARE(b.firstColor, u"FF0000"_s);
    QVERIFY(!b.remainingWeight.has_value());
    QVERIFY(b.archived);
    QVERIFY(b.tags.isEmpty());

    // Nulls count as missing
    const QList<SpoolmanSpool> nulls = SpoolmanJobs::parseSpools(
        R"([{"id":1,"filament":{"id":1,"name":null,"vendor":null},
             "remaining_weight":null,"archived":null,"tags":null}])"_ba, &ok);
    QVERIFY(ok);
    QCOMPARE(nulls.size(), 1);
    QVERIFY(!nulls.first().remainingWeight.has_value());
    QVERIFY(!nulls.first().archived);

    QVERIFY(SpoolmanJobs::parseSpools("[]"_ba, &ok).isEmpty());
    QVERIFY(ok);
}

void TestSpoolman::parseSpoolsInvalid_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::newRow("not json") << "spools"_ba;
    QTest::newRow("truncated") << R"([{"id":1)"_ba;
    QTest::newRow("object") << R"({"id":1})"_ba;
    QTest::newRow("entry not object") << "[1]"_ba;
    QTest::newRow("no id") << R"([{"archived":false}])"_ba;
    QTest::newRow("id string") << R"([{"id":"1"}])"_ba;
    QTest::newRow("id fraction") << R"([{"id":1.5}])"_ba;
    QTest::newRow("id zero") << R"([{"id":0}])"_ba;
    QTest::newRow("id too large") << R"([{"id":3000000000}])"_ba;
    QTest::newRow("filament string") << R"([{"id":1,"filament":"PLA"}])"_ba;
    QTest::newRow("name number") << R"([{"id":1,"filament":{"name":7}}])"_ba;
    QTest::newRow("vendor string") << R"([{"id":1,"filament":{"vendor":"A"}}])"_ba;
    QTest::newRow("weight string") << R"([{"id":1,"remaining_weight":"5"}])"_ba;
    QTest::newRow("archived string") << R"([{"id":1,"archived":"yes"}])"_ba;
    QTest::newRow("tags object") << R"([{"id":1,"tags":{}}])"_ba;
    QTest::newRow("tag without uid") << R"([{"id":1,"tags":[{"format":"ntag"}]}])"_ba;
    QTest::newRow("tag uid number") << R"([{"id":1,"tags":[{"uid":4}]}])"_ba;
    QTest::newRow("tag string") << R"([{"id":1,"tags":["04A1"]}])"_ba;
}

void TestSpoolman::parseSpoolsInvalid()
{
    QFETCH(QByteArray, json);
    bool ok = true;
    QVERIFY(SpoolmanJobs::parseSpools(json, &ok).isEmpty());
    QVERIFY(!ok);
}

void TestSpoolman::parseFilaments()
{
    bool ok = false;
    const QList<SpoolmanFilament> filaments = SpoolmanJobs::parseFilaments(FilamentList, &ok);
    QVERIFY(ok);
    QCOMPARE(filaments.size(), 2);
    const SpoolmanFilament &a = filaments.at(0);
    QCOMPARE(a.id, 7);
    QCOMPARE(a.name, u"Test Silk"_s);
    QCOMPARE(a.vendor, u"Vendor A"_s);
    QCOMPARE(a.material, u"PLA"_s);
    QCOMPARE(a.tags, QStringList{u"04:a1:b2:c3:d4:e5:f6"_s});
    const SpoolmanFilament &b = filaments.at(1);
    QCOMPARE(b.id, 8);
    QVERIFY(b.name.isEmpty());
    QVERIFY(b.vendor.isEmpty());
    QCOMPARE(b.tags, QStringList{u"AABB"_s});

    // Nulls count as missing
    const QList<SpoolmanFilament> nulls = SpoolmanJobs::parseFilaments(
        R"([{"id":1,"name":null,"material":null,"vendor":null,"tags":null}])"_ba, &ok);
    QVERIFY(ok);
    QCOMPARE(nulls.size(), 1);
    QVERIFY(nulls.first().tags.isEmpty());

    QVERIFY(SpoolmanJobs::parseFilaments("[]"_ba, &ok).isEmpty());
    QVERIFY(ok);
}

void TestSpoolman::parseFilamentsInvalid_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::newRow("not json") << "filaments"_ba;
    QTest::newRow("object") << R"({"id":1})"_ba;
    QTest::newRow("entry not object") << "[1]"_ba;
    QTest::newRow("no id") << R"([{"name":"PLA"}])"_ba;
    QTest::newRow("id string") << R"([{"id":"1"}])"_ba;
    QTest::newRow("id zero") << R"([{"id":0}])"_ba;
    QTest::newRow("name number") << R"([{"id":1,"name":7}])"_ba;
    QTest::newRow("material array") << R"([{"id":1,"material":["PLA"]}])"_ba;
    QTest::newRow("vendor string") << R"([{"id":1,"vendor":"A"}])"_ba;
    QTest::newRow("vendor name number") << R"([{"id":1,"vendor":{"name":1}}])"_ba;
    QTest::newRow("tags object") << R"([{"id":1,"tags":{}}])"_ba;
    QTest::newRow("tag uid number") << R"([{"id":1,"tags":[{"uid":4}]}])"_ba;
}

void TestSpoolman::parseFilamentsInvalid()
{
    QFETCH(QByteArray, json);
    bool ok = true;
    QVERIFY(SpoolmanJobs::parseFilaments(json, &ok).isEmpty());
    QVERIFY(!ok);
}

void TestSpoolman::lastUsed_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<QByteArray>("expected"); // empty: never
    const QByteArray good = "2026-12-30T17:05:09Z"_ba;
    QTest::newRow("whole seconds") << R"(,"last_used":"2026-12-30T17:05:09Z")"_ba << good;
    QTest::newRow("fraction") << R"(,"last_used":"2026-12-30T17:05:09.123456Z")"_ba << good;
    QTest::newRow("no zone") << R"(,"last_used":"2026-12-30T17:05:09")"_ba << good;
    QTest::newRow("missing") << QByteArray() << QByteArray();
    QTest::newRow("null") << R"(,"last_used":null)"_ba << QByteArray();
    QTest::newRow("number") << R"(,"last_used":20261230)"_ba << QByteArray();
    QTest::newRow("empty") << R"(,"last_used":"")"_ba << QByteArray();
    QTest::newRow("word") << R"(,"last_used":"gestern")"_ba << QByteArray();
    QTest::newRow("only a date") << R"(,"last_used":"2026-12-30")"_ba << QByteArray();
    QTest::newRow("space") << R"(,"last_used":"2026-12-30 17:05:09Z")"_ba << QByteArray();
    QTest::newRow("letters") << R"(,"last_used":"2026-1x-30T17:05:09Z")"_ba << QByteArray();
    QTest::newRow("month 0") << R"(,"last_used":"2026-00-30T17:05:09Z")"_ba << QByteArray();
    QTest::newRow("month 13") << R"(,"last_used":"2026-13-30T17:05:09Z")"_ba << QByteArray();
    QTest::newRow("day 0") << R"(,"last_used":"2026-12-00T17:05:09Z")"_ba << QByteArray();
    QTest::newRow("day 32") << R"(,"last_used":"2026-12-32T17:05:09Z")"_ba << QByteArray();
}

// Only for sorting: never costs the list
void TestSpoolman::lastUsed()
{
    QFETCH(QByteArray, json);
    QFETCH(QByteArray, expected);
    bool ok = false;
    const QList<SpoolmanSpool> spools = SpoolmanJobs::parseSpools(R"([{"id":1)" + json + "}]", &ok);
    QVERIFY(ok && spools.size() == 1);
    QCOMPARE(QByteArray::fromStdString(spools.first().core.lastUsed), expected);
}

void TestSpoolman::location_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<QString>("expected");
    QTest::newRow("text") << R"(,"location":"Shelf A")"_ba << u"Shelf A"_s;
    QTest::newRow("special letters") << R"(,"location":"K\u00fcche \"2\"")"_ba << u"K\u00fcche \"2\""_s;
    QTest::newRow("empty") << R"(,"location":"")"_ba << QString();
    QTest::newRow("missing") << QByteArray() << QString();
    QTest::newRow("null") << R"(,"location":null)"_ba << QString();
    QTest::newRow("number") << R"(,"location":2)"_ba << QString();
    QTest::newRow("list") << R"(,"location":["Shelf A"])"_ba << QString();
}

void TestSpoolman::location()
{
    QFETCH(QByteArray, json);
    QFETCH(QString, expected);
    bool ok = false;
    const QList<SpoolmanSpool> spools = SpoolmanJobs::parseSpools(R"([{"id":1)" + json + "}]", &ok);
    QVERIFY(ok && spools.size() == 1);
    QCOMPARE(corebridge::fromStd(spools.first().core.location), expected);
}

void TestSpoolman::sortSpools_data()
{
    using osc::spoolman::Order;
    QTest::addColumn<Order>("order");
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<QList<int>>("expected");
    const QByteArray plain = R"([{"id":7},{"id":3},{"id":12}])"_ba;
    QTest::newRow("number") << Order::Number << plain << QList<int>{3, 7, 12};
    QTest::newRow("newest") << Order::Newest << plain << QList<int>{12, 7, 3};
    // Never used: at the end, newest first
    QTest::newRow("last used") << Order::LastUsed << R"([
        {"id":1},{"id":2,"last_used":"2026-12-02T10:00:00Z"},{"id":3,"last_used":"2026-12-30T09:00:00Z"},
        {"id":4,"last_used":"x"},{"id":6,"last_used":"2026-12-30T09:00:01Z"},
        {"id":9,"last_used":"2025-12-31T23:59:59Z"},{"id":5,"last_used":"2026-12-30T09:00:00.5Z"}])"_ba
                               << QList<int>{6, 3, 5, 2, 9, 4, 1};
    QTest::newRow("brand") << Order::Brand << R"([
        {"id":1,"filament":{"name":"Red","material":"PLA"}},
        {"id":2,"filament":{"name":"Red","material":"PLA","vendor":{"name":"Zeta"}}},
        {"id":3,"filament":{"name":"Red","material":"PLA","vendor":{"name":"alpha"}}},
        {"id":4,"filament":{"name":"Blue","material":"PLA","vendor":{"name":"Alpha"}}},
        {"id":5,"filament":{"name":"Black","vendor":{"name":"Alpha"}}},
        {"id":6,"filament":{"name":"Red","material":"ABS","vendor":{"name":"\u00c4lpha"}}},
        {"id":7,"filament":{"name":"Red","material":"PLA","vendor":{"name":"Alpha Two"}}},
        {"id":8},{"id":10,"filament":{"name":"red","material":"pla","vendor":{"name":"ALPHA"}}},
        {"id":9,"filament":{"material":"PLA","vendor":{"name":"Alpha"}}}])"_ba
                            << QList<int>{6, 4, 3, 10, 9, 5, 7, 2, 1, 8};
    QTest::newRow("material") << Order::Material << R"([
        {"id":1,"filament":{"name":"Red","vendor":{"name":"A"}}},
        {"id":2,"filament":{"name":"Red","material":"PLA+","vendor":{"name":"A"}}},
        {"id":3,"filament":{"name":"Red","material":"PLA"}},
        {"id":4,"filament":{"name":"Red","material":"pla","vendor":{"name":"B"}}},
        {"id":5,"filament":{"name":"Red","material":"PETG","vendor":{"name":"Z"}}}])"_ba
                               << QList<int>{5, 4, 3, 2, 1};
    QTest::newRow("location") << Order::Location << R"([
        {"id":1},{"id":2,"location":"Shelf B"},{"id":4,"location":"shelf a"},{"id":3,"location":"Shelf A"},
        {"id":5,"location":""},{"id":6,"location":"\u00d6fen"}])"_ba
                               << QList<int>{6, 3, 4, 2, 1, 5};
    QTest::newRow("least left") << Order::Left << R"([
        {"id":1},{"id":2,"remaining_weight":1000},{"id":3,"remaining_weight":0},{"id":4,"remaining_weight":90.5},
        {"id":6,"remaining_weight":90},{"id":5,"remaining_weight":90},{"id":7,"remaining_weight":null}])"_ba
                                 << QList<int>{3, 5, 6, 4, 2, 1, 7};
    for (const Order order : osc::spoolman::Orders) {
        QTest::addRow("empty list, %s", osc::spoolman::orderId(order)) << order << "[]"_ba << QList<int>{};
        QTest::addRow("one spool, %s", osc::spoolman::orderId(order)) << order << R"([{"id":4}])"_ba << QList<int>{4};
    }
}

void TestSpoolman::sortSpools()
{
    QFETCH(osc::spoolman::Order, order);
    QFETCH(QByteArray, json);
    QFETCH(QList<int>, expected);
    std::vector<osc::spoolman::Spool> spools;
    QVERIFY(SpoolmanClient::parser().spools(corebridge::toBytes(json), &spools));
    for (int i = 0; i < 2; ++i) { // sorted ones stay so
        osc::spoolman::sortSpools(&spools, order);
        QList<int> ids;
        for (const osc::spoolman::Spool &s : spools)
            ids.append(s.id);
        QCOMPARE(ids, expected);
    }
}

// Each number keeps its data
void TestSpoolman::sortKeepsSpools()
{
    constexpr int Count = 3000;
    std::vector<osc::spoolman::Spool> spools;
    for (int id = Count; id > 0; --id) {
        osc::spoolman::Spool spool;
        spool.id = id;
        spool.vendor = "Maker " + std::to_string(id % 7);
        spool.location = "Shelf " + std::to_string(id % 11);
        spool.filament = "Color " + std::to_string(id);
        spool.remainingWeight = id % 13;
        spool.tags = {std::to_string(100000 + id)};
        spools.push_back(std::move(spool));
    }
    for (const osc::spoolman::Order order : osc::spoolman::Orders) {
        osc::spoolman::sortSpools(&spools, order);
        QCOMPARE(spools.size(), std::size_t(Count));
        std::vector<bool> seen(Count + 1);
        for (const osc::spoolman::Spool &s : spools) {
            QVERIFY(s.id > 0 && s.id <= Count && !seen[std::size_t(s.id)]);
            seen[std::size_t(s.id)] = true;
            QCOMPARE(s.vendor, "Maker " + std::to_string(s.id % 7));
            QCOMPARE(s.location, "Shelf " + std::to_string(s.id % 11));
            QCOMPARE(s.filament, "Color " + std::to_string(s.id));
            QCOMPARE(s.tags, std::vector{std::to_string(100000 + s.id)});
        }
    }
}

// The names are in the settings of users
void TestSpoolman::orders()
{
    using osc::spoolman::Order;
    QByteArrayList ids, texts;
    for (const Order order : osc::spoolman::Orders) {
        ids.append(osc::spoolman::orderId(order));
        texts.append(QByteArray::fromStdString(osc::spoolman::orderText(order).render()));
        QCOMPARE(osc::spoolman::orderOf(osc::spoolman::orderId(order)), order);
    }
    QCOMPARE(ids.join(' '), "number newest last_used brand material location left"_ba);
    QCOMPARE(texts.join('|'), "By number|Newest first|Last used first|By brand|By material|By location|"
                              "Least left first"_ba);
    for (const char *id : {"", "LEFT", "x", "number "})
        QCOMPARE(osc::spoolman::orderOf(id), Order::Number);
}

void TestSpoolman::nothingText()
{
    const auto text = [](std::size_t loaded, bool withoutTag, bool searched) {
        return QByteArray::fromStdString(osc::spoolman::nothingText(loaded, withoutTag, searched).render());
    };
    QCOMPARE(text(3, true, false), "Every spool has a tag"_ba);
    QCOMPARE(text(3, true, true), "No spool without tag found"_ba);
    QCOMPARE(text(3, false, true), "No spool found"_ba);
    // A server without spools
    for (const bool withoutTag : {false, true}) {
        for (const bool searched : {false, true})
            QCOMPARE(text(0, withoutTag, searched), "No spool found"_ba);
    }
    osc::spoolman::Spool spool;
    QVERIFY(!spool.isTagged());
    spool.tags = {"04A1B2C3"};
    QVERIFY(spool.isTagged());
}

void TestSpoolman::knownLocations()
{
    using Places = std::vector<std::string>;
    std::vector<osc::spoolman::Spool> spools(6);
    spools[0].location = "Shelf B";
    spools[1].location = "Dry box";
    spools[2].location = "shelf a";
    spools[3].location = "Shelf B";
    spools[4].location = "Drawer";
    const Places all = osc::spoolman::knownLocations({"Voron", "", "Drawer", "Voron"}, spools);
    QCOMPARE(all, (Places{"Voron", "Drawer", "Dry box", "shelf a", "Shelf B"}));
    std::reverse(spools.begin(), spools.end());
    QCOMPARE(osc::spoolman::knownLocations({"Voron", "", "Drawer", "Voron"}, spools), all);
    QCOMPARE(osc::spoolman::knownLocations({}, spools), (Places{"Drawer", "Dry box", "shelf a", "Shelf B"}));
    QCOMPARE(osc::spoolman::knownLocations({"B", "A"}, {}), (Places{"B", "A"}));
    QVERIFY(osc::spoolman::knownLocations({}, {}).empty());
}

void TestSpoolman::flowScan_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<int>("spool"); // 0: none
    QTest::addColumn<int>("filament");
    QTest::newRow("spool") << R"({"uid":"04A1B2C3","reader_id":"x","created":false,"matched_filament_id":null,
        "matched_spool_id":17,"spool":{"id":17,"remaining_weight":215,"archived":true,
        "filament":{"id":2,"name":"Chalky Blue"},"tags":[{"uid":"04A1B2C3"}]}})"_ba << 17 << 0;
    QTest::newRow("filament") << R"({"uid":"04A1B2C3","matched_spool_id":null,"matched_filament_id":7,
        "filament":{"id":7,"tags":[{"uid":"AABB"},{"uid":"04:a1:b2:c3"}]}})"_ba << 0 << 7;
    QTest::newRow("not linked") << R"({"uid":"04A1B2C3","matched_spool_id":null,"matched_filament_id":null})"_ba
                                << 0 << 0;
    QTest::newRow("nulls") << R"({"uid":"04A1B2C3","spool":null,"filament":null})"_ba << 0 << 0;
    // Not trusted: another tag's spool
    QTest::newRow("other tag") << R"({"uid":"04A1B2C3","matched_spool_id":17,
        "spool":{"id":17,"tags":[{"uid":"04A1B2C4"}]}})"_ba << 0 << 0;
    QTest::newRow("no tags") << R"({"uid":"04A1B2C3","matched_spool_id":17,"spool":{"id":17}})"_ba << 0 << 0;
}

// One request, twice with the same flow
void TestSpoolman::flowScan()
{
    QFETCH(QByteArray, json);
    QFETCH(int, spool);
    QFETCH(int, filament);
    using Kind = Flow::Next::Kind;
    Flow flow(SpoolmanClient::parser());
    for (const char *reader : {"omnispool-1a2b3c", ""}) {
        flow.scan("04:a1:b2:c3", reader);
        QVERIFY(flow.begin({}).kind == Kind::Login);
        Flow::Next next = flow.loggedIn();
        QVERIFY(next.kind == Kind::Send);
        QCOMPARE(next.request.verb, "POST");
        QCOMPARE(next.request.path, "/api/v1/tag/scan");
        QVERIFY(next.request.query.empty());
        QCOMPARE(next.request.body, *reader ? R"({"reader_id":"omnispool-1a2b3c","uid":"04A1B2C3"})"
                                            : R"({"uid":"04A1B2C3"})");
        next = flow.answered(answered(200, json.constData()));
        QVERIFY(next.kind == Kind::Finished && next.log.empty());
        const Flow::Outcome outcome = flow.takeOutcome();
        QVERIFY(outcome.ok() && outcome.message.isEmpty());
        QCOMPARE(outcome.spools.empty() ? 0 : outcome.spools.front().id, spool);
        QCOMPARE(outcome.filaments.empty() ? 0 : outcome.filaments.front().id, filament);
        if (spool)
            QVERIFY(outcome.spools.front().archived && outcome.spools.front().remainingWeight == 215.);
    }
}

void TestSpoolman::flowScanInvalid_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("page") << "<html></html>"_ba;
    QTest::newRow("list") << "[]"_ba;
    QTest::newRow("no uid") << R"({"matched_spool_id":null,"matched_filament_id":null})"_ba;
    QTest::newRow("uid number") << R"({"uid":4})"_ba;
    QTest::newRow("spool text") << R"({"uid":"04A1B2C3","matched_spool_id":17,"spool":"17"})"_ba;
    QTest::newRow("spool without id") << R"({"uid":"04A1B2C3","matched_spool_id":17,"spool":{}})"_ba;
    QTest::newRow("spool missing") << R"({"uid":"04A1B2C3","matched_spool_id":17})"_ba;
    QTest::newRow("spool not matched") << R"({"uid":"04A1B2C3","spool":{"id":17}})"_ba;
    QTest::newRow("filament list") << R"({"uid":"04A1B2C3","matched_filament_id":7,"filament":[]})"_ba;
    QTest::newRow("filament missing") << R"({"uid":"04A1B2C3","matched_filament_id":7,"filament":null})"_ba;
}

void TestSpoolman::flowScanInvalid()
{
    QFETCH(QByteArray, json);
    Flow flow(SpoolmanClient::parser());
    flow.scan("04A1B2C3", {});
    flow.begin({});
    flow.loggedIn();
    QVERIFY(flow.answered(answered(200, json.constData())).kind == Flow::Next::Kind::Finished);
    QCOMPARE(flow.outcome().code, "bad_reply");
    QVERIFY(flow.outcome().spools.empty() && flow.outcome().filaments.empty());
}

void TestSpoolman::flowScanFails()
{
    using Kind = Flow::Next::Kind;
    Flow flow(SpoolmanClient::parser());
    const auto ask = [&flow] {
        flow.begin({});
        return flow.loggedIn();
    };
    // No request without a tag
    for (const char *uid : {"", "04A", "xyz"}) {
        flow.scan(uid, "r");
        QVERIFY(ask().kind == Kind::Finished);
        QCOMPARE(flow.outcome().code, "invalid_argument");
        QVERIFY(!flow.outcome().sent);
    }
    flow.scan("04A1B2C3", "r");
    // Older servers do not know it: which version?
    ask();
    Flow::Next next = flow.answered(answered(404, R"({"detail":"Not Found"})"));
    QVERIFY(next.kind == Kind::Send);
    QCOMPARE(next.request.verb + ' ' + next.request.path, "GET /api/v1/info");
    QVERIFY(flow.answered(answered(200, R"({"version":"0.26.1"})")).kind == Kind::Finished);
    QCOMPARE(flow.outcome().code, "too_old");
    QCOMPARE(flow.outcome().message.render(), "Spoolman 0.27.0 or newer is needed (this server: 0.26.1).");
    // New enough, or no Spoolman at all
    for (const auto &[status, body, code] : {std::tuple{200, R"({"version":"0.27.1"})", "http"},
                                             std::tuple{404, "", "http"}, std::tuple{200, "<html>", "bad_reply"}}) {
        ask();
        flow.answered(answered(404));
        QVERIFY(flow.answered(answered(status, body)).kind == Kind::Finished);
        QCOMPARE(flow.outcome().code, code);
    }
    ask();
    flow.answered(answered(404));
    flow.answered(answered(200, R"({"version":"0.27.1"})"));
    QCOMPARE(flow.outcome().httpStatus, 404);
    QCOMPARE(flow.outcome().message.render(), "The Spoolman server answered with HTTP 404.");
    for (const int status : {302, 400, 401, 500}) {
        ask();
        QVERIFY(flow.answered(answered(status)).kind == Kind::Finished);
        QCOMPARE(flow.outcome().code, "http");
        QCOMPARE(flow.outcome().httpStatus, status);
    }
    // It changes nothing: no "maybe saved"
    for (const auto &[kind, code] : {std::pair{Response::Kind::Timeout, "timeout"},
                                     std::pair{Response::Kind::Unreachable, "network"}}) {
        ask();
        QVERIFY(flow.answered({kind, 0, {}, {}, osc::Text("", "10")}).kind == Kind::Finished);
        QCOMPARE(flow.outcome().code, code);
        QVERIFY(!flow.outcome().sent && !flow.outcome().message.isEmpty());
    }
}

void TestSpoolman::flowLocations_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<QStringList>("expected");
    const QStringList none;
    QTest::newRow("some") << 200 << R"({"value":"[\"Shelf B\", \"Dry box\"]","is_set":true,"type":"array"})"_ba
                          << QStringList{u"Shelf B"_s, u"Dry box"_s};
    QTest::newRow("special letters") << 200 << R"({"value":"[\"K\u00fcche, \\\"2\\\"\",\"a\\\\b]\"]"})"_ba
                                     << QStringList{u"K\u00fcche, \"2\""_s, u"a\\b]"_s};
    QTest::newRow("not set") << 200 << R"({"value":"[]","is_set":false,"type":"array"})"_ba << none;
    QTest::newRow("no texts") << 200 << R"({"value":"[1,null,\"Shelf\",{\"a\":1},[\"b\"],\"\"]"})"_ba
                              << QStringList{u"Shelf"_s};
    QTest::newRow("cut off") << 200 << R"({"value":"[\"Shelf\",\"Dr"})"_ba << none;
    QTest::newRow("no list") << 200 << R"({"value":"Shelf"})"_ba << none;
    QTest::newRow("empty text") << 200 << R"({"value":""})"_ba << none;
    QTest::newRow("value is a list") << 200 << R"({"value":["Shelf"]})"_ba << none;
    QTest::newRow("no value") << 200 << "{}"_ba << none;
    QTest::newRow("no object") << 200 << "[]"_ba << none;
    QTest::newRow("page") << 200 << "<html></html>"_ba << none;
    QTest::newRow("unknown setting") << 404 << R"({"message":"no such setting"})"_ba << none;
    QTest::newRow("server error") << 500 << QByteArray() << none;
}

// Without Spoolman's list: the spools' places are left
void TestSpoolman::flowLocations()
{
    QFETCH(int, status);
    QFETCH(QByteArray, json);
    QFETCH(QStringList, expected);
    using Kind = Flow::Next::Kind;
    Flow flow(SpoolmanClient::parser());
    flow.locations();
    for (int i = 0; i < 2; ++i) {
        QVERIFY(flow.begin({}).kind == Kind::Login);
        const Flow::Next next = flow.loggedIn();
        QCOMPARE(next.request.verb + ' ' + next.request.path, "GET /api/v1/setting/locations");
        QVERIFY(next.request.query.empty() && next.request.body.empty());
        QVERIFY(flow.answered(answered(status, json.constData())).kind == Kind::Finished);
        QVERIFY(flow.outcome().ok() && flow.outcome().message.isEmpty());
        QCOMPARE(corebridge::toQStringList(flow.outcome().locations), expected);
    }
}

void TestSpoolman::flowLocationsFails()
{
    Flow flow(SpoolmanClient::parser());
    flow.locations();
    for (const auto &[kind, code] : {std::pair{Response::Kind::Timeout, "timeout"},
                                     std::pair{Response::Kind::Unreachable, "network"}}) {
        flow.begin({});
        flow.loggedIn();
        QVERIFY(flow.answered({kind, 0, {}, {}, osc::Text("", "10")}).kind == Flow::Next::Kind::Finished);
        QCOMPARE(flow.outcome().code, code);
        QVERIFY(flow.outcome().locations.empty());
        QVERIFY(!flow.outcome().sent && !flow.outcome().message.isEmpty());
    }
}

void TestSpoolman::flowRelocate_data()
{
    QTest::addColumn<QString>("place");
    QTest::addColumn<QString>("sent");
    QTest::addColumn<QString>("message");
    const QString long64(int(osc::spoolman::MaxLocation), u'\u00fc');
    QTest::newRow("new place") << u"Shelf 2"_s << u"Shelf 2"_s << u"Location of spool 17: Shelf 2"_s;
    QTest::newRow("special letters") << u"K\u00fcche \"2\" \\"_s << u"K\u00fcche \"2\" \\"_s
                                     << u"Location of spool 17: K\u00fcche \"2\" \\"_s;
    QTest::newRow("64 letters") << long64 << long64 << u"Location of spool 17: "_s + long64;
    QTest::newRow("spaces around") << u"  Shelf 2 "_s << u"Shelf 2"_s << u"Location of spool 17: Shelf 2"_s;
    QTest::newRow("none") << QString() << QString() << u"Spool 17 has no location now."_s;
    QTest::newRow("only spaces") << u"   "_s << QString() << u"Spool 17 has no location now."_s;
}

// One field, nothing else of the spool
void TestSpoolman::flowRelocate()
{
    QFETCH(QString, place);
    QFETCH(QString, sent);
    QFETCH(QString, message);
    using Kind = Flow::Next::Kind;
    Flow flow(SpoolmanClient::parser());
    flow.relocate(17, corebridge::toStd(place));
    QVERIFY(flow.begin({}).kind == Kind::Login); // no question
    const Flow::Next next = flow.loggedIn();
    QCOMPARE(next.request.verb, "PATCH");
    QCOMPARE(next.request.path, "/api/v1/spool/17");
    QCOMPARE(QJsonDocument::fromJson(QByteArray::fromStdString(next.request.body)).object(),
             (QJsonObject{{u"location"_s, sent}}));
    QVERIFY(flow.answered(answered(200, R"({"id":17})")).kind == Kind::Finished);
    QVERIFY(flow.outcome().ok() && flow.outcome().sent);
    QCOMPARE(corebridge::fromStd(flow.outcome().message.render()), message);
}

void TestSpoolman::flowRelocateFails()
{
    using Kind = Flow::Next::Kind;
    Flow flow(SpoolmanClient::parser());
    flow.relocate(17, "Shelf 2");
    const auto end = [&flow](const Response &response) {
        flow.begin({});
        flow.loggedIn();
        return flow.answered(response).kind == Kind::Finished;
    };
    for (const int status : {404, 422, 500}) {
        QVERIFY(end(answered(status, R"({"message":"no"})")));
        QCOMPARE(flow.outcome().code, "http");
        QCOMPARE(flow.outcome().httpStatus, status);
        QVERIFY(flow.outcome().sent);
    }
    // No answer in time: it may be saved
    QVERIFY(end({Response::Kind::Timeout, 0, {}, {}, osc::Text("", "10")}));
    QCOMPARE(flow.outcome().code, "timeout");
    QVERIFY(flow.outcome().sent);
    QVERIFY(end({Response::Kind::Unreachable, 0, {}, {}, osc::Text("", "x")}));
    QCOMPARE(flow.outcome().code, "network");
    QVERIFY(!flow.outcome().sent);
    // After a weighing with the same flow
    osc::spoolman::Spool spool;
    spool.id = 5;
    spool.fullWeight = 1000;
    flow.weigh(spool, 408, 193);
    QVERIFY(!end(answered(200, "{}")));
    flow.relocate(17, "Shelf 2");
    QVERIFY(end(answered(200, "{}")));
    QVERIFY(flow.outcome().ok());
}

// Both through the Qt part
void TestSpoolman::linkLocations()
{
    SpoolmanLink link(nullptr); // would crash on a question
    link.setServer(m_fake->url());
    m_fake->reply(200, R"({"value":"[\"Shelf B\"]"})"_ba);
    SpoolmanLink::Result result;
    bool done = false;
    const auto take = [&](const SpoolmanLink::Result &r) {
        result = r;
        done = true;
    };
    link.locations(take);
    QTRY_VERIFY(done);
    QVERIFY(result.ok());
    QCOMPARE(result.locations, QStringList{u"Shelf B"_s});
    done = false;
    m_fake->reply(200, R"({"id":17})"_ba);
    link.relocate(17, u"K\u00fcche"_s, take);
    QTRY_VERIFY(done);
    QVERIFY(result.ok() && result.sent && result.locations.isEmpty());
    QCOMPARE(result.message, u"Location of spool 17: K\u00fcche"_s);
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/setting/locations"_ba, "PATCH /api/v1/spool/17"_ba}));
    QCOMPARE(m_fake->requests.last().body, R"({"location":"K)" "\xC3\xBC" R"(che"})");
}

// ---------------------------------------------------------------------------
// Client against the fake server
// ---------------------------------------------------------------------------
void TestSpoolman::checkServer()
{
    m_fake->reply(200, Info027);
    SpoolmanJobs::Result result;
    QString version;
    bool done = false;
    m_client->checkServer([&](const SpoolmanJobs::Result &r, const QString &v) {
        result = r;
        version = v;
        done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY2(result.ok(), qPrintable(result.message));
    QCOMPARE(result.httpStatus, 200);
    QCOMPARE(version, u"0.27.1"_s);
    QCOMPARE(m_fake->lines(), QByteArrayList{"GET /api/v1/info"_ba});
    const auto &headers = m_fake->requests.first().headers;
    QCOMPARE(headers.value("accept"_ba), "application/json"_ba);
    QVERIFY(!headers.contains("authorization"_ba));
    QVERIFY(!headers.contains("origin"_ba));
}

void TestSpoolman::basePath()
{
    QVERIFY(m_client->setServer(m_fake->url(u"/tools/spoolman/"_s)));
    m_fake->reply(200, Info027);
    bool done = false;
    m_client->checkServer([&](const SpoolmanJobs::Result &, const QString &) { done = true; });
    QTRY_VERIFY(done);
    QCOMPARE(m_fake->lines(), QByteArrayList{"GET /tools/spoolman/api/v1/info"_ba});
}

void TestSpoolman::fetchSpools()
{
    m_fake->reply(200, SpoolList, "x-total-count: 2\r\n"_ba);
    SpoolmanJobs::Result result;
    QList<SpoolmanSpool> spools;
    bool done = false;
    m_client->fetchSpools(false, [&](const SpoolmanJobs::Result &r,
                                     const QList<SpoolmanSpool> &s) {
        result = r;
        spools = s;
        done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY2(result.ok(), qPrintable(result.message));
    QCOMPARE(spools.size(), 2);
    QCOMPARE(spools.at(1).archived, true);
    QCOMPARE(m_fake->lines(), QByteArrayList{"GET /api/v1/spool"_ba});
}

void TestSpoolman::fetchArchived()
{
    m_fake->reply(200, "[]"_ba);
    bool done = false;
    m_client->fetchSpools(true, [&](const SpoolmanJobs::Result &r,
                                    const QList<SpoolmanSpool> &s) {
        QVERIFY(r.ok());
        QVERIFY(s.isEmpty());
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(m_fake->lines(), QByteArrayList{"GET /api/v1/spool?allow_archived=true"_ba});
}

void TestSpoolman::linkTooOld_data()
{
    QTest::addColumn<QByteArray>("info");
    QTest::addColumn<QString>("shown");
    QTest::newRow("0.26.1") << R"({"version":"0.26.1"})"_ba << u"0.26.1"_s;
    QTest::newRow("unknown") << R"({"version":"unknown"})"_ba << u"unknown"_s;
    QTest::newRow("empty") << R"({"version":""})"_ba << u"unknown"_s;
    QTest::newRow("pre-release") << R"({"version":"0.27.0-dev"})"_ba << u"0.27.0-dev"_s;
}

void TestSpoolman::linkTooOld()
{
    QFETCH(QByteArray, info);
    QFETCH(QString, shown);
    m_fake->reply(200, info);
    const SpoolmanJobs::Result r = linkAndWait(5, Uid);
    QCOMPARE(r.error, SpoolmanJobs::Error::TooOld);
    QCOMPARE(r.httpStatus, 0);
    QCOMPARE(r.message, u"Spoolman 0.27.0 or newer is needed (this server: %1)."_s.arg(shown));
    // No POST to an old server
    QCOMPARE(m_fake->lines(), QByteArrayList{"GET /api/v1/info"_ba});
}

void TestSpoolman::moveTooOld_data()
{
    linkTooOld_data();
}

void TestSpoolman::moveTooOld()
{
    QFETCH(QByteArray, info);
    QFETCH(QString, shown);
    QSignalSpy log(m_client, &SpoolmanJobs::logMessage);
    m_fake->reply(200, info);
    SpoolmanClient::Holder from;
    from.spoolId = 3;
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->moveTag(from, 5, Uid, {}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::TooOld);
    QCOMPARE(result.message,
             u"Spoolman 0.27.0 or newer is needed (this server: %1)."_s.arg(shown));
    QCOMPARE(result.httpStatus, 0);
    // No DELETE to an old server
    QCOMPARE(m_fake->lines(), QByteArrayList{"GET /api/v1/info"_ba});
    QCOMPARE(log.size(), 0);
}

void TestSpoolman::linkCreated()
{
    m_fake->reply(200, Info027);
    m_fake->reply(201, R"({"uid":"04A1B2C3D4E5F6","added":"2026-01-01T00:00:00Z"})"_ba);
    const SpoolmanJobs::Result r = linkAndWait(5, u"04:a1:b2:c3:d4:e5:f6"_s);
    QVERIFY2(r.ok(), qPrintable(r.message));
    QCOMPARE(r.httpStatus, 201);
    QCOMPARE(m_fake->lines(),
             (QByteArrayList{"GET /api/v1/info"_ba, "POST /api/v1/spool/5/tag"_ba}));
    const FakeSpoolman::Request &post = m_fake->requests.at(1);
    QCOMPARE(post.body, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    QCOMPARE(post.headers.value("content-type"_ba), "application/json"_ba);
    QVERIFY(!post.headers.contains("origin"_ba));
    QVERIFY(!post.headers.contains("authorization"_ba));
}

void TestSpoolman::linkWithFormat()
{
    m_fake->reply(200, Info027);
    m_fake->reply(201, R"({"uid":"04A1B2C3D4E5F6","format":"ntag"})"_ba);
    QVERIFY(linkAndWait(5, Uid, u"ntag"_s).ok());
    QCOMPARE(m_fake->requests.at(1).body, R"({"format":"ntag","uid":"04A1B2C3D4E5F6"})"_ba);
}

void TestSpoolman::linkConflictSpool()
{
    m_fake->reply(200, Info027);
    m_fake->reply(409, R"({"message":"Tag 04A1B2C3D4E5F6 is already linked to spool 3.",)"
                       R"("spool_id":3,"filament_id":null})"_ba);
    const SpoolmanJobs::Result r = linkAndWait(5, Uid);
    QCOMPARE(r.error, SpoolmanJobs::Error::Conflict);
    QCOMPARE(r.httpStatus, 409);
    QCOMPARE(r.holder.spoolId, 3);
    QCOMPARE(r.holder.filamentId, 0);
    QVERIFY(r.holder.isValid());
    QCOMPARE(r.message, u"Tag 04A1B2C3D4E5F6 is already linked to spool 3."_s);
}

void TestSpoolman::linkConflictFilament()
{
    m_fake->reply(200, Info027);
    m_fake->reply(409, R"({"message":"Tag 04A1B2C3D4E5F6 is already linked to filament 7.",)"
                       R"("spool_id":null,"filament_id":7})"_ba);
    const SpoolmanJobs::Result r = linkAndWait(5, Uid);
    QCOMPARE(r.error, SpoolmanJobs::Error::Conflict);
    QCOMPARE(r.holder.spoolId, 0);
    QCOMPARE(r.holder.filamentId, 7);
    QCOMPARE(r.message, u"Tag 04A1B2C3D4E5F6 is already linked to filament 7."_s);
}

void TestSpoolman::linkConflictWithoutHolder()
{
    m_fake->reply(200, Info027);
    m_fake->reply(409, R"({"message":"Tag 04A1B2C3D4E5F6 is already linked to location A.",)"
                       R"("spool_id":null,"filament_id":null})"_ba);
    const SpoolmanJobs::Result r = linkAndWait(5, Uid);
    QCOMPARE(r.error, SpoolmanJobs::Error::Conflict);
    QVERIFY(!r.holder.isValid());
    QVERIFY(r.message.contains(u"location A"_s));

    // Holder id of the wrong type is ignored
    m_fake->reply(200, Info027);
    m_fake->reply(409, R"({"message":"x","spool_id":"3","filament_id":-7})"_ba);
    const SpoolmanJobs::Result bad = linkAndWait(5, Uid);
    QCOMPARE(bad.error, SpoolmanJobs::Error::Conflict);
    QVERIFY(!bad.holder.isValid());
}

void TestSpoolman::linkInvalidInput()
{
    QCOMPARE(linkAndWait(5, u"04A"_s).error, SpoolmanJobs::Error::Input);
    QCOMPARE(linkAndWait(0, Uid).error, SpoolmanJobs::Error::Input);
    QCOMPARE(linkAndWait(-1, Uid).error, SpoolmanJobs::Error::Input);
    QVERIFY(m_fake->requests.isEmpty());
}

void TestSpoolman::moveFromSpool()
{
    QSignalSpy log(m_client, &SpoolmanJobs::logMessage);
    m_fake->reply(200, Info027);
    m_fake->reply(204);
    m_fake->reply(201, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    SpoolmanClient::Holder from;
    from.spoolId = 3;
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->moveTag(from, 5, Uid, {}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY2(result.ok(), qPrintable(result.message));
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba,
                                              "DELETE /api/v1/spool/3/tag/04A1B2C3D4E5F6"_ba,
                                              "POST /api/v1/spool/5/tag"_ba}));
    QCOMPARE(m_fake->requests.at(2).body, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    QVERIFY(log.isEmpty()); // the caller tells the end
}

void TestSpoolman::moveFromFilament()
{
    QSignalSpy log(m_client, &SpoolmanJobs::logMessage);
    m_fake->reply(200, Info027);
    m_fake->reply(204);
    m_fake->reply(201, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    SpoolmanClient::Holder from;
    from.filamentId = 7;
    bool done = false;
    m_client->moveTag(from, 5, Uid, {}, [&](const SpoolmanJobs::Result &r) {
        QVERIFY(r.ok());
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba,
                                              "DELETE /api/v1/filament/7/tag/04A1B2C3D4E5F6"_ba,
                                              "POST /api/v1/spool/5/tag"_ba}));
}

void TestSpoolman::moveUnlinkFails()
{
    m_fake->reply(200, Info027);
    m_fake->reply(404, R"({"message":"Spool 3 has no tag with UID 04A1B2C3D4E5F6."})"_ba);
    SpoolmanClient::Holder from;
    from.spoolId = 3;
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->moveTag(from, 5, Uid, {}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Http);
    QCOMPARE(result.httpStatus, 404);
    QVERIFY(result.message.contains(u"Spool 3 has no tag"_s));
    // No link after a failed unlink
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba,
                                              "DELETE /api/v1/spool/3/tag/04A1B2C3D4E5F6"_ba}));

    // Without holder nothing is sent
    done = false;
    m_client->moveTag(SpoolmanClient::Holder(), 5, Uid, {}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QVERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Input);
    QCOMPARE(m_fake->requests.size(), 2);
}

void TestSpoolman::moveLinkFails()
{
    m_fake->reply(200, Info027);
    m_fake->reply(204);
    m_fake->reply(500, R"({"message":"database locked"})"_ba);
    SpoolmanClient::Holder from;
    from.spoolId = 3;
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->moveTag(from, 5, Uid, {}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Http);
    QCOMPARE(result.httpStatus, 500);
    QVERIFY(result.message.contains(u"not linked to anything"_s));
    QVERIFY(result.message.contains(u"database locked"_s));
    QCOMPARE(m_fake->requests.size(), 3);
}

void TestSpoolman::unlink()
{
    QSignalSpy log(m_client, &SpoolmanJobs::logMessage);
    m_fake->reply(200, Info027);
    m_fake->reply(204);
    m_fake->reply(204);
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->unlinkTags(5, {Uid, u"aa:bb"_s}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY2(result.ok(), qPrintable(result.message));
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba,
                                              "DELETE /api/v1/spool/5/tag/04A1B2C3D4E5F6"_ba,
                                              "DELETE /api/v1/spool/5/tag/AABB"_ba}));
    QCOMPARE(log.size(), 2);
    QCOMPARE(log.at(1).at(0).toString(), u"Tag AABB unlinked from spool 5."_s);
}

void TestSpoolman::unlinkNotFound()
{
    // Removed meanwhile: the others still go
    QSignalSpy log(m_client, &SpoolmanJobs::logMessage);
    m_fake->reply(200, Info027);
    m_fake->reply(404, R"({"message":"Spool 5 has no tag with UID 04A1B2C3D4E5F6."})"_ba);
    m_fake->reply(204);
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->unlinkTags(5, {Uid, u"AABB"_s}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY2(result.ok(), qPrintable(result.message));
    QCOMPARE(m_fake->lines().mid(1), (QByteArrayList{"DELETE /api/v1/spool/5/tag/04A1B2C3D4E5F6"_ba,
                                                     "DELETE /api/v1/spool/5/tag/AABB"_ba}));
    QCOMPARE(log.size(), 2);
    QCOMPARE(log.at(0).at(0).toString(), u"Tag 04A1B2C3D4E5F6 was no longer linked to spool 5."_s);
    QCOMPARE(log.at(1).at(0).toString(), u"Tag AABB unlinked from spool 5."_s);

    // Other errors: stops at the first
    m_fake->requests.clear();
    m_fake->reply(200, Info027);
    m_fake->reply(500, R"({"message":"boom"})"_ba);
    done = false;
    m_client->unlinkTags(5, {Uid, u"AABB"_s}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Http);
    QCOMPARE(result.httpStatus, 500);
    QVERIFY(result.message.contains(u"boom"_s));
    QCOMPARE(m_fake->requests.size(), 2);

    done = false;
    m_client->unlinkTags(5, {}, [&](const SpoolmanJobs::Result &r) {
        result = r;
        done = true;
    });
    QVERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::NotLinked);
    QCOMPARE(m_fake->requests.size(), 2);
}

void TestSpoolman::findByTag()
{
    // Old servers ignore "tag": filter on tags[].uid
    m_fake->reply(200, Info027);
    m_fake->reply(200, R"([{"id":7,"tags":[{"uid":"AABB"}]},
                           {"id":5,"tags":[{"uid":"04:a1:b2:c3:d4:e5:f6"}]},
                           {"id":8}])"_ba);
    SpoolmanJobs::Result result;
    QList<SpoolmanSpool> spools;
    bool done = false;
    m_client->findSpoolsByTag(u"04-a1-b2-c3-d4-e5-f6"_s,
                              [&](const SpoolmanJobs::Result &r,
                                  const QList<SpoolmanSpool> &s) {
        result = r;
        spools = s;
        done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY2(result.ok(), qPrintable(result.message));
    QCOMPARE(spools.size(), 1);
    QCOMPARE(spools.first().id, 5);
    QCOMPARE(m_fake->lines(),
             (QByteArrayList{"GET /api/v1/info"_ba,
                             "GET /api/v1/spool?tag=04A1B2C3D4E5F6&allow_archived=true"_ba}));

    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    done = false;
    m_client->findSpoolsByTag(u"AABB"_s, [&](const SpoolmanJobs::Result &r,
                                            const QList<SpoolmanSpool> &s) {
        result = r;
        spools = s;
        done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY(result.ok());
    QVERIFY(spools.isEmpty());
}

void TestSpoolman::findInvalidUid()
{
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->findSpoolsByTag(u"XYZ"_s, [&](const SpoolmanJobs::Result &r,
                                           const QList<SpoolmanSpool> &) {
        result = r;
        done = true;
    });
    QVERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Input);
    QVERIFY(m_fake->requests.isEmpty());
}

void TestSpoolman::findFilamentByTag()
{
    // Old servers ignore "tag": filter on tags[].uid
    m_fake->reply(200, Info027);
    m_fake->reply(200, FilamentList);
    SpoolmanJobs::Result result;
    QList<SpoolmanFilament> filaments;
    bool done = false;
    const auto store = [&](const SpoolmanJobs::Result &r, const QList<SpoolmanFilament> &f) {
        result = r;
        filaments = f;
        done = true;
    };
    m_client->findFilamentsByTag(u"04-a1-b2-c3-d4-e5-f6"_s, store);
    QTRY_VERIFY(done);
    QVERIFY2(result.ok(), qPrintable(result.message));
    QCOMPARE(filaments.size(), 1);
    QCOMPARE(filaments.first().id, 7);
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba,
                                              "GET /api/v1/filament?tag=04A1B2C3D4E5F6"_ba}));

    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    done = false;
    m_client->findFilamentsByTag(Uid, store);
    QTRY_VERIFY(done);
    QVERIFY(result.ok());
    QVERIFY(filaments.isEmpty());
}

void TestSpoolman::findFilamentInvalid()
{
    SpoolmanJobs::Result result;
    QList<SpoolmanFilament> filaments;
    bool done = false;
    const auto store = [&](const SpoolmanJobs::Result &r, const QList<SpoolmanFilament> &f) {
        result = r;
        filaments = f;
        done = true;
    };
    m_client->findFilamentsByTag(u"XYZ"_s, store);
    QVERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Input);
    QVERIFY(m_fake->requests.isEmpty());

    // Old server: no request with the tag
    m_fake->reply(200, R"({"version":"0.26.1"})"_ba);
    done = false;
    m_client->findFilamentsByTag(Uid, store);
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::TooOld);
    QCOMPARE(m_fake->lines(), QByteArrayList{"GET /api/v1/info"_ba});

    // Spoolman rejects the UID
    m_fake->reply(200, Info027);
    m_fake->reply(400, R"({"message":"Tag UID must be hexadecimal."})"_ba);
    done = false;
    m_client->findFilamentsByTag(Uid, store);
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Http);
    QCOMPARE(result.httpStatus, 400);
    QCOMPARE(result.message,
             u"The Spoolman server answered with HTTP 400: Tag UID must be hexadecimal."_s);

    // Broken body
    m_fake->reply(200, Info027);
    m_fake->reply(200, R"([{"id":7,"tags":{}}])"_ba);
    done = false;
    m_client->findFilamentsByTag(Uid, store);
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::BadReply);
    QVERIFY(filaments.isEmpty());
}

void TestSpoolman::basicAuth_data()
{
    QTest::addColumn<QString>("user");
    QTest::addColumn<QString>("password");
    QTest::addColumn<QByteArray>("header");
    QTest::newRow("ascii") << u"alice"_s << u"s3cret"_s << "Basic YWxpY2U6czNjcmV0"_ba;
    QTest::newRow("utf-8, colon") << u"björn"_s << u"pä:ss"_s << "Basic YmrDtnJuOnDDpDpzcw=="_ba;
}

void TestSpoolman::basicAuth()
{
    QFETCH(QString, user);
    QFETCH(QString, password);
    QFETCH(QByteArray, header);
    m_client->setUser(user);
    m_client->setPassword(password);
    m_fake->reply(200, Info027);
    m_fake->reply(201, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    QVERIFY(linkAndWait(5, Uid).ok());
    QCOMPARE(m_fake->requests.size(), 2);
    for (const FakeSpoolman::Request &r : std::as_const(m_fake->requests))
        QCOMPARE(r.headers.value("authorization"_ba), header);
}

void TestSpoolman::noAuthWithoutUser()
{
    // A password alone sends nothing
    m_client->setPassword(u"s3cret"_s);
    m_fake->reply(200, Info027);
    bool done = false;
    m_client->checkServer([&](const SpoolmanJobs::Result &, const QString &) { done = true; });
    QTRY_VERIFY(done);
    QVERIFY(!m_fake->requests.first().headers.contains("authorization"_ba));

    // Clearing the user stops sending it
    m_client->setUser(u"alice"_s);
    m_client->setUser(QString());
    m_fake->reply(200, Info027);
    done = false;
    m_client->checkServer([&](const SpoolmanJobs::Result &, const QString &) { done = true; });
    QTRY_VERIFY(done);
    QVERIFY(!m_fake->requests.at(1).headers.contains("authorization"_ba));
}

void TestSpoolman::wrongPassword()
{
    // Reverse proxy refusing the login
    m_client->setUser(u"alice"_s);
    m_client->setPassword(u"wrong"_s);
    m_fake->reply(401, "denied"_ba, "WWW-Authenticate: Basic realm=\"spoolman\"\r\n"_ba);
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->checkServer([&](const SpoolmanJobs::Result &r, const QString &) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Http);
    QCOMPARE(result.httpStatus, 401);
    QCOMPARE(result.message, u"The Spoolman server answered with HTTP 401: Unauthorized"_s);
    QVERIFY(!result.message.contains(u"wrong"_s));
    QCOMPARE(m_fake->requests.size(), 1);
}

void TestSpoolman::malformedJson_data()
{
    QTest::addColumn<QByteArray>("info");
    QTest::newRow("truncated") << R"({"version":)"_ba;
    QTest::newRow("html") << "<html>Spoolman</html>"_ba;
    QTest::newRow("array") << R"(["0.27.1"])"_ba;
    QTest::newRow("version number") << R"({"version":27})"_ba;
    QTest::newRow("no version") << R"({"debug_mode":false})"_ba;
    QTest::newRow("empty body") << QByteArray();
}

void TestSpoolman::malformedJson()
{
    QFETCH(QByteArray, info);
    m_fake->reply(200, info);
    const SpoolmanJobs::Result r = linkAndWait(5, Uid);
    QCOMPARE(r.error, SpoolmanJobs::Error::BadReply);
    QCOMPARE(r.message, u"Unexpected reply from the Spoolman server."_s);
    QCOMPARE(m_fake->requests.size(), 1);

    // Spool list with a broken body
    m_fake->reply(200, R"([{"id":"x"}])"_ba);
    SpoolmanJobs::Result list;
    bool done = false;
    m_client->fetchSpools(false, [&](const SpoolmanJobs::Result &res,
                                     const QList<SpoolmanSpool> &spools) {
        list = res;
        QVERIFY(spools.isEmpty());
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(list.error, SpoolmanJobs::Error::BadReply);
}

void TestSpoolman::httpError_data()
{
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<QString>("expected");
    QTest::newRow("spoolman message") << R"({"message":"boom"})"_ba
                                      << u"The Spoolman server answered with HTTP 500: boom"_s;
    QTest::newRow("no json") << "oops"_ba
                             << u"The Spoolman server answered with HTTP 500: "
                                "Internal Server Error"_s;
}

void TestSpoolman::httpError()
{
    QFETCH(QByteArray, body);
    QFETCH(QString, expected);
    m_fake->reply(500, body);
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->fetchSpools(false, [&](const SpoolmanJobs::Result &r,
                                     const QList<SpoolmanSpool> &) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Http);
    QCOMPARE(result.httpStatus, 500);
    QCOMPARE(result.message, expected);
}

void TestSpoolman::redirectNotFollowed()
{
    m_client->setUser(u"alice"_s);
    m_fake->reply(302, {}, "Location: http://127.0.0.1:1/api/v1/info\r\n"_ba);
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->checkServer([&](const SpoolmanJobs::Result &r, const QString &) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Http);
    QCOMPARE(result.httpStatus, 302);
    QVERIFY(result.message.contains(u"http://127.0.0.1:1/api/v1/info"_s));
    QCOMPARE(m_fake->requests.size(), 1);
}

void TestSpoolman::connectionRefused()
{
    // Free a port, then connect to it
    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = probe.serverPort();
    probe.close();
    QVERIFY(m_client->setServer(u"http://127.0.0.1:%1"_s.arg(port)));
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->checkServer([&](const SpoolmanJobs::Result &r, const QString &) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Network);
    QCOMPARE(result.httpStatus, 0);
    QVERIFY(result.message.startsWith(u"The Spoolman server cannot be reached: "_s));
}

void TestSpoolman::timeout()
{
    m_client->setTimeout(300);
    m_fake->hang();
    SpoolmanJobs::Result result;
    bool done = false;
    m_client->fetchSpools(false, [&](const SpoolmanJobs::Result &r,
                                     const QList<SpoolmanSpool> &) {
        result = r;
        done = true;
    });
    QTRY_VERIFY(done);
    QCOMPARE(result.error, SpoolmanJobs::Error::Timeout);
    QCOMPARE(result.message, u"The Spoolman server did not answer within 0.3 s."_s);
}

void TestSpoolman::answerTooLong()
{
    const QByteArray body = "[" + QByteArray(5000, ' ') + "]";
    for (const qint64 limit : {qint64(body.size()), qint64(body.size() - 1)}) {
        m_client->setMaxReply(limit);
        m_fake->reply(200, body);
        SpoolmanJobs::Result result;
        bool done = false;
        m_client->fetchSpools(false, [&](const SpoolmanJobs::Result &r, const QList<SpoolmanSpool> &) {
            result = r;
            done = true;
        });
        QTRY_VERIFY(done);
        QCOMPARE(result.error, limit < body.size() ? SpoolmanJobs::Error::BadReply : SpoolmanJobs::Error::None);
    }
}

void TestSpoolman::noServer()
{
    // Refused before any question or request
    for (const auto &[text, message] : {std::pair{QString(), u"Enter the address of the Spoolman server."_s},
                                        std::pair{u"spoolman.local"_s, QString()}}) {
        SpoolmanLink link(nullptr);
        link.setServer(text);
        SpoolmanLink::Result result;
        bool done = false;
        link.check([&](const SpoolmanLink::Result &r) {
            result = r;
            done = true;
        });
        QVERIFY(done);
        QCOMPARE(result.code, u"invalid_argument"_s);
        QVERIFY(!result.message.isEmpty());
        if (!message.isEmpty())
            QCOMPARE(result.message, message);
        QVERIFY(!link.isBusy());
    }
    SpoolmanClient client;
    QVERIFY(!client.setServer(u"spoolman.local"_s));
    QVERIFY(!client.server().isValid());
}

// ---------------------------------------------------------------------------
// Tab with loopback reader and fake server
// ---------------------------------------------------------------------------
void TestSpoolman::attachReader(const QByteArray &readyLine)
{
    m_device = new LoopbackDevice(m_reader);
    m_reader->attachDevice(m_device);
    m_device->feed(readyLine + '\n');
    m_device->takeWritten();
}

void TestSpoolman::readInTab(SpoolmanTab *tab, const QString &button, const QByteArray &uid)
{
    tab->findChild<QPushButton *>(button)->click();
    const QJsonObject cmd = QJsonDocument::fromJson(m_device->takeWritten()).object();
    QCOMPARE(cmd.value(u"cmd"_s).toString(), u"select"_s);
    m_device->feed(R"({"status":"ok","cmd":"select","id":)"
                   + QByteArray::number(cmd.value(u"id"_s).toInt())
                   + R"(,"type":"NTAG215","uid":")" + uid + "\"}\n");
}

void TestSpoolman::loadListInTab(SpoolmanTab *tab)
{
    tab->findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(m_fake->url());
    m_fake->reply(200, Info027); // first request to this server
    m_fake->reply(200, SpoolList);
    tab->findChild<QPushButton *>(u"spoolmanRefresh"_s)->click();
    auto *table = tab->findChild<QTableWidget *>(u"spoolTable"_s);
    QTRY_COMPARE(table->rowCount(), 2);
    for (int row = 0; row < 2; ++row) // several colors: the first
        QCOMPARE(table->item(row, 3)->data(Qt::DecorationRole).value<QColor>(),
                 table->item(row, 0)->text() == u"6"_s ? QColor(255, 0, 0) : QColor(255, 136, 0));
    QTRY_VERIFY(tab->findChild<QPushButton *>(u"spoolmanRefresh"_s)->isEnabled());
}

void TestSpoolman::showInTab(SpoolmanTab *tab, const QByteArray &list)
{
    auto *url = tab->findChild<QLineEdit *>(u"spoolmanUrl"_s);
    if (url->text() != m_fake->url()) {
        url->setText(m_fake->url());
        m_fake->reply(200, Info027);
    }
    m_fake->reply(200, list);
    auto *refresh = tab->findChild<QPushButton *>(u"spoolmanRefresh"_s);
    refresh->click();
    QTRY_VERIFY(refresh->isEnabled());
}

QStringList TestSpoolman::inView(SpoolmanTab *tab)
{
    const auto *table = tab->findChild<QTableWidget *>(u"spoolTable"_s);
    QStringList out;
    for (int row = 0; row < table->rowCount(); ++row) {
        if (!table->isRowHidden(row))
            out << table->item(row, 0)->text();
    }
    return out;
}

QString TestSpoolman::chosenIn(SpoolmanTab *tab)
{
    const auto *table = tab->findChild<QTableWidget *>(u"spoolTable"_s);
    const QModelIndexList rows = table->selectionModel()->selectedRows();
    return rows.isEmpty() ? QString() : rows.first().data().toString();
}

ui::Outcome TestSpoolman::markIn(SpoolmanTab *tab)
{
    return tab->findChild<SpoolCard *>()->findChild<ui::OutcomeMark *>()->outcome();
}

void TestSpoolman::readForNew(SpoolmanTab *tab, FakeNtag tag)
{
    tab->findChild<QPushButton *>(u"spoolmanNew"_s)->click();
    for (int i = 0; i < 100; ++i) {
        const QByteArray line = m_device->takeWritten().trimmed();
        if (line.isEmpty())
            break;
        QVERIFY2(!line.contains("write"), line.constData());
        m_device->feed(QJsonDocument(tag.handle(QJsonDocument::fromJson(line).object())).toJson(QJsonDocument::Compact)
                       + '\n');
    }
    QVERIFY(!m_reader->isBusy());
}

NewSpoolDialog *TestSpoolman::offerInTab(SpoolmanTab *tab, const QByteArrayList &answers)
{
    for (const QByteArray &answer : answers)
        m_fake->reply(200, answer);
    readForNew(tab, greenTag());
    (void)QTest::qWaitFor([tab] { return tab->findChild<NewSpoolDialog *>() != nullptr; });
    return tab->findChild<NewSpoolDialog *>();
}

QStringList TestSpoolman::rowsIn(const NewSpoolDialog *dialog)
{
    QStringList out;
    for (const QAbstractButton *row : dialog->findChildren<QAbstractButton *>(u"newSpoolChoice"_s))
        out << (row->isChecked() ? u"*"_s : QString()) + row->accessibleName() + u" | "_s
                + row->accessibleDescription();
    return out;
}

QString TestSpoolman::noteIn(const NewSpoolDialog *dialog)
{
    return dialog->findChild<QLabel *>(u"newSpoolNote"_s)->text().remove(QChar(0x200B));
}

void TestSpoolman::tabButtonsNeedReader()
{
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *link = tab.findChild<QPushButton *>(u"spoolmanLink"_s);
    table->selectRow(0);
    log.clear();
    for (const QString &name : {u"spoolmanLink"_s, u"spoolmanUnlink"_s, u"spoolmanFind"_s}) {
        QVERIFY2(!tab.findChild<QPushButton *>(name)->isEnabled(), qPrintable(name));
        QCOMPARE(tab.findChild<QPushButton *>(name)->toolTip(), ReaderConnection::notConnectedMessage());
        tab.findChild<QPushButton *>(name)->click(); // disabled: nothing happens
    }
    QCOMPARE(log.count(), 0);
    attachReader(ReadyWithSelect);
    for (const QString &name : {u"spoolmanLink"_s, u"spoolmanUnlink"_s, u"spoolmanFind"_s})
        QVERIFY2(tab.findChild<QPushButton *>(name)->isEnabled(), qPrintable(name));
    // Only linking needs a chosen spool
    table->clearSelection();
    QVERIFY(!link->isEnabled());
    QCOMPARE(link->toolTip(), u"Select a spool in the list first."_s);
    QVERIFY(tab.findChild<QPushButton *>(u"spoolmanUnlink"_s)->isEnabled());
    table->selectRow(1);
    QVERIFY(link->isEnabled());
    QVERIFY(link->toolTip().isEmpty());
}

void TestSpoolman::tabNeedsFirmware()
{
    attachReader(R"({"status":"ready","device":"T","fw":31,"proto":15,"cmds":["ping","scan","select"]})"_ba);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    tab.findChild<QPushButton *>(u"spoolmanUnlink"_s)->click();
    tab.findChild<QPushButton *>(u"spoolmanFind"_s)->click();
    QCOMPARE(m_device->takeWritten(), QByteArray());
    QCOMPARE(log.size(), 2);
    QVERIFY(log.at(0).at(0).toString().contains(u"OmniSpool needs version 32 or newer"_s));
    QVERIFY(!m_reader->isBusy());
}

// Finds in all columns, every word
void TestSpoolman::tabSearch()
{
    SpoolmanTab tab(m_reader);
    loadListInTab(&tab);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *search = tab.findChild<QLineEdit *>(u"spoolmanSearch"_s);
    const auto found = [&](const QString &text) {
        search->setText(text);
        QStringList ids;
        for (int row = 0; row < table->rowCount(); ++row) {
            if (!table->isRowHidden(row))
                ids << table->item(row, 0)->text();
        }
        ids.sort();
        return ids;
    };
    QCOMPARE(found({}), (QStringList{u"5"_s, u"6"_s}));
    QCOMPARE(found(u"silk"_s), QStringList{u"6"_s});
    QCOMPARE(found(u" vendor  pla "_s), QStringList{u"5"_s});
    QCOMPARE(found(u"vendor silk"_s), QStringList());
    QCOMPARE(found(u"(["_s), QStringList()); // no pattern
    // Kept for a new list
    found(u"silk"_s);
    m_fake->reply(200, SpoolList);
    tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->click();
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->isEnabled());
    QCOMPARE(table->rowCount(), 2);
    QCOMPARE(found(search->text()), QStringList{u"6"_s});
    // Chosen and hidden: nothing to link
    found({});
    for (int row = 0; row < table->rowCount(); ++row) {
        if (table->item(row, 0)->text() == u"5"_s)
            table->selectRow(row);
    }
    QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
    found(u"vendor"_s);
    QCOMPARE(table->selectionModel()->selectedRows().size(), 1);
    found(u"silk"_s);
    QVERIFY(!table->selectionModel()->hasSelection());
    QVERIFY(!tab.findChild<QPushButton *>(u"spoolmanLink"_s)->isEnabled());
    // Also where it is
    search->clear();
    showInTab(&tab, Shelves);
    QCOMPARE(found(u"shelf"_s), (QStringList{u"13"_s, u"17"_s}));
    QCOMPARE(found(u"acme SHELF 2"_s), QStringList{u"17"_s});
    // As on the display
    QCOMPARE(found(u"#17"_s), QStringList{u"17"_s});
    showInTab(&tab, QByteArray(Shelves).replace("Shelf 1", "K\xC3\xBC" "che"));
    QCOMPARE(found(u"kuche"_s), QStringList{u"13"_s});
    QCOMPARE(found(u"K\u00fcche"_s), QStringList{u"13"_s});
}

void TestSpoolman::tabWithoutTag()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *search = tab.findChild<QLineEdit *>(u"spoolmanSearch"_s);
    auto *without = tab.findChild<QCheckBox *>(u"spoolmanWithoutTag"_s);
    auto *link = tab.findChild<QPushButton *>(u"spoolmanLink"_s);
    auto *nothing = tab.findChild<QLabel *>(u"spoolmanNothing"_s);
    QVERIFY(!without->isChecked());
    // Nothing loaded: nothing to tell
    without->setChecked(true);
    QVERIFY(nothing->isHidden());
    without->setChecked(false);
    showInTab(&tab, Shelves);
    QCOMPARE(inView(&tab), (QStringList{u"13"_s, u"14"_s, u"17"_s, u"18"_s}));
    const qsizetype asked = m_fake->requests.size();
    table->selectRow(2);
    QVERIFY(link->isEnabled());
    without->setChecked(true);
    QCOMPARE(inView(&tab), (QStringList{u"14"_s, u"18"_s}));
    QCOMPARE(chosenIn(&tab), QString());
    QVERIFY(!link->isEnabled());
    QCOMPARE(tab.findChild<SpoolCard *>()->text(), QString());
    // Together with the search
    search->setText(u"zeta"_s);
    QCOMPARE(inView(&tab), QStringList{u"14"_s});
    QVERIFY(nothing->isHidden());
    search->setText(u"shelf"_s);
    QCOMPARE(inView(&tab), QStringList());
    QVERIFY(!nothing->isHidden());
    QCOMPARE(nothing->text(), u"No spool without tag found"_s);
    without->setChecked(false);
    QCOMPARE(inView(&tab), (QStringList{u"13"_s, u"17"_s}));
    QVERIFY(nothing->isHidden());
    search->setText(u"(["_s);
    QVERIFY(!nothing->isHidden());
    QCOMPARE(nothing->text(), u"No spool found"_s);
    search->clear();
    QTest::qWait(50);
    QCOMPARE(m_fake->requests.size(), asked);

    without->setChecked(true);
    showInTab(&tab, R"([{"id":5,"filament":{"id":2},"tags":[{"uid":"AABB"}]}])"_ba);
    QCOMPARE(inView(&tab), QStringList());
    QVERIFY(!nothing->isHidden());
    QCOMPARE(nothing->text(), u"Every spool has a tag"_s);
    showInTab(&tab, "[]"_ba);
    QVERIFY(!nothing->isHidden());
    QCOMPARE(nothing->text(), u"No spool found"_s);

    // Another server: its list is not there yet
    m_fake->hang();
    auto *dialog = tab.findChild<QDialog *>(u"spoolmanServerDialog"_s);
    dialog->open();
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(m_fake->url(u"/other"_s));
    dialog->reject();
    QVERIFY(nothing->isHidden());
    without->setChecked(false);
    search->setText(u"x"_s);
    QVERIFY(nothing->isHidden());

    SpoolmanTab next(m_reader); // not remembered
    QVERIFY(!next.findChild<QCheckBox *>(u"spoolmanWithoutTag"_s)->isChecked());
}

// Linked just now: stays until another is chosen
void TestSpoolman::tabWithoutTagLink()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    showInTab(&tab, Shelves);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *search = tab.findChild<QLineEdit *>(u"spoolmanSearch"_s);
    auto *without = tab.findChild<QCheckBox *>(u"spoolmanWithoutTag"_s);
    without->setChecked(true);
    search->setText(u"o"_s);
    QCOMPARE(inView(&tab), (QStringList{u"14"_s, u"18"_s}));
    table->selectRow(1);
    const QByteArray linked = QByteArray(Shelves).replace("null", R"([{"uid":"04A1B2C3D4E5F6"}])");
    m_fake->reply(200, Info027);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, linked);
    readInTab(&tab, u"spoolmanLink"_s);
    QTRY_COMPARE(m_fake->requests.size(), 5);
    QTRY_COMPARE(table->item(1, 5)->text(), QString(Uid));
    QCOMPARE(inView(&tab), (QStringList{u"14"_s, u"18"_s}));
    QCOMPARE(chosenIn(&tab), u"14"_s);
    QCOMPARE(search->text(), u"o"_s);
    QVERIFY(without->isChecked());
    QVERIFY(tab.findChild<SpoolCard *>()->text().contains(u"Tag: linked"_s));
    table->selectRow(3);
    QCOMPARE(inView(&tab), (QStringList{u"14"_s, u"18"_s})); // no jump while clicking
    showInTab(&tab, linked);
    QCOMPARE(inView(&tab), QStringList{u"18"_s});
    QCOMPARE(chosenIn(&tab), u"18"_s);
}

// Shown although neither filter nor search fit
void TestSpoolman::tabWithoutTagFind()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    showInTab(&tab, Shelves);
    auto *search = tab.findChild<QLineEdit *>(u"spoolmanSearch"_s);
    auto *without = tab.findChild<QCheckBox *>(u"spoolmanWithoutTag"_s);
    without->setChecked(true);
    search->setText(u"zeta"_s);
    const auto find = [&] {
        m_fake->reply(200, Info027);
        m_fake->reply(200, R"([{"id":17,"filament":{"id":4},"tags":[{"uid":"04A1B2C3D4E517"}]}])"_ba);
        readInTab(&tab, u"spoolmanFind"_s, "04A1B2C3D4E517");
        QTRY_COMPARE(chosenIn(&tab), u"17"_s);
        QCOMPARE(inView(&tab), (QStringList{u"14"_s, u"17"_s}));
        QVERIFY(without->isChecked());
        QCOMPARE(search->text(), u"zeta"_s);
    };
    find();
    if (QTest::currentTestFailed())
        return;
    without->setChecked(false);
    QCOMPARE(inView(&tab), QStringList{u"14"_s});
    QCOMPARE(chosenIn(&tab), QString());
    without->setChecked(true);
    find();
    if (QTest::currentTestFailed())
        return;
    search->clear(); // searched anew
    QCOMPARE(inView(&tab), (QStringList{u"14"_s, u"18"_s}));
    QCOMPARE(chosenIn(&tab), QString());
}

void TestSpoolman::tabOrder()
{
    const QLocale before;
    QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany)); // for dates
    const auto restore = qScopeGuard([&before] { QLocale::setDefault(before); });
    SpoolmanTab tab(m_reader);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *order = tab.findChild<QComboBox *>(u"spoolmanOrder"_s);
    const auto details = [table] {
        QStringList out;
        for (int row = 0; row < table->rowCount(); ++row)
            out << table->item(row, 1)->data(Qt::UserRole + 1).toString();
        return out;
    };
    QCOMPARE(order->currentText(), u"By number"_s);
    order->setCurrentIndex(1); // without a list, too
    order->setCurrentIndex(0);
    showInTab(&tab, Shelves);
    const qsizetype asked = m_fake->requests.size();
    table->selectRow(2);
    const QList<std::tuple<QString, QString, QStringList>> orders{
        {u"Newest first"_s, u"newest"_s, {u"18"_s, u"17"_s, u"14"_s, u"13"_s}},
        {u"Last used first"_s, u"last_used"_s, {u"17"_s, u"13"_s, u"18"_s, u"14"_s}},
        {u"By brand"_s, u"brand"_s, {u"18"_s, u"17"_s, u"13"_s, u"14"_s}},
        {u"By material"_s, u"material"_s, {u"18"_s, u"14"_s, u"17"_s, u"13"_s}},
        {u"By location"_s, u"location"_s, {u"13"_s, u"17"_s, u"14"_s, u"18"_s}},
        {u"Least left first"_s, u"left"_s, {u"17"_s, u"13"_s, u"18"_s, u"14"_s}},
        {u"By number"_s, u"number"_s, {u"13"_s, u"14"_s, u"17"_s, u"18"_s}}};
    QCOMPARE(order->count(), int(orders.size()));
    for (const auto &[entry, id, numbers] : orders) {
        order->setCurrentIndex(order->findText(entry));
        QCOMPARE(inView(&tab), numbers);
        QCOMPARE(chosenIn(&tab), u"17"_s);
        QCOMPARE(QSettings().value(u"spoolman/order"_s).toString(), id);
        const bool dated = id == u"last_used"_s;
        QCOMPARE(details().filter(u"used"_s).size(), dated ? 2 : 0);
        if (dated)
            QCOMPARE(details(), (QStringList{u"Acme PETG, Shelf 2, used 30.12.2026"_s,
                                             u"Acme PETG, Shelf 1, used 28.12.2026"_s, u"Acme ABS, archived"_s,
                                             u"Zeta ABS"_s}));
    }
    // With search and filter
    tab.findChild<QLineEdit *>(u"spoolmanSearch"_s)->setText(u"acme"_s);
    order->setCurrentIndex(order->findText(u"Newest first"_s));
    QCOMPARE(inView(&tab), (QStringList{u"18"_s, u"17"_s, u"13"_s}));
    tab.findChild<QCheckBox *>(u"spoolmanWithoutTag"_s)->setChecked(true);
    order->setCurrentIndex(order->findText(u"By number"_s));
    QCOMPARE(inView(&tab), QStringList{u"18"_s});
    QTest::qWait(50);
    QCOMPARE(m_fake->requests.size(), asked);
    // Chosen while the list loads
    tab.findChild<QCheckBox *>(u"spoolmanWithoutTag"_s)->setChecked(false);
    m_fake->reply(200, Shelves);
    auto *refresh = tab.findChild<QPushButton *>(u"spoolmanRefresh"_s);
    refresh->click();
    QVERIFY(!refresh->isEnabled() && order->isEnabled());
    order->setCurrentIndex(order->findText(u"Least left first"_s));
    QTRY_VERIFY(refresh->isEnabled());
    QCOMPARE(inView(&tab), (QStringList{u"17"_s, u"13"_s, u"18"_s}));
}

void TestSpoolman::tabOrderStored()
{
    const auto shown = [this] {
        SpoolmanTab tab(m_reader);
        return tab.findChild<QComboBox *>(u"spoolmanOrder"_s)->currentText();
    };
    QCOMPARE(shown(), u"By number"_s);
    QVERIFY(!QSettings().contains(u"spoolman/order"_s));
    QSettings().setValue(u"spoolman/order"_s, u"left"_s);
    QCOMPARE(shown(), u"Least left first"_s);
    // Of a newer version: not overwritten
    QSettings().setValue(u"spoolman/order"_s, u"price"_s);
    QCOMPARE(shown(), u"By number"_s);
    QCOMPARE(QSettings().value(u"spoolman/order"_s).toString(), u"price"_s);
}

void TestSpoolman::tabLocation()
{
    SpoolmanTab tab(m_reader); // needs no reader
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *change = tab.findChild<QPushButton *>(u"spoolmanLocation"_s);
    auto *search = tab.findChild<QLineEdit *>(u"spoolmanSearch"_s);
    auto *card = tab.findChild<SpoolCard *>();
    showInTab(&tab, Shelves);
    QVERIFY(!change->isVisibleTo(&tab));
    table->selectRow(1);
    QVERIFY2(card->text().contains(u"Location: none"_s), qPrintable(card->text()));
    QVERIFY(change->isVisibleTo(&tab) && change->isEnabled());
    table->selectRow(2);
    QVERIFY2(card->text().contains(u"Location: Shelf 2"_s), qPrintable(card->text()));
    QVERIFY(change->isVisibleTo(&tab) && change->isEnabled());

    // Those of Spoolman, then those of the spools
    QPointer<LocationDialog> dialog;
    QComboBox *place = nullptr;
    const auto open = [&] {
        m_fake->reply(200, Places);
        change->click();
        QVERIFY(!change->isEnabled()); // one at a time
        QTRY_VERIFY(!(dialog = tab.findChild<LocationDialog *>()).isNull());
        QVERIFY(change->isEnabled());
        place = dialog->findChild<QComboBox *>(u"locationPlace"_s);
    };
    open();
    QVERIFY(place);
    QCOMPARE(place->currentText(), u"Shelf 2"_s);
    QStringList places;
    for (int i = 0; i < place->count(); ++i)
        places << place->itemText(i);
    QCOMPARE(places, (QStringList{u"Dry box"_s, u"Shelf 1"_s, u"Shelf 2"_s}));
    dialog->reject();
    QTRY_VERIFY(!dialog);
    QCOMPARE(m_fake->requests.size(), 3);
    QCOMPARE(finished.count(), 0);

    // It stays in view, whatever is searched for
    search->setText(u"shelf 2"_s);
    open();
    QVERIFY(dialog);
    place->setCurrentText(u" K\u00fcche "_s);
    m_fake->reply(200, "{}"_ba);
    m_fake->reply(200, QByteArray(Shelves).replace("Shelf 2", "K\xC3\xBC" "che"));
    dialog->accept();
    QTRY_COMPARE(m_fake->requests.size(), 6);
    QCOMPARE(m_fake->lines().sliced(3), (QByteArrayList{"GET /api/v1/setting/locations"_ba, "PATCH /api/v1/spool/17"_ba,
                                                        "GET /api/v1/spool"_ba}));
    QCOMPARE(m_fake->requests.at(4).body, QByteArray(R"({"location":"K)" "\xC3\xBC" R"(che"})"));
    QVERIFY(logContains(log, u"Location of spool 17: K\u00fcche"_s));
    QCOMPARE(finished.value(0), QVariantList{true});
    QTRY_VERIFY2(card->text().contains(u"Location: K\u00fcche"_s), qPrintable(card->text()));
    QCOMPARE(chosenIn(&tab), u"17"_s);
    QCOMPARE(markIn(&tab), ui::Outcome::Done);
    QCOMPARE(inView(&tab), QStringList{u"17"_s});
    QCOMPARE(search->text(), u"shelf 2"_s);

    // Emptied: nowhere
    QTRY_VERIFY(!dialog);
    open();
    QVERIFY(dialog);
    place->clearEditText();
    m_fake->reply(200, "{}"_ba);
    m_fake->reply(200, QByteArray(Shelves).replace(R"("location":"Shelf 2",)", ""));
    dialog->accept();
    QTRY_COMPARE(m_fake->requests.size(), 9);
    QCOMPARE(m_fake->requests.at(7).body, R"({"location":""})"_ba);
    QVERIFY(logContains(log, u"Spool 17 has no location now."_s));
    QTRY_VERIFY2(card->text().contains(u"Location: none"_s), qPrintable(card->text()));
}

void TestSpoolman::tabLocationFails()
{
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *change = tab.findChild<QPushButton *>(u"spoolmanLocation"_s);
    auto *url = tab.findChild<QLineEdit *>(u"spoolmanUrl"_s);
    showInTab(&tab, Shelves);
    table->selectRow(2);
    // The server knows none: those of the spools
    m_fake->reply(404, "{}"_ba);
    change->click();
    QPointer<LocationDialog> dialog;
    QTRY_VERIFY(!(dialog = tab.findChild<LocationDialog *>()).isNull());
    QCOMPARE(dialog->findChild<QComboBox *>(u"locationPlace"_s)->count(), 2);
    QCOMPARE(finished.count(), 0);
    // Deleted meanwhile: the list loads again
    log.clear();
    m_fake->reply(404, R"({"message":"No spool with ID 17 found."})"_ba);
    m_fake->reply(200, "[]"_ba);
    dialog->accept();
    QTRY_COMPARE(table->rowCount(), 0);
    QCOMPARE(finished.takeFirst(), QVariantList{false});
    QVERIFY(logContains(log, u"No spool with ID 17 found."_s));
    QTRY_VERIFY(!dialog);

    // Other spools have these numbers there
    showInTab(&tab, Shelves);
    table->selectRow(2);
    m_fake->reply(200, Places);
    const qsizetype asked = m_fake->requests.size();
    change->click();
    url->setText(m_fake->url(u"/other"_s));
    QTRY_VERIFY(change->isEnabled());
    QCOMPARE(m_fake->requests.size(), asked + 1);
    QVERIFY(!tab.findChild<LocationDialog *>());
    // Another one chosen meanwhile
    showInTab(&tab, Shelves);
    table->selectRow(2);
    m_fake->reply(200, Places);
    change->click();
    table->selectRow(1);
    QTRY_VERIFY(change->isEnabled());
    QTest::qWait(20);
    QVERIFY(!tab.findChild<LocationDialog *>());
    QCOMPARE(finished.count(), 0);
    // Not reachable: told, no dialog
    log.clear();
    url->setText(u"http://127.0.0.1:9"_s);
    change->click();
    QTRY_VERIFY(change->isEnabled());
    QVERIFY(!log.isEmpty());
    QCOMPARE(finished.takeFirst(), QVariantList{false});
    QVERIFY(!tab.findChild<LocationDialog *>());
    QCOMPARE(markIn(&tab), ui::Outcome::None); // the list is of the other server
}

void TestSpoolman::locationDialog()
{
    SpoolmanSpool spool;
    spool.id = 17;
    spool.core.location = "Shelf 2";
    const QStringList places{u"Shelf 1"_s, u"Shelf 2"_s};
    LocationDialog dialog(spool, places, nullptr);
    dialog.show();
    auto *place = dialog.findChild<QComboBox *>(u"locationPlace"_s);
    QCOMPARE(dialog.windowTitle(), u"Location of spool 17"_s);
    QCOMPARE(dialog.location(), u"Shelf 2"_s);
    QCOMPARE(place->currentIndex(), 1);
    // Typing replaces it; nothing is added
    QTest::keyClicks(place->lineEdit(), u"Shelf"_s);
    QCOMPARE(dialog.location(), u"Shelf"_s);
    place->setCurrentIndex(0);
    QCOMPARE(dialog.location(), u"Shelf 1"_s);
    place->clearEditText();
    QCOMPARE(dialog.location(), QString());
    QCOMPARE(place->lineEdit()->placeholderText(), u"none"_s);
    // As many letters as Spoolman saves
    QTest::keyClicks(place->lineEdit(), QString(70, u'x'));
    QCOMPARE(dialog.location(), QString(64, u'x'));
    QVERIFY(dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->isEnabled());

    spool.core.location.clear();
    LocationDialog bare(spool, places, nullptr);
    QCOMPARE(bare.location(), QString());
    LocationDialog first(spool, {}, nullptr);
    QTest::keyClicks(first.findChild<QComboBox *>(u"locationPlace"_s)->lineEdit(), u"Shelf 1"_s);
    QCOMPARE(first.location(), u"Shelf 1"_s);
}

void TestSpoolman::fullWeight_data()
{
    QTest::addColumn<QByteArray>("spool");
    QTest::addColumn<double>("weight");
    QTest::newRow("own") << R"("initial_weight":750,"filament":{"id":2,"weight":1000})"_ba << 750.0;
    QTest::newRow("filament") << R"("filament":{"id":2,"weight":1000})"_ba << 1000.0;
    QTest::newRow("null") << R"("initial_weight":null,"filament":{"id":2,"weight":500.5})"_ba << 500.5;
    QTest::newRow("none") << R"("filament":{"id":2})"_ba << 0.0;
    QTest::newRow("negative") << R"("initial_weight":-1,"filament":{"id":2,"weight":-2})"_ba << 0.0;
    QTest::newRow("text") << R"("initial_weight":"much","filament":{"id":2,"weight":250})"_ba << 250.0;
}

void TestSpoolman::fullWeight()
{
    QFETCH(QByteArray, spool);
    QFETCH(double, weight);
    bool ok = false;
    const QList<SpoolmanSpool> spools = SpoolmanJobs::parseSpools("[{\"id\":5,\"tags\":[]," + spool + "}]", &ok);
    QVERIFY(ok);
    QCOMPARE(spools.size(), 1);
    QCOMPARE(spools.first().fullWeight, weight);
}

void TestSpoolman::tabReadUidInvalid()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    loadListInTab(&tab);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->selectRow(1);
    const qsizetype before = m_fake->requests.size();
    for (const QString &name : {u"spoolmanLink"_s, u"spoolmanUnlink"_s, u"spoolmanFind"_s}) {
        log.clear();
        readInTab(&tab, name, "XYZ");
        QVERIFY(logContains(log, u"Unexpected answer from the reader (UID)."_s));
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst(), QVariantList{false});
        QCOMPARE(markIn(&tab), name == u"spoolmanFind"_s ? ui::Outcome::None : ui::Outcome::Failed);
    }
    QTest::qWait(50);
    QCOMPARE(m_fake->requests.size(), before);
}

// Told once per server
void TestSpoolman::tabServerVersion()
{
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    auto *refresh = tab.findChild<QPushButton *>(u"spoolmanRefresh"_s);
    loadListInTab(&tab);
    QVERIFY(logContains(log, u"Connected to Spoolman 0.27.1."_s));
    log.clear();
    m_fake->reply(200, SpoolList);
    refresh->click();
    QTRY_COMPARE(m_fake->requests.size(), 3);
    QTRY_VERIFY(refresh->isEnabled());
    QCOMPARE(log.size(), 0);
    // Too old for tags: the list still loads
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(m_fake->url(u"/old"_s));
    m_fake->reply(200, R"({"version":"0.26.1"})"_ba);
    m_fake->reply(200, "[]"_ba);
    refresh->click();
    QTRY_COMPARE(tab.findChild<QTableWidget *>(u"spoolTable"_s)->rowCount(), 0);
    QVERIFY(logContains(log, u"Connected to Spoolman 0.26.1. Linking tags needs Spoolman 0.27.0 or newer."_s));
    // No Spoolman there: one message, asked again
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(m_fake->url(u"/none"_s));
    for (int i = 0; i < 2; ++i) {
        const qsizetype before = m_fake->requests.size();
        log.clear();
        m_fake->reply(404, "{}"_ba);
        refresh->click();
        QTRY_VERIFY(refresh->isEnabled());
        QCOMPARE(m_fake->requests.size(), before + 1);
        QCOMPARE(log.size(), 1);
    }
}

void TestSpoolman::tabLinkNeedsNewServer()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->selectRow(0);
    m_fake->reply(200, R"({"version":"0.26.1"})"_ba);
    readInTab(&tab, u"spoolmanLink"_s);
    QTRY_VERIFY(logContains(log, u"Spoolman 0.27.0 or newer is needed (this server: 0.26.1)."_s));
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba, "GET /api/v1/spool"_ba, "GET /api/v1/info"_ba}));
}

void TestSpoolman::tabLinkAndRefresh()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    QCOMPARE(table->item(0, 1)->text(), u"Vendor A - Test PLA"_s);
    QCOMPARE(table->item(0, 5)->text(), QString(Uid));
    QVERIFY(table->item(0, 4)->text().endsWith(u" g"_s));
    QVERIFY(table->item(1, 4)->text().isEmpty());
    table->selectRow(1);

    m_fake->reply(200, Info027);
    m_fake->reply(201, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    m_fake->reply(200, SpoolList);
    tab.findChild<QPushButton *>(u"spoolmanLink"_s)->click();
    table->selectRow(0); // the spool of the click counts
    const QJsonObject cmd = QJsonDocument::fromJson(m_device->takeWritten()).object();
    QCOMPARE(cmd.value(u"cmd"_s).toString(), u"select"_s);
    m_device->feed(R"({"status":"ok","cmd":"select","id":)" + QByteArray::number(cmd.value(u"id"_s).toInt())
                   + R"(,"uid":"04A1B2C3D4E5F6"})" + '\n');
    QVERIFY(logContains(log, u"Tag UID read: 04A1B2C3D4E5F6"_s));
    QTRY_COMPARE(m_fake->requests.size(), 5);
    QTRY_VERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 linked to spool 6."_s));
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba, "GET /api/v1/spool"_ba, "GET /api/v1/info"_ba,
                                              "POST /api/v1/spool/6/tag"_ba,
                                              "GET /api/v1/spool"_ba}));
    // The one chosen meanwhile stays
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->isEnabled());
    QTest::qWait(20);
    QCOMPARE(table->selectionModel()->selectedRows().value(0).row(), 0);
}

void TestSpoolman::tabMoveAfterConflict()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->selectRow(1);
    m_fake->reply(200, Info027);
    m_fake->reply(409, R"({"message":"m","spool_id":5,"filament_id":null})"_ba);
    m_fake->reply(200, SpoolList);
    m_fake->reply(200, Info027);
    m_fake->reply(204);
    m_fake->reply(201, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    m_fake->reply(200, SpoolList);
    answerNextDialog(QMessageBox::Yes, u"Tag 04A1B2C3D4E5F6 is linked to spool 5 (Vendor A Test PLA). Unlink it there "
                                       "and link it to spool 6 (Test Silk)?"_s);
    readInTab(&tab, u"spoolmanLink"_s);
    QTRY_COMPARE(m_fake->requests.size(), 9);
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba, "GET /api/v1/spool"_ba, "GET /api/v1/info"_ba,
                                              "POST /api/v1/spool/6/tag"_ba,
                                              "GET /api/v1/spool?tag=04A1B2C3D4E5F6&allow_archived=true"_ba,
                                              "GET /api/v1/info"_ba,
                                              "DELETE /api/v1/spool/5/tag/04A1B2C3D4E5F6"_ba,
                                              "POST /api/v1/spool/6/tag"_ba,
                                              "GET /api/v1/spool"_ba}));
    QTRY_VERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 linked to spool 6."_s));
}

void TestSpoolman::tabMoveDeclined()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    loadListInTab(&tab);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->selectRow(1);
    m_fake->reply(200, Info027);
    m_fake->reply(409, R"({"message":"m","spool_id":null,"filament_id":7})"_ba);
    m_fake->reply(200, FilamentList);
    DialogGuard no(QMessageBox::No);
    readInTab(&tab, u"spoolmanLink"_s);
    QTRY_COMPARE(no.count, 1);
    QVERIFY2(no.text.startsWith(u"Tag 04A1B2C3D4E5F6 is linked to filament 7 (Vendor A PLA Test Silk)."_s),
             qPrintable(no.text));
    QTRY_COMPARE(m_fake->requests.size(), 5);
    // Give a wrong DELETE time to show up
    QTest::qWait(300);
    QCOMPARE(m_fake->requests.size(), 5);
    QVERIFY(!QApplication::activeModalWidget());
    QCOMPARE(finished.count(), 0);
    QCOMPARE(markIn(&tab), ui::Outcome::None);
}

// Only on its spool, after reloading too
void TestSpoolman::tabMarkLink()
{
    using ui::Outcome;
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy finished(&tab, &SpoolmanTab::finished);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    showInTab(&tab, Twins);
    table->selectRow(0);
    QCOMPARE(markIn(&tab), Outcome::None);
    m_fake->reply(200, Info027);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, Twins);
    readInTab(&tab, u"spoolmanLink"_s);
    QTRY_COMPARE(m_fake->requests.size(), 5);
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->isEnabled());
    QCOMPARE(markIn(&tab), Outcome::Done);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{true});
    table->selectRow(1); // looks the same
    QCOMPARE(markIn(&tab), Outcome::None);
    table->selectRow(0);
    QCOMPARE(markIn(&tab), Outcome::Done);
    showInTab(&tab, Twins);
    QCOMPARE(markIn(&tab), Outcome::Done);
    // The next action takes it away at once
    m_fake->reply(200, Info027);
    m_fake->reply(500, R"({"message":"boom"})"_ba);
    readInTab(&tab, u"spoolmanLink"_s);
    QCOMPARE(markIn(&tab), Outcome::None);
    QTRY_COMPARE(markIn(&tab), Outcome::Failed);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{false});
}

// No tag, no answer: a cross where clicked
void TestSpoolman::tabMarkNoTag()
{
    using ui::Outcome;
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy finished(&tab, &SpoolmanTab::finished);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    showInTab(&tab, Twins);
    m_reader->setTimeout(50);
    const QList<std::function<void()>> endings{
        [this] { m_device->feedReply(R"({"status":"error","code":"no_tag","message":"No tag detected"})"_ba); },
        [] {}, // timeout
        [this] { m_device->feed(ReadyWithSelect + '\n'); }, // restarted
        [this] { m_reader->close(); }};
    for (const QString &name : {u"spoolmanLink"_s, u"spoolmanUnlink"_s, u"spoolmanFind"_s}) {
        for (qsizetype i = 0; i < endings.size(); ++i) {
            const QByteArray at = name.toUtf8() + ' ' + QByteArray::number(i);
            table->selectRow(0);
            auto *button = tab.findChild<QPushButton *>(name);
            QVERIFY2(button->isEnabled(), at);
            button->click();
            QCOMPARE(markIn(&tab), Outcome::None);
            table->selectRow(1);
            endings.at(i)();
            QTRY_COMPARE(finished.count(), 1);
            QCOMPARE(finished.takeFirst(), QVariantList{false});
            QCOMPARE(markIn(&tab), Outcome::None);
            table->selectRow(0);
            QVERIFY2(markIn(&tab) == (name == u"spoolmanFind"_s ? Outcome::None : Outcome::Failed), at);
        }
        attachReader(ReadyWithSelect);
    }
    QCOMPARE(m_fake->requests.size(), 2); // only the list
}

// On the spool that had the tag
void TestSpoolman::tabMarkUnlink()
{
    using ui::Outcome;
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy finished(&tab, &SpoolmanTab::finished);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *unlink = tab.findChild<QPushButton *>(u"spoolmanUnlink"_s);
    showInTab(&tab, Twins);
    table->selectRow(0);
    const QByteArray other = R"([{"id":22,"filament":{"id":2},"tags":[{"uid":"04A1B2C3D4E5F6"}]}])"_ba;
    // Declined: no result
    m_fake->reply(200, Info027);
    m_fake->reply(200, other);
    {
        DialogGuard no(QMessageBox::No);
        readInTab(&tab, u"spoolmanUnlink"_s);
        QTRY_COMPARE(no.count, 1);
        QTRY_VERIFY(unlink->isEnabled());
    }
    QCOMPARE(finished.count(), 0);
    for (const int row : {1, 0}) {
        table->selectRow(row);
        QCOMPARE(markIn(&tab), Outcome::None);
    }
    m_fake->reply(200, Info027);
    m_fake->reply(200, other);
    m_fake->reply(200, Info027);
    m_fake->reply(204);
    m_fake->reply(200, Twins);
    {
        DialogGuard yes(QMessageBox::Yes);
        readInTab(&tab, u"spoolmanUnlink"_s);
        QTRY_COMPARE(finished.count(), 1);
    }
    QCOMPARE(finished.takeFirst(), QVariantList{true});
    QTRY_VERIFY(unlink->isEnabled());
    QCOMPARE(chosenIn(&tab), u"21"_s);
    QCOMPARE(markIn(&tab), Outcome::None);
    table->selectRow(1);
    QCOMPARE(markIn(&tab), Outcome::Done);
    // Of no spool, of a filament, server silent
    for (const QByteArray &filaments : {"[]"_ba, FilamentList, QByteArray()}) {
        m_fake->reply(200, Info027);
        m_fake->reply(200, "[]"_ba);
        m_fake->reply(200, Info027);
        m_fake->reply(filaments.isEmpty() ? 500 : 200, filaments);
        readInTab(&tab, u"spoolmanUnlink"_s);
        QCOMPARE(markIn(&tab), Outcome::None);
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst(), QVariantList{false});
        QCOMPARE(markIn(&tab), Outcome::Failed);
    }
}

void TestSpoolman::tabMarkChangeFails()
{
    using ui::Outcome;
    SpoolmanTab tab(m_reader);
    QSignalSpy finished(&tab, &SpoolmanTab::finished);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *refresh = tab.findChild<QPushButton *>(u"spoolmanRefresh"_s);
    showInTab(&tab, Twins);
    table->selectRow(0);
    const auto fails = [&] {
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst(), QVariantList{false});
        QTRY_VERIFY(refresh->isEnabled());
        QCOMPARE(chosenIn(&tab), u"21"_s);
        QCOMPARE(markIn(&tab), Outcome::Failed);
    };
    tab.findChild<QPushButton *>(u"spoolmanWeigh"_s)->click();
    auto *weigh = tab.findChild<WeighDialog *>();
    weigh->findChild<QDoubleSpinBox *>(u"weighScale"_s)->setValue(408);
    weigh->findChild<QDoubleSpinBox *>(u"weighEmpty"_s)->setValue(193);
    m_fake->reply(500, R"({"message":"boom"})"_ba);
    m_fake->reply(200, Twins);
    weigh->accept();
    fails();

    // Emptied: asked first
    auto *retire = tab.findChild<QPushButton *>(u"spoolmanEmpty"_s);
    const auto press = [](QMessageBox::ButtonRole role) {
        auto *timer = new QTimer(qApp);
        QObject::connect(timer, &QTimer::timeout, timer, [timer, role] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box)
                return;
            timer->stop();
            timer->deleteLater();
            for (QAbstractButton *b : box->buttons()) {
                if (box->buttonRole(b) == role)
                    return b->click();
            }
            box->reject();
            QFAIL("no such button");
        });
        timer->start(20);
    };
    press(QMessageBox::RejectRole);
    retire->click();
    QCOMPARE(markIn(&tab), Outcome::None);
    QTRY_VERIFY(refresh->isEnabled());
    QCOMPARE(markIn(&tab), Outcome::None);
    QCOMPARE(finished.count(), 0);
    m_fake->reply(500, R"({"message":"boom"})"_ba);
    m_fake->reply(200, Twins);
    press(QMessageBox::AcceptRole);
    retire->click();
    fails();

    // No password over http: nothing asked, no result
    tab.findChild<QLineEdit *>(u"spoolmanUser"_s)->setText(u"alice"_s);
    tab.findChild<QLineEdit *>(u"spoolmanPassword"_s)->setText(u"s3cret"_s);
    const qsizetype asked = m_fake->requests.size();
    DialogGuard no(QMessageBox::No);
    tab.findChild<QPushButton *>(u"spoolmanLocation"_s)->click();
    QTRY_COMPARE(no.count, 1);
    QTRY_VERIFY(refresh->isEnabled());
    QCOMPARE(m_fake->requests.size(), asked);
    QCOMPARE(finished.count(), 0);
    QCOMPARE(markIn(&tab), Outcome::None);
}

void TestSpoolman::tabMarkGoes()
{
    using ui::Outcome;
    SpoolmanTab tab(m_reader);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *refresh = tab.findChild<QPushButton *>(u"spoolmanRefresh"_s);
    showInTab(&tab, Twins);
    table->selectRow(0);
    const auto show = [&] {
        m_fake->reply(200, Twins);
        tab.show(); // loads the list again
        QTRY_VERIFY(refresh->isEnabled());
    };
    const auto link = [&] {
        m_fake->reply(200, Info027);
        m_fake->reply(201, "{}"_ba);
        m_fake->reply(200, Twins);
        tab.linkWritten(21, Uid);
        QTRY_COMPARE(markIn(&tab), Outcome::Done);
        QTRY_VERIFY(refresh->isEnabled());
    };
    show();
    link();
    // Another page
    tab.hide();
    QCOMPARE(markIn(&tab), Outcome::None);
    show();
    QCOMPARE(chosenIn(&tab), u"21"_s);
    QCOMPARE(markIn(&tab), Outcome::None);
    link();
    // Other spools have these numbers there
    m_fake->reply(200, Info027);
    m_fake->reply(200, Twins);
    auto *dialog = tab.findChild<QDialog *>(u"spoolmanServerDialog"_s);
    dialog->open();
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(m_fake->url(u"/other"_s));
    dialog->reject();
    QTRY_VERIFY(refresh->isEnabled());
    QCOMPARE(table->rowCount(), 2);
    table->selectRow(0);
    QCOMPARE(markIn(&tab), Outcome::None);
}

// The tag has the data, but no link
void TestSpoolman::tabWrittenNotLinked()
{
    using ui::Outcome;
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *refresh = tab.findChild<QPushButton *>(u"spoolmanRefresh"_s);
    showInTab(&tab, Twins);
    const auto fails = [&] {
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst(), QVariantList{false});
        QCOMPARE(log.last().first().toString(), u"The tag is written, but not linked to spool 21."_s);
        QCOMPARE(chosenIn(&tab), u"21"_s);
        QCOMPARE(markIn(&tab), Outcome::Failed);
    };
    table->selectRow(1);
    m_fake->reply(200, Info027);
    m_fake->reply(500, R"({"message":"boom"})"_ba);
    m_fake->reply(200, Twins);
    tab.linkWritten(21, Uid);
    fails();
    QVERIFY(logContains(log, u"boom"_s)); // the reason before it
    QTRY_VERIFY(refresh->isEnabled());
    // It stays with its former spool
    m_fake->reply(200, Info027);
    m_fake->reply(409, R"({"message":"m","spool_id":22,"filament_id":null})"_ba);
    m_fake->reply(200, Twins);
    {
        DialogGuard no(QMessageBox::No);
        tab.linkWritten(21, Uid);
        fails();
        QCOMPARE(no.count, 1);
    }
    // After a running request
    QTRY_VERIFY(refresh->isEnabled());
    m_fake->reply(200, Twins);
    refresh->click();
    m_fake->reply(200, Info027);
    m_fake->reply(404, R"({"message":"No spool with ID 21 found."})"_ba);
    m_fake->reply(200, Twins);
    tab.linkWritten(21, Uid);
    fails();
    QTRY_VERIFY(refresh->isEnabled());
    log.clear();
    m_fake->reply(200, Info027);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, Twins);
    tab.linkWritten(21, Uid);
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{true});
    QTRY_VERIFY(refresh->isEnabled());
    QCOMPARE(markIn(&tab), Outcome::Done);
    QVERIFY(!logContains(log, u"not linked"_s));
    // No answer: the list tells
    auto *client = tab.findChild<SpoolmanClient *>();
    QVERIFY(client);
    client->setTimeout(300);
    m_fake->reply(200, Info027);
    m_fake->hang();
    m_fake->reply(200, Twins);
    const qsizetype asked = m_fake->requests.size();
    tab.linkWritten(21, Uid);
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{false});
    QTRY_COMPARE(m_fake->requests.size(), asked + 3);
    QCOMPARE(m_fake->lines().last(), "GET /api/v1/spool"_ba);
    QVERIFY(!logContains(log, u"not linked"_s));
}

void TestSpoolman::tabUnlinkNeedsNewServer()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    m_fake->reply(200, R"({"version":"0.26.1"})"_ba);
    readInTab(&tab, u"spoolmanUnlink"_s);
    QTRY_VERIFY(logContains(log, u"Spoolman 0.27.0 or newer is needed (this server: 0.26.1)."_s));
    // Nothing changed: the list stays
    QTest::qWait(50);
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba, "GET /api/v1/spool"_ba, "GET /api/v1/info"_ba}));
}

void TestSpoolman::tabUnlink()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    table->selectRow(1); // the tag tells the spool
    // Another tag of the spool stays
    m_fake->reply(200, Info027);
    m_fake->reply(200, R"([{"id":5,"filament":{"id":2},"tags":[{"uid":"AABBCCDD"},{"uid":"04A1B2C3D4E5F6"}]}])"_ba);
    m_fake->reply(200, Info027);
    m_fake->reply(204);
    m_fake->reply(200, "[]"_ba);
    answerNextDialog(QMessageBox::Yes, u"Unlink tag 04A1B2C3D4E5F6 from spool 5 in Spoolman?"_s);
    readInTab(&tab, u"spoolmanUnlink"_s);
    QTRY_COMPARE(m_fake->requests.size(), 7);
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba, "GET /api/v1/spool"_ba, "GET /api/v1/info"_ba,
                                              "GET /api/v1/spool?tag=04A1B2C3D4E5F6&allow_archived=true"_ba,
                                              "GET /api/v1/info"_ba,
                                              "DELETE /api/v1/spool/5/tag/04A1B2C3D4E5F6"_ba,
                                              "GET /api/v1/spool"_ba}));
    QVERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 unlinked from spool 5."_s));
    QTRY_COMPARE(table->rowCount(), 0);
}

void TestSpoolman::tabUnlinkNotLinked()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    readInTab(&tab, u"spoolmanUnlink"_s);
    QTRY_VERIFY(logContains(log, u"No spool or filament is linked to tag 04A1B2C3D4E5F6."_s));
    QVERIFY(!logContains(log, u"this link stays"_s));
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanUnlink"_s)->isEnabled());
    QCOMPARE(m_fake->requests.size(), 6);
    QVERIFY(!QApplication::activeModalWidget());
}

void TestSpoolman::tabUnlinkFilament()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    m_fake->reply(200, Info027);
    m_fake->reply(200, FilamentList);
    readInTab(&tab, u"spoolmanUnlink"_s);
    QTRY_VERIFY(logContains(log, u"Only links to spools can be removed here; this link stays."_s));
    QVERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 belongs to filament 7 (Vendor A - Test Silk)."_s));
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanUnlink"_s)->isEnabled());
    // Give a wrong DELETE or reload time
    QTest::qWait(300);
    QCOMPARE(m_fake->requests.size(), 6);
    QCOMPARE(m_fake->lines().last(), "GET /api/v1/filament?tag=04A1B2C3D4E5F6"_ba);
    QVERIFY(!QApplication::activeModalWidget());
}

void TestSpoolman::tabUnlinkDeclined()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    m_fake->reply(200, Info027);
    m_fake->reply(200, SpoolList);
    DialogGuard no(QMessageBox::No);
    readInTab(&tab, u"spoolmanUnlink"_s);
    QTRY_COMPARE(no.count, 1);
    QVERIFY2(no.text.startsWith(u"Unlink tag 04A1B2C3D4E5F6 from spool 5 in Spoolman?"_s), qPrintable(no.text));
    // Give a wrong DELETE time to show up
    QTest::qWait(300);
    QCOMPARE(m_fake->lines(), (QByteArrayList{"GET /api/v1/info"_ba, "GET /api/v1/spool"_ba, "GET /api/v1/info"_ba,
                                              "GET /api/v1/spool?tag=04A1B2C3D4E5F6&allow_archived=true"_ba}));
    QVERIFY(!QApplication::activeModalWidget());
    QVERIFY(tab.findChild<QPushButton *>(u"spoolmanUnlink"_s)->isEnabled());
}

// Nothing reached the server: no reload
void TestSpoolman::tabUnlinkUnreachable()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = probe.serverPort();
    probe.close();
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(u"http://127.0.0.1:%1"_s.arg(port));
    readInTab(&tab, u"spoolmanUnlink"_s);
    QTRY_VERIFY(logContains(log, u"The Spoolman server cannot be reached"_s));
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanUnlink"_s)->isEnabled());
    QTest::qWait(300); // time for a wrong reload
    int unreachable = 0;
    for (const QList<QVariant> &args : log)
        unreachable += args.at(0).toString().contains(u"cannot be reached"_s);
    QCOMPARE(unreachable, 1);
    QCOMPARE(m_fake->requests.size(), 2); // the first list only
}

// Lost tag: from the menu of its spool
void TestSpoolman::tabUnlinkWithoutReader()
{
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    auto *refresh = tab.findChild<QPushButton *>(u"spoolmanRefresh"_s);
    m_fake->reply(200, SpoolList); // shown: loads the list again
    tab.show();
    QTRY_VERIFY(refresh->isEnabled());
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    QCOMPARE(table->rowCount(), 2);
    const auto action = [&](int row) -> QAction * {
        // Right click: the row counts, not the selection
        emit table->customContextMenuRequested(table->visualItemRect(table->item(row, 0)).center());
        const QList<QMenu *> menus = tab.findChildren<QMenu *>(u"spoolMenu"_s);
        return menus.isEmpty() ? nullptr : menus.last()->actions().value(0);
    };
    const auto close = [&] {
        for (QMenu *menu : tab.findChildren<QMenu *>(u"spoolMenu"_s))
            menu->close();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    };
    emit table->customContextMenuRequested(QPoint(5, table->viewport()->height() + 1000)); // below the rows
    QVERIFY(!tab.findChild<QMenu *>(u"spoolMenu"_s));
    // No tag, nothing to unlink
    QAction *unlink = action(1);
    QVERIFY(unlink);
    QCOMPARE(unlink->text(), u"Unlink the tags of this spool..."_s);
    QVERIFY(!unlink->isEnabled());
    QCOMPARE(unlink->toolTip(), u"No tag is linked to this spool."_s);
    close();

    table->selectRow(1);
    const qsizetype before = m_fake->requests.size();
    unlink = action(0);
    QVERIFY(unlink && unlink->isEnabled());
    answerNextDialog(QMessageBox::No, u"Unlink tag 04A1B2C3D4E5F6 from spool 5 in Spoolman?"_s);
    unlink->trigger();
    close();
    QTRY_VERIFY(refresh->isEnabled());
    QCOMPARE(m_fake->requests.size(), before);

    m_fake->reply(200, Info027);
    m_fake->reply(204);
    m_fake->reply(200, "[]"_ba);
    unlink = action(0);
    QVERIFY(unlink && unlink->isEnabled());
    answerNextDialog(QMessageBox::Yes, u"Unlink tag 04A1B2C3D4E5F6 from spool 5 in Spoolman?"_s);
    unlink->trigger();
    close();
    QTRY_COMPARE(table->rowCount(), 0);
    QCOMPARE(m_fake->lines().mid(before), (QByteArrayList{"GET /api/v1/info"_ba,
                                                          "DELETE /api/v1/spool/5/tag/04A1B2C3D4E5F6"_ba,
                                                          "GET /api/v1/spool"_ba}));
    QVERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 unlinked from spool 5."_s));
}

// Without a usable address no tag is read
void TestSpoolman::tabChecksAddressFirst()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->selectRow(1);
    auto *url = tab.findChild<QLineEdit *>(u"spoolmanUrl"_s);
    for (const QString &address : {QString(), u"spoolman.local"_s}) {
        url->setText(address);
        QString problem;
        QVERIFY(!SpoolmanClient::serverUrl(address, &problem).isValid());
        for (const QString &name : {u"spoolmanLink"_s, u"spoolmanUnlink"_s, u"spoolmanFind"_s}) {
            log.clear();
            tab.findChild<QPushButton *>(name)->click();
            QCOMPARE(m_device->takeWritten(), QByteArray());
            QCOMPARE(log.size(), 1);
            QCOMPARE(log.at(0).at(0).toString(), problem);
        }
    }
    QVERIFY(!m_reader->isBusy());
}

// Request running: the read tag is reported
void TestSpoolman::tabFindWhileBusy()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    loadListInTab(&tab);
    tab.findChild<QPushButton *>(u"spoolmanFind"_s)->click();
    const QJsonObject cmd = QJsonDocument::fromJson(m_device->takeWritten()).object();
    QCOMPARE(cmd.value(u"cmd"_s).toString(), u"select"_s);
    // Tab switch reloads while the reader reads
    m_fake->hang();
    tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->click();
    QTRY_COMPARE(m_fake->requests.size(), 3);
    m_device->feed(R"({"status":"ok","cmd":"select","id":)"
                   + QByteArray::number(cmd.value(u"id"_s).toInt())
                   + R"(,"uid":"04A1B2C3D4E5F6"})" + '\n');
    QVERIFY(logContains(log, u"Tag UID read: 04A1B2C3D4E5F6"_s));
    QVERIFY(logContains(log, u"Another Spoolman request is still running"_s));
    QCOMPARE(finished.value(0), QVariantList{false});
    QCOMPARE(m_fake->requests.size(), 3);
}

void TestSpoolman::tabFindSpool()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    loadListInTab(&tab);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    table->clearSelection();
    m_fake->reply(200, Info027);
    m_fake->reply(200, SpoolList);
    tab.findChild<QPushButton *>(u"spoolmanFind"_s)->click();
    const QJsonObject cmd = QJsonDocument::fromJson(m_device->takeWritten()).object();
    QCOMPARE(cmd.value(u"cmd"_s).toString(), u"select"_s);
    m_device->feed(R"({"status":"ok","cmd":"select","id":)"
                   + QByteArray::number(cmd.value(u"id"_s).toInt())
                   + R"(,"uid":"04A1B2C3D4E5F6"})" + '\n');
    QTRY_VERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 belongs to spool 5."_s));
    QCOMPARE(table->selectionModel()->selectedRows().value(0).row(), 0);
    QCOMPARE(finished.value(0), QVariantList{true});
    QCOMPARE(markIn(&tab), ui::Outcome::None); // only in the message line
    QCOMPARE(m_fake->lines().last(),
             "GET /api/v1/spool?tag=04A1B2C3D4E5F6&allow_archived=true"_ba);
}

// The list then holds the archived ones, too
void TestSpoolman::tabFindArchived()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    loadListInTab(&tab);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *archived = tab.findChild<QCheckBox *>(u"spoolmanShowArchived"_s);
    m_fake->reply(200, R"([{"id":5,"filament":{"id":2},"tags":[]}])"_ba);
    tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->click();
    QTRY_COMPARE(table->rowCount(), 1);
    QVERIFY(!archived->isChecked());
    const QByteArray all = R"([{"id":5,"filament":{"id":2},"tags":[]},)"
                           R"({"id":6,"filament":{"id":3},"archived":true,"tags":[{"uid":"04A1B2C3D4E5F6"}]}])"_ba;
    m_fake->reply(200, Info027);
    m_fake->reply(200, all);
    m_fake->reply(200, all);
    readInTab(&tab, u"spoolmanFind"_s);
    QTRY_COMPARE(table->selectionModel()->selectedRows().value(0).row(), 1);
    QVERIFY(archived->isChecked());
    QCOMPARE(m_fake->requests.size(), 6);
    QCOMPARE(m_fake->lines().last(), "GET /api/v1/spool?allow_archived=true"_ba);
}

// Also without a chosen spool
void TestSpoolman::tabNewSpoolButton()
{
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    auto *button = tab.findChild<QPushButton *>(u"spoolmanNew"_s);
    auto *url = tab.findChild<QLineEdit *>(u"spoolmanUrl"_s);
    QVERIFY(!button->isEnabled());
    QCOMPARE(button->toolTip(), ReaderConnection::notConnectedMessage());
    attachReader(ReadyForTags);
    QVERIFY(!button->isEnabled());
    QCOMPARE(button->toolTip(), u"Enter the address of the Spoolman server."_s);
    loadListInTab(&tab);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->clearSelection();
    QVERIFY(button->isEnabled());
    QCOMPARE(button->toolTip(), u"Creates the spool of the tag on the reader in Spoolman."_s);
    // One request at a time
    m_fake->hang();
    tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->click();
    QVERIFY(!button->isEnabled());
    QTRY_COMPARE(m_fake->requests.size(), 3);
    m_fake->dropAll();
    QTRY_VERIFY(button->isEnabled());
    // No usable address: no tag is read
    url->setText(u"spoolman.local"_s);
    QString problem;
    QVERIFY(!SpoolmanClient::serverUrl(url->text(), &problem).isValid());
    log.clear();
    button->click();
    QCOMPARE(m_device->takeWritten(), QByteArray());
    QCOMPARE(log.size(), 1);
    QCOMPARE(log.at(0).at(0).toString(), problem);
}

// Without filament data, or not read: no request
void TestSpoolman::tabNewSpoolUnread()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    showInTab(&tab, Rolls);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->selectRow(0);
    const qsizetype before = m_fake->requests.size();
    readForNew(&tab, FakeNtag(u"NTAG215"_s));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{false});
    QVERIFY(logContains(log, u"Tag UID read: 04A1B2C3D4E5F6"_s));
    QVERIFY(logContains(log, u"There is no filament data on this tag."_s));
    m_reader->setTimeout(50);
    const QList<std::pair<QString, std::function<void()>>> endings{
        {u"No tag on the reader."_s,
         [this] { m_device->feedReply(R"({"status":"error","code":"no_tag","message":"No tag detected"})"_ba); }},
        {ReaderConnection::noAnswerText(), [] {}}, // timeout
        {ReaderConnection::lostText(), [this] { m_reader->close(); }}};
    for (const auto &[text, ending] : endings) {
        log.clear();
        tab.findChild<QPushButton *>(u"spoolmanNew"_s)->click();
        QVERIFY(logContains(log, u"Place the tag on the reader"_s));
        ending();
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst(), QVariantList{false});
        QVERIFY2(logContains(log, text), qPrintable(text));
        QCOMPARE(markIn(&tab), ui::Outcome::None); // not the chosen spool's
    }
    QTest::qWait(20);
    QCOMPARE(m_fake->requests.size(), before);
    QVERIFY(!tab.findChild<NewSpoolDialog *>());
}

void TestSpoolman::tabNewSpool()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    showInTab(&tab, Rolls);
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({Green, Others}), "[]"_ba});
    QVERIFY(dialog);
    QCOMPARE(m_fake->lines().sliced(2),
             (QByteArrayList{"GET /api/v1/info"_ba, "GET /api/v1/spool?allow_archived=true"_ba,
                             "GET /api/v1/filament"_ba,
                             "GET /api/v1/external/filament/search?query=Acme%20PETG&limit=100&offset=0"_ba}));
    QCOMPARE(dialog->findChild<QLabel *>(u"newSpoolName"_s)->text(), u"Jungle Green"_s);
    QCOMPARE(dialog->findChild<QLabel *>(u"newSpoolProduct"_s)->text(),
             u"Acme PETG, from the tag on the reader"_s);
    // The certain one is chosen
    QCOMPARE(rowsIn(dialog), (QStringList{u"*Acme PETG Jungle Green | in Spoolman"_s,
                                          u"Spool 30 without a tag, 640 g left | only link"_s}));
    QCOMPARE(noteIn(dialog), QString());
    auto *weight = dialog->findChild<QSpinBox *>(u"newSpoolWeight"_s);
    auto *create = dialog->findChild<QPushButton *>(u"newSpoolCreate"_s);
    QCOMPARE(weight->value(), 1000);
    QCOMPARE(create->text(), u"Create"_s);
    QVERIFY(weight->isEnabled() && create->isEnabled());
    QCOMPARE(finished.count(), 0);

    m_fake->reply(200, Rolls);
    m_fake->reply(200, R"({"id":43})"_ba);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, rollsWith(43, R"([{"uid":"04A1B2C3D4E5F6"}])"_ba));
    create->click();
    QVERIFY(dialog && !create->isEnabled() && !weight->isEnabled());
    QCOMPARE(noteIn(dialog), u"Saving in Spoolman ..."_s);
    QTRY_VERIFY(!dialog);
    QTRY_COMPARE(chosenIn(&tab), u"43"_s);
    QCOMPARE(m_fake->lines().sliced(6),
             (QByteArrayList{"GET /api/v1/spool?allow_archived=true"_ba, "POST /api/v1/spool"_ba,
                             "POST /api/v1/spool/43/tag"_ba, "GET /api/v1/spool"_ba}));
    QCOMPARE(QJsonDocument::fromJson(m_fake->requests.at(7).body),
             QJsonDocument::fromJson(R"({"filament_id":2,"initial_weight":1000})"));
    QCOMPARE(QJsonDocument::fromJson(m_fake->requests.at(8).body).object().value(u"uid"_s).toString(), QString(Uid));
    QVERIFY(logContains(log, u"Spool #43 created and linked to the tag."_s));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{true});
    QCOMPARE(markIn(&tab), ui::Outcome::Done);
}

// Maker, filament and spool, with a typed weight
void TestSpoolman::tabNewSpoolUnknown()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    showInTab(&tab, Rolls);
    const QByteArray orange = Others.left(Others.indexOf("\n {"_ba) - 1);
    const QByteArray entry = R"([{"id":"green","manufacturer":"Acme","name":"Jungle Green","material":"PETG",)"
                             R"("density":1.27,"weight":1000,"diameter":1.75,"color_hex":"1B7A3E"}])"_ba;
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({orange}), entry});
    QVERIFY(dialog);
    QCOMPARE(rowsIn(dialog), QStringList{u"*Acme PETG Jungle Green | new"_s});
    auto *weight = dialog->findChild<QSpinBox *>(u"newSpoolWeight"_s);
    weight->selectAll();
    QTest::keyClicks(weight, u"750"_s);
    QCOMPARE(dialog->weight(), 750);
    m_fake->reply(200, listOf({orange}));
    m_fake->reply(200, Rolls);
    m_fake->reply(200, R"([{"id":2,"name":"Zeta"}])"_ba);
    m_fake->reply(200, R"({"id":5,"name":"Acme"})"_ba);
    m_fake->reply(200, R"({"id":9})"_ba);
    m_fake->reply(200, R"({"id":43})"_ba);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, rollsWith(43, R"([{"uid":"04A1B2C3D4E5F6"}])"_ba));
    dialog->findChild<QPushButton *>(u"newSpoolCreate"_s)->click();
    QTRY_VERIFY(!dialog);
    QTRY_COMPARE(chosenIn(&tab), u"43"_s);
    QCOMPARE(m_fake->lines().sliced(6),
             (QByteArrayList{"GET /api/v1/filament"_ba, "GET /api/v1/spool?allow_archived=true"_ba, "GET /api/v1/vendor"_ba,
                             "POST /api/v1/vendor"_ba, "POST /api/v1/filament"_ba, "POST /api/v1/spool"_ba,
                             "POST /api/v1/spool/43/tag"_ba, "GET /api/v1/spool"_ba}));
    QCOMPARE(QJsonDocument::fromJson(m_fake->requests.at(9).body), QJsonDocument::fromJson(R"({"name":"Acme"})"));
    const QJsonObject filament = QJsonDocument::fromJson(m_fake->requests.at(10).body).object();
    QCOMPARE(filament.value(u"vendor_id"_s).toInt(), 5);
    QCOMPARE(filament.value(u"name"_s).toString(), u"Jungle Green"_s);
    QCOMPARE(filament.value(u"external_id"_s).toString(), u"green"_s);
    QCOMPARE(QJsonDocument::fromJson(m_fake->requests.at(11).body),
             QJsonDocument::fromJson(R"({"filament_id":9,"initial_weight":750})"));
    QCOMPARE(markIn(&tab), ui::Outcome::Done);
}

// Only the user knows its spool
void TestSpoolman::tabNewSpoolSecondTag()
{
    osc::spoolman::Offer offer;
    offer.tag.brand = "Bambu Lab";
    offer.tag.twoTags = true;
    offer.problem = OSC_TR("SpoolmanLink", "Bambu Lab spools have two tags. If this is the second one, choose its "
                                           "spool, else the filament.");
    osc::spoolman::Filament black;
    black.id = 7;
    black.name = "Black";
    osc::spoolman::Spool tagged;
    tagged.id = 42;
    tagged.tags = {"AA01"};
    osc::spoolman::Spool weighed = tagged;
    weighed.id = 43;
    weighed.remainingWeight = 811.6;
    offer.choices = {{Choice::Kind::Filament, black, {}, {}}, {Choice::Kind::Spool, black, tagged, {}},
                     {Choice::Kind::Spool, black, weighed, {}}};
    NewSpoolDialog dialog(offer, nullptr);
    dialog.show();
    QCOMPARE(rowsIn(&dialog), (QStringList{u"Black | in Spoolman"_s, u"Spool 42 | second tag"_s,
                                           u"Spool 43, 812 g left | second tag"_s}));
    QVERIFY(noteIn(&dialog).startsWith(u"Bambu Lab spools have two tags."_s));
    auto *create = dialog.findChild<QPushButton *>(u"newSpoolCreate"_s);
    QVERIFY(!create->isEnabled());
    const auto rows = dialog.findChildren<QAbstractButton *>(u"newSpoolChoice"_s);
    QCOMPARE(dialog.focusWidget(), rows.first()); // choosing comes first
    rows.at(1)->click();
    QCOMPARE(noteIn(&dialog), QString());
    QVERIFY(create->isEnabled());
    QCOMPARE(create->text(), u"Link"_s);
}

// The rest on the tag is saved, too
void TestSpoolman::tabNewSpoolUsed()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    showInTab(&tab, Rolls);
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({Green}), "[]"_ba});
    QVERIFY(dialog);
    QCOMPARE(noteIn(dialog), QString());
    dialog->offer().tag.remaining = 400.4;
    const auto rows = dialog->findChildren<QAbstractButton *>(u"newSpoolChoice"_s);
    QCOMPARE(rows.size(), 2);
    rows.at(1)->click(); // has its own
    QCOMPARE(noteIn(dialog), QString());
    rows.at(0)->click();
    QCOMPARE(noteIn(dialog), u"400 g left, from the tag"_s);
    auto *weight = dialog->findChild<QSpinBox *>(u"newSpoolWeight"_s);
    weight->setValue(400);
    QCOMPARE(noteIn(dialog), QString()); // full, then
    weight->setValue(750);
    QCOMPARE(noteIn(dialog), u"400 g left, from the tag"_s);
    m_fake->reply(200, Rolls);
    m_fake->reply(200, R"({"id":43})"_ba);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, Rolls);
    dialog->findChild<QPushButton *>(u"newSpoolCreate"_s)->click();
    QTRY_VERIFY(!dialog);
    QTRY_COMPARE(m_fake->requests.size(), 10);
    QCOMPARE(QJsonDocument::fromJson(m_fake->requests.at(7).body),
             QJsonDocument::fromJson(R"({"filament_id":2,"initial_weight":750,"remaining_weight":400.4})"));
}

// The server came after the page was opened
void TestSpoolman::tabNewSpoolWithoutList()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(m_fake->url());
    QCOMPARE(m_fake->requests.size(), 0);
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({Green}), "[]"_ba});
    QVERIFY(dialog);
    m_fake->reply(200, Rolls);
    m_fake->reply(200, R"({"id":43})"_ba);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, Info027); // before the first list
    m_fake->reply(200, rollsWith(43, R"([{"uid":"04A1B2C3D4E5F6"}])"_ba));
    dialog->findChild<QPushButton *>(u"newSpoolCreate"_s)->click();
    QTRY_COMPARE(chosenIn(&tab), u"43"_s);
    QCOMPARE(markIn(&tab), ui::Outcome::Done);
}

// Another one chosen while the list loads stays
void TestSpoolman::tabNewSpoolChosenMeanwhile()
{
    attachReader(ReadyForTags);
    for (const bool other : {true, false}) {
        SpoolmanTab tab(m_reader);
        showInTab(&tab, Rolls);
        auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
        table->selectRow(0);
        const QString before = chosenIn(&tab);
        QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({Green}), "[]"_ba});
        QVERIFY(dialog);
        m_fake->reply(200, Rolls);
        m_fake->reply(200, R"({"id":43})"_ba);
        m_fake->reply(201, "{}"_ba);
        m_fake->reply(200, rollsWith(43, R"([{"uid":"04A1B2C3D4E5F6"}])"_ba));
        connect(dialog, &QDialog::finished, table, [table, other] {
            if (other)
                table->selectRow(1);
        });
        dialog->findChild<QPushButton *>(u"newSpoolCreate"_s)->click();
        QTRY_COMPARE(table->rowCount(), 3);
        QCoreApplication::processEvents();
        QCOMPARE(chosenIn(&tab), other ? u"31"_s : u"43"_s);
        QCOMPARE(before, u"30"_s);
    }
}

// Nothing is created by mistake
void TestSpoolman::newSpoolKeys()
{
    osc::spoolman::Offer offer;
    offer.tag.material = "PETG";
    offer.tag.weight = "1000";
    osc::spoolman::Filament f;
    for (int i = 1; i <= 8; ++i) {
        f.id = i;
        f.name = "Color " + std::to_string(i);
        offer.choices.push_back({Choice::Kind::Filament, f, {}, {}});
        offer.filaments.push_back(f);
    }
    offer.chosen = 0;
    NewSpoolDialog dialog(offer, nullptr);
    QSignalSpy wanted(&dialog, &NewSpoolDialog::createWanted);
    dialog.show();
    dialog.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&dialog));
    // Emptied: unknown, not the digits before
    auto *weight = dialog.findChild<QSpinBox *>(u"newSpoolWeight"_s);
    weight->setFocus();
    QTest::keyClick(weight, Qt::Key_End);
    for (int i = 0; i < 8; ++i)
        QTest::keyClick(weight, Qt::Key_Backspace);
    QCOMPARE(dialog.weight(), 0);
    dialog.findChild<QPushButton *>(u"newSpoolCreate"_s)->setFocus();
    QCOMPARE(dialog.weight(), 0);
    weight->setValue(1000);
    weight->selectAll();
    QTest::keyClick(weight, Qt::Key_Delete);
    QCOMPARE(dialog.weight(), 0);
    QTest::keyClicks(weight, u"25"_s);
    QCOMPARE(dialog.weight(), 25);
    // The arrow keys keep the row in sight
    const auto rows = dialog.findChildren<QAbstractButton *>(u"newSpoolChoice"_s);
    rows.first()->setFocus();
    for (int i = 1; i < 8; ++i)
        QTest::keyClick(dialog.focusWidget(), Qt::Key_Down);
    QVERIFY(rows.last()->isChecked());
    QCOMPARE(rows.last()->visibleRegion().boundingRect().height(), rows.last()->height());
    // Enter opens the list
    auto *other = dialog.findChild<QAbstractButton *>(u"newSpoolOther"_s);
    for (const Qt::Key key : {Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space}) {
        other->setFocus();
        QTest::keyClick(other, key);
        QPointer<QDialog> all = dialog.findChild<QDialog *>(u"filamentDialog"_s);
        QVERIFY(all);
        all->reject();
        QTRY_VERIFY(!all);
    }
    QCOMPARE(wanted.count(), 0);
    QTest::keyClick(rows.last(), Qt::Key_Return);
    QCOMPARE(wanted.count(), 1); // the default button
}

// A spool without a tag gets it
void TestSpoolman::tabNewSpoolLinks()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    showInTab(&tab, Rolls);
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({Green}), "[]"_ba});
    QVERIFY(dialog);
    dialog->findChildren<QAbstractButton *>(u"newSpoolChoice"_s).at(1)->click();
    auto *weight = dialog->findChild<QSpinBox *>(u"newSpoolWeight"_s);
    auto *link = dialog->findChild<QPushButton *>(u"newSpoolCreate"_s);
    QVERIFY(!weight->isEnabled()); // it has its own
    QCOMPARE(link->text(), u"Link"_s);

    // Another spool got the tag meanwhile: not moved
    m_fake->reply(200, Info027);
    m_fake->reply(409, R"({"message":"m","spool_id":31,"filament_id":null})"_ba);
    m_fake->reply(200, "[]"_ba);
    answerNextDialog(QMessageBox::No, u"Tag 04A1B2C3D4E5F6 is linked to spool 31."_s);
    link->click();
    QTRY_VERIFY(dialog && link->isEnabled());
    QCOMPARE(m_fake->requests.size(), 9);
    QCOMPARE(link->text(), u"Link"_s);
    QVERIFY(dialog->isVisible());
    QCOMPARE(finished.count(), 0);

    m_fake->reply(200, Info027);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, QByteArray(Rolls).replace(R"("remaining_weight":640,"tags":[])",
                                                 R"("remaining_weight":640,"tags":[{"uid":"04A1B2C3D4E5F6"}])"));
    link->click();
    QTRY_VERIFY(!dialog);
    QTRY_COMPARE(chosenIn(&tab), u"30"_s);
    QCOMPARE(m_fake->lines().sliced(9), (QByteArrayList{"GET /api/v1/info"_ba, "POST /api/v1/spool/30/tag"_ba,
                                                        "GET /api/v1/spool"_ba}));
    QVERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 linked to spool 30."_s));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{true});
    QCOMPARE(markIn(&tab), ui::Outcome::Done);
}

// Nothing fits: any filament of Spoolman, by hand
void TestSpoolman::tabNewSpoolOther()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    showInTab(&tab, Rolls);
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({Others}), "[]"_ba, "[]"_ba});
    QVERIFY(dialog);
    QCOMPARE(m_fake->lines().last(), "GET /api/v1/external/material"_ba);
    QCOMPARE(rowsIn(dialog), QStringList());
    QVERIFY(noteIn(dialog).startsWith(u"Density or diameter of this filament is unknown"_s));
    auto *create = dialog->findChild<QPushButton *>(u"newSpoolCreate"_s);
    QVERIFY(!create->isEnabled());
    QCOMPARE(create->toolTip(), u"Choose a filament first."_s);
    QCOMPARE(dialog->findChild<QSpinBox *>(u"newSpoolWeight"_s)->value(), 0);

    QPointer<QDialog> all;
    QListWidget *list = nullptr;
    QLineEdit *search = nullptr;
    QPushButton *choose = nullptr;
    const auto open = [&] {
        dialog->findChild<QAbstractButton *>(u"newSpoolOther"_s)->click();
        all = dialog->findChild<QDialog *>(u"filamentDialog"_s);
        QVERIFY(all);
        list = all->findChild<QListWidget *>(u"filamentList"_s);
        search = all->findChild<QLineEdit *>(u"filamentSearch"_s);
        choose = all->findChild<QPushButton *>(u"filamentChoose"_s);
    };
    open();
    QVERIFY(choose);
    QCOMPARE(list->count(), 2);
    QCOMPARE(list->item(0)->text(), u"#4 Acme PETG Chalky Blue, 1000 g"_s);
    QCOMPARE(list->item(1)->text(), u"#3 Zeta ABS Orange, 750 g"_s);
    QVERIFY(!choose->isEnabled());
    search->setText(u"orange zeta"_s);
    QCOMPARE(list->count(), 1);
    QVERIFY(choose->isEnabled()); // the only one
    search->setText(u"750"_s); // as shown
    QCOMPARE(list->count(), 1);
    QCOMPARE(list->item(0)->data(Qt::UserRole).toInt(), 3);
    search->setText(u"nothing like it"_s);
    QCOMPARE(list->count(), 1);
    QCOMPARE(list->item(0)->text(), u"No filament found"_s);
    list->setCurrentRow(0);
    QVERIFY(!choose->isEnabled());
    emit list->itemDoubleClicked(list->item(0));
    QVERIFY(all->isVisible());
    all->reject();
    QTRY_VERIFY(!all);
    QCOMPARE(rowsIn(dialog), QStringList());

    // Its free spools come with it, only once
    const QStringList rows{u"*Zeta ABS Orange | in Spoolman"_s, u"Spool 31 without a tag, 215 g left | only link"_s};
    for (int i = 0; i < 2; ++i) {
        open();
        QVERIFY(choose);
        search->setText(u"orange"_s);
        choose->click();
        QTRY_VERIFY(!all);
        QCOMPARE(rowsIn(dialog), rows);
    }
    QCOMPARE(noteIn(dialog), QString());
    QCOMPARE(dialog->findChild<QSpinBox *>(u"newSpoolWeight"_s)->value(), 1000); // the tag's
    QVERIFY(create->isEnabled());
    const qsizetype before = m_fake->requests.size();
    m_fake->reply(200, Rolls);
    m_fake->reply(200, R"({"id":44})"_ba);
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, rollsWith(44, R"([{"uid":"04A1B2C3D4E5F6"}])"_ba));
    create->click();
    QTRY_COMPARE(chosenIn(&tab), u"44"_s);
    QCOMPARE(m_fake->lines().sliced(before),
             (QByteArrayList{"GET /api/v1/spool?allow_archived=true"_ba, "POST /api/v1/spool"_ba,
                             "POST /api/v1/spool/44/tag"_ba, "GET /api/v1/spool"_ba}));
    QCOMPARE(QJsonDocument::fromJson(m_fake->requests.at(before + 1).body),
             QJsonDocument::fromJson(R"({"filament_id":3,"initial_weight":1000})"));
}

// The tag has a spool or filament: shown
void TestSpoolman::tabNewSpoolOwner()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    loadListInTab(&tab);
    auto *archived = tab.findChild<QCheckBox *>(u"spoolmanShowArchived"_s);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->clearSelection();
    m_fake->reply(200, Info027);
    m_fake->reply(200, SpoolList);
    readForNew(&tab, greenTag());
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{false}); // none was created
    QVERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 belongs to spool 5."_s));
    QCOMPARE(chosenIn(&tab), u"5"_s);
    QCOMPARE(markIn(&tab), ui::Outcome::None);
    QCOMPARE(m_fake->requests.size(), 4);

    // Archived, so not in the list yet
    const QByteArray all = Rolls.chopped(1)
        + R"(,{"id":32,"archived":true,"filament":{"id":2},"tags":[{"uid":"04A1B2C3D4E5F6"}]}])"_ba;
    showInTab(&tab, Rolls);
    QVERIFY(!archived->isChecked());
    m_fake->reply(200, Info027);
    m_fake->reply(200, all);
    m_fake->reply(200, all);
    readForNew(&tab, greenTag());
    QTRY_COMPARE(chosenIn(&tab), u"32"_s);
    QVERIFY(archived->isChecked());
    QCOMPARE(finished.takeFirst(), QVariantList{false});
    QCOMPARE(m_fake->lines().last(), "GET /api/v1/spool?allow_archived=true"_ba);

    m_fake->reply(200, Info027);
    m_fake->reply(200, Rolls);
    m_fake->reply(200, FilamentList);
    readForNew(&tab, greenTag());
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{false});
    QVERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 belongs to filament 7 (Vendor A - Test Silk)."_s));
    QTest::qWait(20);
    QVERIFY(!tab.findChild<NewSpoolDialog *>());
    for (const QByteArray &line : m_fake->lines())
        QVERIFY2(line.startsWith("GET "), line.constData());
}

// Goes on where it failed: no second spool
void TestSpoolman::tabNewSpoolTryAgain()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    QSignalSpy finished(&tab, &SpoolmanTab::finished);
    showInTab(&tab, Rolls);
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({Green}), "[]"_ba});
    QVERIFY(dialog);
    auto *create = dialog->findChild<QPushButton *>(u"newSpoolCreate"_s);
    auto *buttons = dialog->findChild<QDialogButtonBox *>();
    m_fake->reply(200, Rolls);
    m_fake->reply(200, R"({"id":43})"_ba);
    m_fake->reply(500, R"({"message":"made up"})"_ba);
    create->click();
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{false});
    QVERIFY(dialog && dialog->isVisible());
    QCOMPARE(noteIn(dialog), u"Spool #43 was created, but the tag is not linked: The Spoolman server answered with "
                             "HTTP 500: made up"_s);
    // Only again or close
    QCOMPARE(create->text(), u"Try again"_s);
    QVERIFY(create->isEnabled());
    QVERIFY(buttons->button(QDialogButtonBox::Close)->isVisible());
    QVERIFY(!buttons->button(QDialogButtonBox::Cancel)->isVisible());
    QVERIFY(!dialog->findChild<QSpinBox *>(u"newSpoolWeight"_s)->isEnabled());
    for (const QAbstractButton *row : dialog->findChildren<QAbstractButton *>(u"newSpoolChoice"_s))
        QVERIFY(!row->isEnabled());
    QVERIFY(!dialog->findChild<QAbstractButton *>(u"newSpoolOther"_s)->isEnabled());
    QTest::qWait(20);
    QCOMPARE(m_fake->requests.size(), 9); // no list in between

    m_fake->reply(200, rollsWith(43, "[]"_ba));
    m_fake->reply(201, "{}"_ba);
    m_fake->reply(200, rollsWith(43, R"([{"uid":"04A1B2C3D4E5F6"}])"_ba));
    create->click();
    QTRY_VERIFY(!dialog);
    QTRY_COMPARE(chosenIn(&tab), u"43"_s);
    QCOMPARE(finished.takeFirst(), QVariantList{true});
    QCOMPARE(markIn(&tab), ui::Outcome::Done);
    QCOMPARE(m_fake->lines().sliced(9),
             (QByteArrayList{"GET /api/v1/spool?allow_archived=true"_ba, "POST /api/v1/spool/43/tag"_ba,
                             "GET /api/v1/spool"_ba}));
    QCOMPARE(m_fake->lines().count("POST /api/v1/spool"_ba), 1);

    // Given up: the list shows what is there
    dialog = offerInTab(&tab, {Info027, Rolls, listOf({Green}), "[]"_ba});
    QVERIFY(dialog);
    const qsizetype before = m_fake->requests.size();
    m_fake->reply(200, Rolls);
    m_fake->reply(200, R"({"id":44})"_ba);
    m_fake->reply(500, R"({"message":"made up"})"_ba);
    m_fake->reply(200, rollsWith(44, "[]"_ba));
    dialog->findChild<QPushButton *>(u"newSpoolCreate"_s)->click();
    QTRY_COMPARE(finished.count(), 1);
    dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Close)->click();
    QTRY_VERIFY(!dialog);
    QTRY_COMPARE(chosenIn(&tab), u"44"_s);
    QCOMPARE(m_fake->requests.size(), before + 4);
    QCOMPARE(markIn(&tab), ui::Outcome::Failed);
}

// The numbers belong to the former one
void TestSpoolman::tabNewSpoolOtherServer()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    QSignalSpy finished(&tab, &SpoolmanTab::finished);
    auto *url = tab.findChild<QLineEdit *>(u"spoolmanUrl"_s);
    showInTab(&tab, Rolls);
    const QByteArrayList answers{Info027, Rolls, listOf({Green}), "[]"_ba};
    // While it looks for the filament
    for (const QByteArray &answer : answers)
        m_fake->reply(200, answer);
    readForNew(&tab, greenTag());
    url->setText(m_fake->url(u"/other"_s));
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanNew"_s)->isEnabled());
    QCOMPARE(m_fake->requests.size(), 6);
    QTest::qWait(20);
    QVERIFY(!tab.findChild<NewSpoolDialog *>());
    // While the question is open
    url->setText(m_fake->url());
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, answers);
    QVERIFY(dialog);
    url->setText(m_fake->url(u"/other"_s));
    dialog->findChild<QPushButton *>(u"newSpoolCreate"_s)->click();
    QTRY_VERIFY(!dialog);
    QTest::qWait(20);
    QCOMPARE(m_fake->requests.size(), 10);
    QCOMPARE(finished.count(), 0);
}

void TestSpoolman::tabNewSpoolCancel()
{
    attachReader(ReadyForTags);
    SpoolmanTab tab(m_reader);
    QSignalSpy finished(&tab, &SpoolmanTab::finished);
    showInTab(&tab, Rolls);
    QPointer<NewSpoolDialog> dialog = offerInTab(&tab, {Info027, Rolls, listOf({Green}), "[]"_ba});
    QVERIFY(dialog);
    dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Cancel)->click();
    QTRY_VERIFY(!dialog);
    QTest::qWait(20);
    QCOMPARE(m_fake->requests.size(), 6);
    for (const QByteArray &line : m_fake->lines())
        QVERIFY2(line.startsWith("GET "), line.constData());
    QCOMPARE(finished.count(), 0);
    QVERIFY(tab.findChild<QPushButton *>(u"spoolmanNew"_s)->isEnabled());
}

void TestSpoolman::newSpoolDialog()
{
    osc::spoolman::Offer offer;
    offer.tag.brand = "Acme";
    offer.tag.material = "PETG";
    offer.tag.hex = "1B7A3E";
    const auto filament = [](int id, const char *name, double weight) {
        osc::spoolman::Filament f;
        f.id = id;
        f.vendor = "Acme";
        f.material = "PETG";
        f.name = name;
        f.values.weight = weight;
        return f;
    };
    osc::spoolman::Spool bare;
    bare.id = 30;
    offer.choices = {{Choice::Kind::Filament, filament(2, "Jungle Green", 0), {}, {}},
                     {Choice::Kind::Filament, filament(4, "Moss", 750), {}, {}},
                     {Choice::Kind::Spool, filament(2, "Jungle Green", 0), bare, {}},
                     {Choice::Kind::New, filament(0, "Lime", 1000), {}, {}}};
    NewSpoolDialog dialog(offer, nullptr);
    QSignalSpy wanted(&dialog, &NewSpoolDialog::createWanted);
    dialog.show();
    // Without a color name the product alone
    QCOMPARE(dialog.findChild<QLabel *>(u"newSpoolName"_s)->text(), u"Acme PETG"_s);
    QVERIFY(!dialog.findChild<QLabel *>(u"newSpoolProduct"_s));
    QCOMPARE(rowsIn(&dialog),
             (QStringList{u"Acme PETG Jungle Green | in Spoolman"_s, u"Acme PETG Moss | in Spoolman"_s,
                          u"Spool 30 without a tag | only link"_s, u"Acme PETG Lime | new"_s}));
    QVERIFY(!dialog.findChild<QAbstractButton *>(u"newSpoolOther"_s)); // Spoolman has none
    auto *create = dialog.findChild<QPushButton *>(u"newSpoolCreate"_s);
    auto *weight = dialog.findChild<QSpinBox *>(u"newSpoolWeight"_s);
    QVERIFY(!create->isEnabled());

    // The weight follows until one is typed
    const QList<QAbstractButton *> rows = dialog.findChildren<QAbstractButton *>(u"newSpoolChoice"_s);
    QCOMPARE(rows.size(), 4);
    rows.at(0)->click();
    QCOMPARE(dialog.weight(), 0); // unknown
    QCOMPARE(weight->text().trimmed(), QString());
    QVERIFY(create->isEnabled());
    rows.at(1)->click();
    QCOMPARE(dialog.weight(), 750);
    rows.at(3)->click();
    QCOMPARE(dialog.weight(), 1000);
    QCOMPARE(dialog.choice().filament.name, std::string("Lime"));
    weight->setValue(900);
    rows.at(2)->click();
    QVERIFY(!weight->isEnabled());
    QCOMPARE(create->text(), u"Link"_s);
    rows.at(1)->click();
    QCOMPARE(dialog.weight(), 900);
    QCOMPARE(create->text(), u"Create"_s);
    weight->setValue(60000);
    QCOMPARE(dialog.weight(), int(osc::spoolman::MaxWeight));

    // Not to be closed while it saves
    create->click();
    QCOMPARE(wanted.count(), 1);
    dialog.begin();
    QVERIFY(!create->isEnabled() && !weight->isEnabled() && !rows.at(0)->isEnabled());
    dialog.reject();
    QVERIFY(dialog.isVisible());
    SpoolmanLink::Result result;
    result.code = u"declined"_s;
    dialog.end(result, 0);
    QVERIFY(dialog.isVisible() && create->isEnabled() && weight->isEnabled() && rows.at(0)->isEnabled());
    QCOMPARE(create->text(), u"Create"_s);
    QVERIFY(!dialog.isChanged());

    dialog.begin();
    result.code = u"http"_s;
    result.message = u"made up"_s;
    result.sent = true;
    dialog.end(result, 0);
    QCOMPARE(noteIn(&dialog), u"made up"_s);
    QVERIFY(dialog.isChanged());
    QCOMPARE(dialog.spoolId(), 0);
    // Declining the second try opens nothing again
    dialog.begin();
    result = {};
    result.code = u"declined"_s;
    dialog.end(result, 0);
    QCOMPARE(create->text(), u"Try again"_s);
    QVERIFY(create->isEnabled() && !weight->isEnabled() && !rows.at(0)->isEnabled());
    dialog.begin();
    result = {};
    result.spoolId = 43;
    dialog.end(result, 43);
    QVERIFY(!dialog.isVisible());
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(dialog.spoolId(), 43);
}

void TestSpoolman::weighDialog()
{
    SpoolmanSpool spool;
    spool.id = 14;
    spool.remainingWeight = 640;
    spool.core.fullWeight = 1000;
    for (const bool known : {true, false}) {
        if (known)
            spool.core.values.emptySpool = 193;
        else
            spool.core.values.emptySpool.reset();
        WeighDialog dialog(spool, nullptr);
        dialog.show();
        auto *scale = dialog.findChild<QDoubleSpinBox *>(u"weighScale"_s);
        auto *empty = dialog.findChild<QDoubleSpinBox *>(u"weighEmpty"_s);
        auto *left = dialog.findChild<QLabel *>(u"weighLeft"_s);
        auto *note = dialog.findChild<QLabel *>(u"weighNote"_s);
        const QPushButton *save = dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
        QCOMPARE(dialog.windowTitle(), u"Weigh spool 14"_s);
        QCOMPARE(empty->text().trimmed(), known ? u"193 g"_s : QString());
        QVERIFY(scale->text().trimmed().isEmpty() && !save->isEnabled());
        QCOMPARE(note->text(), u"before: 640 g"_s);
        // Typed as on a kitchen scale
        QTest::keyClicks(scale, u"408"_s);
        QCOMPARE(scale->value(), 408.);
        QCOMPARE(save->isEnabled(), known);
        if (!known)
            QTest::keyClicks(empty, u"193"_s);
        QCOMPARE(left->text(), u"Remaining: 215 g"_s);
        QVERIFY(save->isEnabled());
        QCOMPARE(dialog.scale(), 408.);
        QCOMPARE(dialog.emptySpool(), 193.);
        scale->setValue(192.9);
        QCOMPARE(scale->text(), scale->locale().toString(192.9, 'f', 1) + u" g"_s);
        QVERIFY(!save->isEnabled());
        QCOMPARE(note->text(), u"Lighter than the empty spool"_s);
        scale->setValue(193);
        QCOMPARE(left->text(), u"Remaining: 0 g"_s);
        QVERIFY(save->isEnabled());
    }
    // Rounded here, but not changed for Spoolman
    spool.core.values.emptySpool = 246.35;
    WeighDialog fine(spool, nullptr);
    auto *empty = fine.findChild<QDoubleSpinBox *>(u"weighEmpty"_s);
    QCOMPARE(fine.emptySpool(), 246.35);
    empty->setValue(250);
    QCOMPARE(fine.emptySpool(), 250.);
    // 0 g needs a full weight
    spool.core.fullWeight = 0;
    WeighDialog bare(spool, nullptr);
    const QPushButton *save = bare.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
    bare.findChild<QDoubleSpinBox *>(u"weighEmpty"_s)->setValue(200);
    bare.findChild<QDoubleSpinBox *>(u"weighScale"_s)->setValue(200);
    QVERIFY(!save->isEnabled());
    QCOMPARE(bare.findChild<QLabel *>(u"weighNote"_s)->text(), u"Nothing left: use \"Spool empty\""_s);
    bare.findChild<QDoubleSpinBox *>(u"weighScale"_s)->setValue(201);
    QVERIFY(save->isEnabled());
}

void TestSpoolman::tabWeigh()
{
    SpoolmanTab tab(m_reader); // needs no reader
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    auto *weigh = tab.findChild<QPushButton *>(u"spoolmanWeigh"_s);
    QVERIFY(!weigh->isEnabled());
    loadListInTab(&tab);
    QVERIFY(!weigh->isEnabled());
    QCOMPARE(weigh->toolTip(), u"Select a spool in the list first."_s);
    tab.findChild<QTableWidget *>(u"spoolTable"_s)->selectRow(0);
    QVERIFY(weigh->isEnabled());
    // Closed without saving
    weigh->click();
    QPointer<WeighDialog> dialog = tab.findChild<WeighDialog *>();
    dialog->reject();
    QTRY_VERIFY(!dialog);
    QCOMPARE(m_fake->requests.size(), 2);
    weigh->click();
    dialog = tab.findChild<WeighDialog *>();
    dialog->findChild<QDoubleSpinBox *>(u"weighScale"_s)->setValue(408);
    dialog->findChild<QDoubleSpinBox *>(u"weighEmpty"_s)->setValue(193);
    m_fake->reply(200, "{}"_ba);
    m_fake->reply(200, R"({"id":5,"remaining_weight":215})"_ba);
    m_fake->reply(200, QByteArray(SpoolList).replace("742.5", "215"));
    dialog->accept();
    QTRY_COMPARE(m_fake->requests.size(), 5);
    QCOMPARE(m_fake->lines().sliced(2), (QByteArrayList{"PATCH /api/v1/spool/5"_ba, "PUT /api/v1/spool/5/measure"_ba,
                                                        "GET /api/v1/spool"_ba}));
    QCOMPARE(m_fake->requests.at(3).body, R"({"weight":408})"_ba);
    QVERIFY(logContains(log, u"Spool 5: 215 g left."_s));
    QCOMPARE(finished.value(0), QVariantList{true});
    QTRY_COMPARE(tab.findChild<QTableWidget *>(u"spoolTable"_s)->item(0, 4)->text(), u"215 g"_s);
    QCOMPARE(markIn(&tab), ui::Outcome::Done);
    weigh->click(); // the next action
    QCOMPARE(markIn(&tab), ui::Outcome::None);
}

void TestSpoolman::tabRetire()
{
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), finished(&tab, &SpoolmanTab::finished);
    loadListInTab(&tab);
    auto *table = tab.findChild<QTableWidget *>(u"spoolTable"_s);
    auto *retire = tab.findChild<QPushButton *>(u"spoolmanEmpty"_s);
    table->selectRow(1); // in the archive
    QVERIFY(!retire->isEnabled());
    QCOMPARE(retire->toolTip(), u"The spool is in the archive already."_s);
    table->selectRow(0);
    QVERIFY(retire->isEnabled());
    const auto click = [](const QString &button) {
        auto *timer = new QTimer(qApp);
        QObject::connect(timer, &QTimer::timeout, timer, [timer, button] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box)
                return;
            timer->deleteLater();
            timer->stop();
            QVERIFY2(box->text().contains(u"spool 5 (Vendor A Test PLA)"_s), qPrintable(box->text()));
            for (QAbstractButton *b : box->buttons()) {
                if (b->text() == button)
                    return b->click();
            }
            box->reject();
            QFAIL(qPrintable(button));
        });
        timer->start(20);
    };
    click(u"Cancel"_s);
    retire->click();
    QTRY_VERIFY(retire->isEnabled());
    QCOMPARE(m_fake->requests.size(), 2);
    m_fake->reply(204);
    m_fake->reply(200, "{}"_ba);
    m_fake->reply(200, "[]"_ba);
    click(u"Spool is empty"_s);
    retire->click();
    QTRY_COMPARE(table->rowCount(), 0);
    QCOMPARE(m_fake->lines().sliced(2), (QByteArrayList{"DELETE /api/v1/spool/5/tag/04A1B2C3D4E5F6"_ba,
                                                        "PATCH /api/v1/spool/5"_ba, "GET /api/v1/spool"_ba}));
    QVERIFY(logContains(log, u"Spool 5 is in the archive."_s));
    QCOMPARE(finished.count(), 1); // not for "Cancel"
    QCOMPARE(finished.takeFirst(), QVariantList{true});
    QCOMPARE(markIn(&tab), ui::Outcome::None); // the spool is gone
}

void TestSpoolman::tabFindFilament()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    m_fake->reply(200, Info027);
    m_fake->reply(200, FilamentList);
    readInTab(&tab, u"spoolmanFind"_s);
    QTRY_VERIFY(logContains(
        log, u"Tag 04A1B2C3D4E5F6 belongs to filament 7 (Vendor A - Test Silk)."_s));
    QCOMPARE(m_fake->lines(),
             (QByteArrayList{"GET /api/v1/info"_ba, "GET /api/v1/spool"_ba, "GET /api/v1/info"_ba,
                             "GET /api/v1/spool?tag=04A1B2C3D4E5F6&allow_archived=true"_ba,
                             "GET /api/v1/info"_ba,
                             "GET /api/v1/filament?tag=04A1B2C3D4E5F6"_ba}));
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanFind"_s)->isEnabled());

    // Filament without vendor and name
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    m_fake->reply(200, Info027);
    m_fake->reply(200, R"([{"id":9,"tags":[{"uid":"04A1B2C3D4E5F6"}]}])"_ba);
    readInTab(&tab, u"spoolmanFind"_s);
    QTRY_VERIFY(logContains(log, u"Tag 04A1B2C3D4E5F6 belongs to filament 9."_s));
}

void TestSpoolman::tabFindNothing()
{
    attachReader(ReadyWithSelect);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    loadListInTab(&tab);
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    m_fake->reply(200, Info027);
    m_fake->reply(200, R"([{"id":8,"tags":[{"uid":"AABB"}]}])"_ba);
    readInTab(&tab, u"spoolmanFind"_s);
    QTRY_VERIFY(logContains(log, u"No spool or filament is linked to tag 04A1B2C3D4E5F6."_s));
    QCOMPARE(m_fake->requests.size(), 6);
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanFind"_s)->isEnabled());

    // Failing filament lookup is reported
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    m_fake->reply(200, Info027);
    m_fake->reply(500, R"({"message":"boom"})"_ba);
    readInTab(&tab, u"spoolmanFind"_s);
    QTRY_VERIFY(logContains(log, u"The Spoolman server answered with HTTP 500: boom"_s));
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanFind"_s)->isEnabled());
}

void TestSpoolman::tabPlainHttpWarning()
{
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    auto *refresh = tab.findChild<QPushButton *>(u"spoolmanRefresh"_s);
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(m_fake->url());
    tab.findChild<QLineEdit *>(u"spoolmanUser"_s)->setText(u"alice"_s);
    tab.findChild<QLineEdit *>(u"spoolmanPassword"_s)->setText(u"s3cret"_s);

    // Declined: nothing is sent
    {
        DialogGuard no(QMessageBox::No);
        refresh->click();
        QTRY_VERIFY(logContains(log, u"Nothing sent: the password goes over http://"_s));
        QCOMPARE(no.count, 1);
    }
    QVERIFY(m_fake->requests.isEmpty());
    QVERIFY(refresh->isEnabled());

    // Asked again, confirmed
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    {
        DialogGuard yes(QMessageBox::Yes);
        refresh->click();
        QTRY_COMPARE(m_fake->requests.size(), 2);
        QCOMPARE(yes.count, 1);
    }
    QCOMPARE(m_fake->requests.first().headers.value("authorization"_ba),
             "Basic YWxpY2U6czNjcmV0"_ba);
    QTRY_VERIFY(refresh->isEnabled());

    // Same server: no second question
    m_fake->reply(200, "[]"_ba);
    {
        DialogGuard no(QMessageBox::No);
        refresh->click();
        QTRY_COMPARE(m_fake->requests.size(), 3);
        QTRY_VERIFY(refresh->isEnabled());
        QCOMPARE(no.count, 0);
    }

    // Other server address: asked again
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(m_fake->url(u"/spoolman"_s));
    {
        DialogGuard no(QMessageBox::No);
        refresh->click();
        QTRY_COMPARE(no.count, 1);
        QTRY_VERIFY(refresh->isEnabled());
    }
    QCOMPARE(m_fake->requests.size(), 3);

    // Without user name no password, no question
    tab.findChild<QLineEdit *>(u"spoolmanUser"_s)->setText(u"  "_s);
    m_fake->reply(200, Info027);
    m_fake->reply(200, "[]"_ba);
    {
        DialogGuard no(QMessageBox::No);
        refresh->click();
        QTRY_COMPARE(m_fake->requests.size(), 5);
        QTRY_VERIFY(refresh->isEnabled());
        QCOMPARE(no.count, 0);
    }
    QVERIFY(!m_fake->requests.last().headers.contains("authorization"_ba));
}

// A password stays with its server
void TestSpoolman::tabPasswordStaysWithServer()
{
    const QByteArray first = "Basic " + "alice:s3cret"_ba.toBase64();
    const QByteArray second = "Basic " + "alice:other"_ba.toBase64();
    FakeSpoolman other;
    DialogGuard yes(QMessageBox::Yes); // unencrypted: confirmed
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    auto *url = tab.findChild<QLineEdit *>(u"spoolmanUrl"_s);
    auto *password = tab.findChild<QLineEdit *>(u"spoolmanPassword"_s);
    auto *refresh = tab.findChild<QPushButton *>(u"spoolmanRefresh"_s);
    const auto use = [&](const QString &address) {
        url->setText(address);
        emit url->editingFinished();
    };
    QString checked;
    const auto sentTo = [&](FakeSpoolman &server) {
        const qsizetype before = server.requests.size();
        if (std::exchange(checked, url->text()) != url->text())
            server.reply(200, Info027); // first request to this address
        server.reply(200, "[]"_ba);
        refresh->click();
        if (!QTest::qWaitFor([&] { return server.requests.size() > before && refresh->isEnabled(); }))
            return "no request"_ba;
        return server.requests.last().headers.value("authorization"_ba);
    };
    use(m_fake->url());
    tab.findChild<QLineEdit *>(u"spoolmanUser"_s)->setText(u"alice"_s);
    password->setText(u"s3cret"_s);
    emit password->editingFinished();
    QCOMPARE(sentTo(*m_fake), first);
    QCOMPARE(yes.count, 1);

    // Other address: neither password nor user name
    use(other.url());
    QCOMPARE(sentTo(other), QByteArray());
    QVERIFY(logContains(log, u"belongs to "_s + m_fake->url()));
    const qsizetype hints = log.size();
    QCOMPARE(sentTo(other), QByteArray());
    QCOMPARE(log.size(), hints); // said once
    QCOMPARE(yes.count, 1); // nothing secret, no question
    for (const QList<QVariant> &entry : log)
        QVERIFY(!entry.at(0).toString().contains(u"s3cret"_s));
    // Back without typing again, also with another path
    use(m_fake->url());
    QCOMPARE(sentTo(*m_fake), first);
    use(m_fake->url(u"/spoolman"_s));
    QCOMPARE(sentTo(*m_fake), first);

    // New password belongs to the new server
    use(other.url());
    const int asked = yes.count;
    password->setText(u"other"_s);
    QCOMPARE(sentTo(other), second);
    QCOMPARE(yes.count, asked + 1);
    QCOMPARE(QSettings().value(u"spoolman/passwordServer"_s).toString(), other.url());
    use(m_fake->url());
    QCOMPARE(sentTo(*m_fake), QByteArray());

    // No valid address: waits in its field
    use(u"example"_s);
    password->setText(u"later"_s);
    emit password->editingFinished();
    QCOMPARE(password->text(), u"later"_s);
    QCOMPARE(QSettings().value(u"spoolman/passwordServer"_s).toString(), other.url());

    // Clearing the user name forgets the server too
    password->clear();
    auto *user = tab.findChild<QLineEdit *>(u"spoolmanUser"_s);
    emit user->editingFinished();
    user->clear();
    emit user->editingFinished();
    QVERIFY(!QSettings().contains(u"spoolman/passwordServer"_s));
}

void TestSpoolman::passwordServer_data()
{
    QTest::addColumn<QString>("saved");
    QTest::addColumn<QString>("server");
    QTest::addColumn<bool>("fits");
    const auto row = [](const char *name, const QString &a, const QString &b, bool fits) {
        QTest::newRow(name) << a << b << fits;
    };
    row("same", u"https://a.example"_s, u"https://a.example"_s, true);
    row("path, case, port", u"https://a.example"_s, u" HTTPS://A.example:443/spoolman/ "_s, true);
    row("own port", u"http://a.example:7912"_s, u"http://a.example:7912/x"_s, true);
    row("other host", u"https://a.example"_s, u"https://b.example"_s, false);
    row("subdomain", u"https://a.example"_s, u"https://evil.a.example"_s, false);
    row("host as prefix", u"https://a.example"_s, u"https://a.example.evil.example"_s, false);
    row("other port", u"https://a.example"_s, u"https://a.example:8443"_s, false);
    row("no encryption", u"https://a.example"_s, u"http://a.example"_s, false);
    row("IPv6", u"http://[::1]:7912"_s, u"http://[::1]:7912/"_s, true);
    row("none saved", QString(), u"https://a.example"_s, false);
    row("invalid", u"https://a.example"_s, u"a.example"_s, false);
    row("both invalid", QString(), QString(), false);
}

void TestSpoolman::passwordServer()
{
    QFETCH(QString, saved);
    QFETCH(QString, server);
    QFETCH(bool, fits);
    QSettings().setValue(SpoolmanLink::passwordServerKey(), saved);
    QCOMPARE(SpoolmanLink::passwordFits(server), fits);
}

void TestSpoolman::tabHttpsWithoutWarning()
{
    // Free a port: fails fast, TLS or not
    QTcpServer probe;
    QVERIFY(probe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = probe.serverPort();
    probe.close();
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(u"https://127.0.0.1:%1"_s.arg(port));
    tab.findChild<QLineEdit *>(u"spoolmanUser"_s)->setText(u"alice"_s);
    DialogGuard no(QMessageBox::No);
    tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->click();
    QTRY_VERIFY(logContains(log, u"The Spoolman server cannot be reached: "_s));
    QCOMPARE(no.count, 0);
    QVERIFY(!logContains(log, u"Nothing sent"_s));
}

void TestSpoolman::tabRejectsUrlWithPassword()
{
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    auto *url = tab.findChild<QLineEdit *>(u"spoolmanUrl"_s);
    url->setText(m_fake->url());
    emit url->editingFinished();
    QCOMPARE(QSettings().value(u"spoolman/url"_s).toString(), m_fake->url());

    url->setText(u"http://alice:topsecret@127.0.0.1:1"_s);
    emit url->editingFinished();
    QCOMPARE(QSettings().value(u"spoolman/url"_s).toString(), m_fake->url());
    QCOMPARE(log.size(), 1);
    QVERIFY(!log.at(0).at(0).toString().contains(u"topsecret"_s));
    tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->click();
    QVERIFY(m_fake->requests.isEmpty());
}

namespace {

const auto Lan = "http://spoolman.local:7912"_L1;
const QByteArray ReadyWithSave =
    R"({"status":"ready","device":"T","fw":1042,"proto":23,"maxline":300,"cmds":["ping","select","spoolsave"]})"_ba;

} // namespace

void TestSpoolman::tabSendButton()
{
    SpoolmanTab tab(m_reader);
    auto *send = tab.findChild<QPushButton *>(u"spoolmanSend"_s);
    auto *url = tab.findChild<QLineEdit *>(u"spoolmanUrl"_s);
    url->setText(Lan);
    QVERIFY(!send->isEnabled()); // no reader
    QCOMPARE(send->toolTip(), ReaderConnection::notConnectedMessage());
    attachReader(ReadyWithSelect);
    QVERIFY(!send->isEnabled());
    QCOMPARE(send->toolTip(), SpoolmanTransfer::notSupportedMessage());
    m_reader->close();
    attachReader(ReadyWithSave);
    QTRY_VERIFY(send->isEnabled());
    QVERIFY(send->toolTip().isEmpty());
    url->setText(u" "_s);
    QVERIFY(!send->isEnabled());
    QCOMPARE(send->toolTip(), u"Enter the address of the Spoolman server."_s);
    url->setText(Lan);
    QVERIFY(send->isEnabled());
    const int token = m_reader->processes()->begin(u"Other"_s);
    QVERIFY(!send->isEnabled());
    QCOMPARE(send->toolTip(), m_reader->busyMessage());
    m_reader->processes()->end(token);
    QVERIFY(send->isEnabled());
    QVERIFY(send->toolTip().isEmpty());
    m_reader->close();
    QVERIFY(!send->isEnabled());
    QCOMPARE(send->toolTip(), ReaderConnection::notConnectedMessage());
}

void TestSpoolman::tabSend()
{
    attachReader(ReadyWithSave);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage);
    auto *send = tab.findChild<QPushButton *>(u"spoolmanSend"_s);
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(Lan);
    const auto line = [this] {
        QByteArray written;
        if (!QTest::qWaitFor([&] { return !(written += m_device->takeWritten()).isEmpty(); }))
            return QJsonObject();
        QJsonObject o = QJsonDocument::fromJson(written).object();
        o.remove(u"id"_s);
        return o;
    };
    // Without a login: no word about a password
    {
        DialogGuard guard(QMessageBox::No);
        send->click();
        QTRY_COMPARE(guard.count, 1);
        QTRY_VERIFY(send->isEnabled());
        QVERIFY(m_device->takeWritten().isEmpty());
        QCOMPARE(log.size(), 0);
        QVERIFY2(guard.text.contains(Lan) && guard.text.endsWith(u"No login is sent."_s), qPrintable(guard.text));
        QVERIFY(!guard.text.contains(SpoolmanTransfer::warningText()));
    }
    tab.findChild<QLineEdit *>(u"spoolmanUser"_s)->setText(u"alice"_s);
    tab.findChild<QLineEdit *>(u"spoolmanPassword"_s)->setText(u"correct horse"_s);
    QString question;
    QTimer timer;
    connect(&timer, &QTimer::timeout, this, [&] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        timer.stop();
        question = box->text();
        box->button(QMessageBox::Yes)->click();
    });
    timer.start(20);
    send->click();
    QCOMPARE(line(), (QJsonObject{{u"cmd"_s, u"spoolsave"_s}, {u"url"_s, QString(Lan)}, {u"user"_s, u"alice"_s},
                                  {u"password"_s, u"correct horse"_s}, {u"timeout"_s, 60000}}));
    QVERIFY2(question.contains(Lan) && question.contains(SpoolmanTransfer::warningText()), qPrintable(question));
    QVERIFY(!question.contains(u"No login is sent."_s));
    QVERIFY(logContains(log, u"Confirm it on the screen of the device"_s));
    QVERIFY(!send->isEnabled());
    QVERIFY(m_reader->isTaskRunning());
    m_device->feedReply(R"({"status":"ok","cmd":"spoolsave"})");
    QVERIFY(logContains(log, SpoolmanTransfer::savedText()));
    QVERIFY(!m_reader->isTaskRunning());
    QVERIFY(send->isEnabled());
    QVERIFY(!logContains(log, u"correct horse"_s));
}

void TestSpoolman::tabSendFails()
{
    attachReader(ReadyWithSave);
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), readerLog(m_reader, &ReaderConnection::logMessage);
    auto *send = tab.findChild<QPushButton *>(u"spoolmanSend"_s);
    auto *url = tab.findChild<QLineEdit *>(u"spoolmanUrl"_s);
    // QTRY_VERIFY would take the line twice
    const auto sent = [this] { return QTest::qWaitFor([this] { return m_device->takeWritten().contains("spoolsave"); }); };
    DialogGuard guard(QMessageBox::Yes);
    // Refused before the question
    url->setText(u"http://localhost:7912"_s);
    send->click();
    QVERIFY(logContains(log, u"localhost only works on the computer itself."_s));
    url->setText(QString(Lan) + u'/' + QString(170, u'a')); // over 300 with the login
    tab.findChild<QLineEdit *>(u"spoolmanUser"_s)->setText(u"alice"_s);
    tab.findChild<QLineEdit *>(u"spoolmanPassword"_s)->setText(QString(60, u'p'));
    send->click();
    QVERIFY(logContains(log, u"user name or password is too long for the device"_s));
    QVERIFY(send->isEnabled());
    QCOMPARE(guard.count, 0);
    QVERIFY(m_device->takeWritten().isEmpty());
    // Refused by the device: told once
    url->setText(Lan);
    for (const auto &[code, text] : {std::pair{"not_accepted", u"Not confirmed on the screen of the device; nothing was saved."_s},
                                     {"no_storage", u"The device could not save it: x"_s},
                                     {"busy", u"The reader is in use on its own screen or by another program."_s}}) {
        send->click();
        QVERIFY(sent());
        m_device->feedReply(R"({"status":"error","cmd":"spoolsave","message":"x","code":")" + QByteArray(code) + "\"}");
        QVERIFY2(logContains(log, text), code);
        QCOMPARE(readerLog.size(), 0);
        QVERIFY(!logContains(log, SpoolmanTransfer::savedText()));
        QVERIFY(send->isEnabled());
    }
    // Disconnected while the device asks
    send->click();
    QVERIFY(sent());
    QVERIFY(!logContains(log, ReaderConnection::lostText()));
    m_reader->close();
    QTRY_VERIFY(!m_reader->isTaskRunning());
    QCOMPARE(readerLog.size(), 0);
    QVERIFY(!logContains(log, ReaderConnection::lostText())); // the main window tells it
    QVERIFY(!send->isEnabled());
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->isEnabled());
}

// The connection tells it, the tab not again
void TestSpoolman::tabSendUnplugged()
{
#ifdef Q_OS_LINUX
    FakeSerial serial;
    QVERIFY(m_reader->open(serial.name()));
    QVERIFY(serial.feed(ReadyWithSave + '\n'));
    QTRY_VERIFY(m_reader->readerInfo().isValid() && !m_reader->isBusy());
    serial.takeWritten();
    SpoolmanTab tab(m_reader);
    QSignalSpy log(&tab, &SpoolmanTab::logMessage), readerLog(m_reader, &ReaderConnection::logMessage);
    tab.findChild<QLineEdit *>(u"spoolmanUrl"_s)->setText(Lan);
    DialogGuard guard(QMessageBox::Yes);
    tab.findChild<QPushButton *>(u"spoolmanSend"_s)->click();
    QByteArray sent;
    QVERIFY(QTest::qWaitFor([&] { return (sent += serial.takeWritten()).contains("spoolsave"); }));
    serial.unplug();
    QTRY_VERIFY(tab.findChild<QPushButton *>(u"spoolmanRefresh"_s)->isEnabled());
    QVERIFY(!m_reader->isOpen() && !m_reader->isTaskRunning());
    QCOMPARE(readerLog.size(), 1);
    QVERIFY(readerLog.first().first().toString().startsWith(u"Reader disconnected: "_s));
    QVERIFY(!logContains(log, ReaderConnection::lostText()));
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

void TestSpoolman::sendLosesReader_data()
{
    QTest::addColumn<bool>("unplugged"); // false: disconnected by the user
    QTest::addColumn<bool>("asking");    // false: the keychain is read
    QTest::newRow("disconnected, keychain") << false << false;
    QTest::newRow("disconnected, question") << false << true;
#ifdef Q_OS_LINUX
    QTest::newRow("unplugged, keychain") << true << false;
    QTest::newRow("unplugged, question") << true << true;
#endif
}

// Before the line is sent
void TestSpoolman::sendLosesReader()
{
    QFETCH(bool, unplugged);
    QFETCH(bool, asking);
    struct Waiting : Asker
    {
        std::function<void(bool)> answer;
        void ask(const Question &, std::function<void(bool)> done) override { answer = std::move(done); }
    } asker;
#ifdef Q_OS_LINUX
    FakeSerial serial;
    if (unplugged) {
        QVERIFY(m_reader->open(serial.name()));
        QVERIFY(serial.feed(ReadyWithSave + '\n'));
        QTRY_VERIFY(m_reader->readerInfo().isValid() && !m_reader->isBusy());
    }
#endif
    if (!unplugged)
        attachReader(ReadyWithSave);
    QSignalSpy readerLog(m_reader, &ReaderConnection::logMessage);
    SpoolmanLink link(&asker);
    link.setServer(Lan);
    std::function<void()> keychain;
    link.setCredentials([&keychain](std::function<void()> next) { keychain = std::move(next); });
    SpoolmanTransfer transfer(m_reader, &link, &asker);
    QList<SpoolmanTransfer::Result> results;
    transfer.start([&results](const SpoolmanTransfer::Result &r) { results << r; });
    QVERIFY(bool(keychain));
    if (asking) {
        keychain();
        QTRY_VERIFY(bool(asker.answer));
    }
#ifdef Q_OS_LINUX
    if (unplugged)
        serial.unplug();
#endif
    if (!unplugged)
        m_reader->close();
    QTRY_VERIFY(!m_reader->isOpen());
    if (asking)
        asker.answer(true);
    else
        keychain();
    QCOMPARE(results.size(), 1);
    QCOMPARE(results.first().code, u"no_answer"_s);
    QCOMPARE(results.first().message, ReaderConnection::lostText());
    // Told by the connection or the main window
    QVERIFY(results.first().logged);
    QCOMPARE(readerLog.size(), unplugged ? 1 : 0);
    QCoreApplication::processEvents();
    QCOMPARE(bool(asker.answer), asking); // no question without a reader
}

// The login on the device must stay
void TestSpoolman::sendUnreadablePassword()
{
    struct Locked : MemorySecretBackend
    {
        bool locked = true;
        void read(const QString &key, Done done) override
        {
            if (locked)
                done(false, {}, u"locked"_s);
            else
                MemorySecretBackend::read(key, std::move(done));
        }
    } secrets;
    secrets.write(SpoolmanLink::passwordKey(), "saved", [](bool, const QByteArray &, const QString &) {});
    struct No : Asker
    {
        QStringList texts;
        void ask(const Question &question, std::function<void(bool)> answer) override
        {
            texts << question.text;
            answer(false);
        }
    } asker;
    QSettings().setValue(SpoolmanLink::passwordServerKey(), QString(Lan));
    attachReader(ReadyWithSave);
    SpoolmanLink link(&asker);
    link.setServer(Lan);
    link.setUser(u"alice"_s);
    link.setCredentials([&](std::function<void()> next) { link.login(&secrets, {}, {}, std::move(next)); });
    SpoolmanTransfer transfer(m_reader, &link, &asker);
    QList<SpoolmanTransfer::Result> results;
    const auto start = [&] { transfer.start([&](const SpoolmanTransfer::Result &r) { results << r; }); };
    start();
    QTRY_COMPARE(results.size(), 1);
    QCOMPARE(results.first().code, u"password"_s);
    QCOMPARE(results.first().message, u"Reading the saved Spoolman password failed: locked"_s);
    QVERIFY(!results.first().logged);
    QVERIFY(asker.texts.isEmpty());
    QVERIFY(m_device->takeWritten().isEmpty());
    // Unlocked: asks, with the password
    secrets.locked = false;
    start();
    QTRY_COMPARE(results.size(), 2);
    QCOMPARE(results.last().code, u"declined"_s);
    QVERIFY(results.last().withPassword);
    QCOMPARE(asker.texts.size(), 1);
    QVERIFY(asker.texts.first().contains(SpoolmanTransfer::warningText()));
    QVERIFY(m_device->takeWritten().isEmpty());
}

QTEST_MAIN(TestSpoolman)
#include "tst_spoolman.moc"

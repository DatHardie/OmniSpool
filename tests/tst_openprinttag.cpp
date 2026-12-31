// OpenPrintTag format: test vectors of prusa3d/OpenPrintTag
// (tests/encode_decode @979482192cd3, MIT, see openprinttag/LICENSE)
#include "core/openprinttag.h"
#include "core/openprinttagread.h"
#include "core/openprinttagwrite.h"
#include "core/passwordstore.h"
#include "core/readerconnection.h"
#include "core/secretbackend.h"
#include "core/taganalyzer.h"
#include "core/tagreport.h"
#include "core/tagreset.h"
#include "core/tagresetflow.h"
#include "barcheck.h"
#include "fakereaderv.h"
#include "loopbackdevice.h"
#include "qtcore.h"

#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

QJsonObject vector(const QString &name, QByteArray *bin)
{
    QFile json(QStringLiteral(OPT_VECTORS "/") + name + u".json"_s);
    QFile data(QStringLiteral(OPT_VECTORS "/") + name + u"_data.bin"_s);
    if (!json.open(QIODevice::ReadOnly) || !data.open(QIODevice::ReadOnly))
        return {};
    *bin = data.readAll();
    return QJsonDocument::fromJson(json.readAll()).object();
}

// URI record as ndeflib writes it
ndef::Record uriRecord(const QString &uri)
{
    for (const auto &[code, prefix] : {std::pair{2, u"https://www."_s}, std::pair{4, u"https://"_s}}) {
        if (uri.startsWith(prefix))
            return {0x01, "U", char(code) + uri.mid(prefix.size()).toUtf8()};
    }
    return {0x01, "U", '\0' + uri.toUtf8()};
}

QByteArray hex(const char *text)
{
    return QByteArray::fromHex(text);
}

QByteArray encoded(opt::Region region, const QJsonObject &fields, QStringList *errors = nullptr)
{
    QList<opt::Entry> entries;
    QStringList none;
    if (!opt::apply(opt::Spec::shipped(), region, fields, {}, &entries, errors ? errors : &none))
        return {};
    return opt::encodeSection(entries, true);
}

// Yes or no to every question
class TestAsker : public Asker
{
public:
    void ask(const Question &question, std::function<void(bool)> answer) override
    {
        asked << question.id;
        text = question.text;
        if (before)
            before();
        answer(yes);
    }
    bool yes = true;
    QStringList asked;
    QString text; // of the last one
    std::function<void()> before;
};

const QByteArray Pw = QByteArray::fromHex("11223344");
const QByteArray Pw2 = QByteArray::fromHex("55667788");
const QString Uid = u"E0040108662F6FBC"_s;

fake::Bytes bytesOf(const QByteArray &b)
{
    return fake::Bytes(b.begin(), b.end());
}

} // namespace

class TestOpenPrintTag : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    std::unique_ptr<ReaderConnection> m_conn;
    LoopbackDevice *m_device = nullptr;
    std::unique_ptr<FakeReaderV> m_reader;
    std::unique_ptr<PasswordStore> m_store;
    TestAsker m_asker;
    QList<int> m_bar; // of the last process, percent
    QString m_barName;
    // A wrong password: error 0Fh, or lost answer
    static void errorOrSilent()
    {
        QTest::addColumn<bool>("silent");
        QTest::newRow("error") << false;
        QTest::newRow("silent") << true;
    }
    // Replaces the reader's reply to matching commands
    std::function<std::optional<QJsonObject>(const QJsonObject &)> m_inject;

    void connectReader(std::vector<std::shared_ptr<fake::TagV>> tags)
    {
        m_reader = std::make_unique<FakeReaderV>(std::move(tags));
        m_conn = std::make_unique<ReaderConnection>();
        m_device = new LoopbackDevice(m_conn.get());
        m_conn->attachDevice(m_device);
        QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
        ready.insert(u"status"_s, u"ready"_s);
        m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
        answer();
        m_conn->setTagWait(100);
        m_store = std::make_unique<PasswordStore>(std::make_unique<MemorySecretBackend>());
        bool added = false;
        m_store->add({u"P1"_s, Pw, QByteArray(2, '\0')}, [&added](bool ok, const QString &) { added = ok; });
        QVERIFY(added);
        m_asker = TestAsker();
        m_inject = nullptr;
    }
    // Answers until nothing more is sent
    void answer()
    {
        QElapsedTimer guard;
        guard.start();
        while (guard.elapsed() < 10000) {
            const QByteArray line = m_device->takeWritten().trimmed();
            if (line.isEmpty()) {
                QCoreApplication::processEvents();
                if (m_conn->isBusy())
                    continue;
                return;
            }
            const QJsonObject cmd = QJsonDocument::fromJson(line).object();
            QJsonObject reply = cmd.value(u"cmd"_s) == u"subscribe"_s ? QJsonObject{{u"status"_s, u"ok"_s}}
                                                                    : m_reader->handle(cmd);
            if (m_inject) {
                if (const auto injected = m_inject(cmd))
                    reply = *injected;
            }
            reply.insert(u"id"_s, cmd.value(u"id"_s));
            m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
        }
        QFAIL("no end");
    }
    // Runs a write; false: failed, see result
    bool write(const opt::Request &request, OpenPrintTagWrite::Result *result,
               const QString &password = {})
    {
        OpenPrintTagWrite flow(m_conn.get(), m_store.get(), &m_asker);
        BarCheck bar(m_conn->processes());
        bool ok = false;
        connect(&flow, &OpenPrintTagWrite::finished, this, [&ok](bool o) { ok = o; });
        if (flow.start(request, password))
            answer();
        *result = flow.result();
        m_bar = bar.steps;
        m_barName = bar.last;
        return ok;
    }
    // Runs a reset; false: failed, see result
    bool reset(TagResetFlow::Result *result)
    {
        TagResetFlow flow(m_conn.get(), m_store.get(), &m_asker);
        BarCheck bar(m_conn->processes());
        bool ok = false;
        connect(&flow, &TagResetFlow::finished, this, [&ok](bool o) { ok = o; });
        QString error;
        if (flow.start({}, &error))
            answer();
        *result = flow.result();
        m_bar = bar.steps;
        m_barName = bar.last;
        return ok;
    }
    static bool isBlank(const fake::TagV &tag)
    {
        for (size_t i = 0; i < tag.blocks.size(); ++i) {
            const bool counter = tag.kind == fake::TagV::Kind::Slix2 && i == 79;
            if (!counter && tag.blocks[i] != fake::Bytes(size_t(tag.blockSize), 0))
                return false;
        }
        return tag.conditions == 0 && tag.afi == 0 && tag.dsfid == 0;
    }
    static bool hasFactoryPasswords(const fake::TagV &tag) { return tag.passwords == fake::slix2()->passwords; }
    OpenPrintTagRead::Result read()
    {
        OpenPrintTagRead flow(m_conn.get());
        if (flow.start())
            answer();
        return flow.result();
    }
    static opt::Request pla(const QString &brand = u"Acme"_s)
    {
        opt::Request r;
        r.main = {{u"material_class"_s, u"FFF"_s}, {u"material_type"_s, u"PLA"_s},
                  {u"brand_name"_s, brand}, {u"material_name"_s, u"PLA Red"_s},
                  {u"primary_color"_s, u"#ff0000"_s}};
        return r;
    }
    void addP2()
    {
        bool added = false;
        m_store->add({u"P2"_s, Pw2, QByteArray(2, '\0')}, [&added](bool ok, const QString &) { added = ok; });
        QVERIFY(added);
    }
    static void newSession(fake::TagV &tag)
    {
        tag.gone = false;
        tag.removeAt = -1;
        tag.powerOff();
        tag.powerOn();
    }
    static void checkProtected(const fake::TagV &tag, const QByteArray &pw)
    {
        QCOMPARE(tag.conditions, 0x02);
        QCOMPARE(tag.pointer, 69);
        for (uint8_t id : {0x01, 0x02, 0x04, 0x08})
            QCOMPARE(tag.passwords.at(id), bytesOf(pw));
    }
    static QByteArray memory(const fake::TagV &tag, int blocks)
    {
        QByteArray out;
        for (int i = 0; i < blocks; i++)
            out += QByteArray(reinterpret_cast<const char *>(tag.blocks[size_t(i)].data()), tag.blockSize);
        return out;
    }

private slots:
    void initTestCase();
    void writeEmptyThenRead();
    void updateOnlyChanged();
    void foreignContent();
    void unplugged();
    void damagedMain();
    void newSpool();
    void refusedWithoutWriting();
    void passwordProtection();
    void wrongPassword_data() { errorOrSilent(); }
    void wrongPassword();
    void unprotect();
    void lockForGood();
    void abortAndResume();
    void knownPasswords_data() { errorOrSilent(); }
    void knownPasswords();
    void pageProtectionLocked();
    void removeWhileWriting();
    void keepProtection();
    void lockExisting();
    void writeFailures();
    void auxBeforeMain();
    void abortEverywhere();
    void relayoutAbortEverywhere();
    void foreignAbortEverywhere();
    void passwordChangeAbortEverywhere();
    void lockAbortEverywhere();
    void oneDisturbedFrame_data();
    void oneDisturbedFrame();
    void unsetNotLocked_data();
    void unsetNotLocked();
    void writePasswordNotHeard();
    void liftedAtSetPassword_data();
    void liftedAtSetPassword();
    void answerLostAtSetPassword();
    void lostAgainAtLogin();
    void invalidKeptOnReadTagOnly();
    void readerWithoutNfcV();
    void unchangedOutOfRange();
    void resetTag_data();
    void resetTag();
    void resetRefused();
    void resetDisturbed_data();
    void resetDisturbed();
    void resetRestoresPasswords();
    void resetAfiOnly();
    void analysis();
    void specLoads();
    void vectors_data();
    void vectors();
    void numbers();
    void invalidValues_data();
    void invalidValues();
    void nullRemovesAndUnknownKept();
    void tolerantDecoding();
    void cborTags();
    void regionLimits();
    void relations();
    void layouts_data();
    void layouts();
    void parseErrors();
    void areaTooSmall();
    void uuidsWithoutData();
    void otherLayouts_data();
    void otherLayouts();
};

void TestOpenPrintTag::resetTag_data()
{
    QTest::addColumn<QString>("kind");
    for (const char *kind : {"blank", "data", "password", "foreign", "st"})
        QTest::newRow(kind) << QString::fromLatin1(kind);
}

void TestOpenPrintTag::resetTag()
{
    QFETCH(QString, kind);
    const bool password = kind == u"password"_s;
    auto tag = kind == u"st"_s ? fake::st25dv() : fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    addP2();
    OpenPrintTagWrite::Result w;
    opt::Request request = pla();
    request.protection = password ? TagProtection::Password : TagProtection::None;
    if (kind == u"foreign"_s) {
        for (size_t i = 0; i < tag->blocks.size(); ++i)
            tag->blocks[i] = {uint8_t(i), 0xFF, 0x03, 0xE1};
    } else if (kind != u"blank"_s) {
        QVERIFY2(write(request, &w, password ? u"P1"_s : QString()), qPrintable(w.message));
    }
    newSession(*tag);
    tag->afi = 0x11;
    tag->dsfid = 0x22;
    const fake::Bytes counter = {7, 0, 0, 0};
    tag->blocks[79] = counter;
    m_asker = TestAsker();

    TagResetFlow::Result r;
    QVERIFY2(reset(&r), qPrintable(r.message));
    QCOMPARE(m_asker.asked, QStringList{u"reset"_s});
    const QString erases = u"Erases all data on the tag."_s;
    QCOMPARE(r.plan.steps, password ? QStringList({erases, u"Removes the password."_s}) : QStringList(erases));
    QCOMPARE(m_asker.text, r.plan.steps.join(u'\n') + u"\n\nThe UID stays."_s);
    QCOMPARE(r.message, u"Tag reset."_s);
    // A blank tag: only AFI and DSFID
    QVERIFY2(m_bar.size() > (kind == u"blank"_s ? 1 : 10), qPrintable(QString::number(m_bar.size())));
    QVERIFY(m_bar.first() == 0);
    QVERIFY(isBlank(*tag));
    QVERIFY(hasFactoryPasswords(*tag));
    if (tag->kind == fake::TagV::Kind::Slix2)
        QCOMPARE(tag->blocks[79], counter);
    QVERIFY(m_store->passwordForUid(Uid).isEmpty());
    QVERIFY(!m_conn->processes()->isActive());
    // Nothing left to do
    newSession(*tag);
    const int writes = tag->writes, others = tag->others;
    QVERIFY2(reset(&r), qPrintable(r.message));
    QCOMPARE(tag->writes, writes);
    QCOMPARE(tag->others, others);
    // Usable as a new tag
    if (tag->kind == fake::TagV::Kind::Slix2) {
        request.protection = TagProtection::Password;
        QVERIFY2(write(request, &w, u"P2"_s), qPrintable(w.message));
        QVERIFY(w.initialized);
        checkProtected(*tag, Pw2);
    }
}

void TestOpenPrintTag::resetRefused()
{
    auto tag = fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    addP2();
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result w;
    QVERIFY(write(request, &w, u"P1"_s));
    const fake::TagV before = *tag;
    TagResetFlow::Result r;
    const auto refused = [&](const QString &code, const QString &message, bool asked) {
        newSession(*tag);
        m_asker.asked.clear();
        QVERIFY(!reset(&r));
        QCOMPARE(r.code, code);
        QCOMPARE(r.message, message);
        QCOMPARE(m_asker.asked.size(), asked ? 1 : 0);
        QCOMPARE(tag->blocks, before.blocks);
        QVERIFY(tag->passwords == before.passwords);
        QCOMPARE(tag->conditions, before.conditions);
        QCOMPARE(tag->writes, before.writes);
        QVERIFY(!m_conn->processes()->isActive());
    };
    m_asker.yes = false;
    refused(u"declined"_s, u"Reset cancelled; the tag was not changed."_s, true);
    QCOMPARE(m_store->passwordForUid(Uid), u"P1"_s);
    m_asker.yes = true;
    m_store->clearUid(Uid);
    refused(u"not_possible"_s,
            u"Reset not possible: A password protects the tag, and OmniSpool does not know it."_s, false);
    m_store->setPasswordForUid(Uid, u"P2"_s);
    refused(u"password_needed"_s, u"Reset not possible: The password does not fit this tag."_s, true);
    QCOMPARE(m_store->passwordForUid(Uid), u"P2"_s);
    // Analysis and reset say the same
    TagAnalyzer analyzer(m_conn.get(), m_store.get());
    QString error;
    for (const bool saved : {true, false}) {
        if (!saved)
            m_store->clearUid(Uid);
        QVERIFY(analyzer.start(&error));
        answer();
        QCOMPARE(analyzer.passwordSaved(), saved);
        QCOMPARE(tagreset::plan(analyzer.report(), analyzer.passwordSaved()).possible(), saved);
    }
    m_store->setPasswordForUid(Uid, u"P1"_s);
    tag->pageLocked = true;
    refused(u"not_possible"_s, u"Reset not possible: The password of this tag can never be removed."_s, false);
    tag->pageLocked = false;
    tag->locked = {5};
    refused(u"not_possible"_s, u"Reset not possible: The tag is locked for good."_s, false);
    tag->locked.clear();
    newSession(*tag);
    QVERIFY2(reset(&r), qPrintable(r.message));
    QVERIFY(isBlank(*tag));
}

// Disturbs every request once
void TestOpenPrintTag::resetDisturbed_data()
{
    QTest::addColumn<int>("how");
    QTest::newRow("lifted before") << 0;
    QTest::newRow("lifted after") << 1;
    QTest::newRow("not heard") << 2;
    QTest::newRow("garbled") << 3;
}

void TestOpenPrintTag::resetDisturbed()
{
    QFETCH(int, how);
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result w;
    TagResetFlow::Result r;
    const auto prepare = [&] {
        auto tag = fake::slix2();
        connectReader({tag});
        m_store->clearUid(Uid);
        addP2();
        if (!write(request, &w, u"P1"_s))
            tag.reset();
        else
            tag->afi = tag->dsfid = 0x07;
        return tag;
    };
    auto probe = prepare();
    QVERIFY(probe);
    const int first = probe->requests;
    QVERIFY(reset(&r));
    QVERIFY(isBlank(*probe) && hasFactoryPasswords(*probe));
    const int count = probe->requests - first;
    QVERIFY2(count > 40, qPrintable(QString::number(count)));
    for (int k = 0; k < count; ++k) {
        const QString at = u"request %1 of %2: "_s.arg(k).arg(count);
        auto tag = prepare();
        QVERIFY(tag);
        (how < 2 ? tag->removeAt : how == 2 ? tag->dropAt : tag->garbleAt) = first + k;
        tag->removeAfterAction = how == 1;
        const bool ok = reset(&r);
        if (ok) {
            QVERIFY2(isBlank(*tag), qPrintable(at));
            // Privacy and destroy may stay, but known
            QVERIFY2(hasFactoryPasswords(*tag) || !m_store->pendingPasswordsForUid(Uid).isEmpty(),
                     qPrintable(at + r.message));
        } else {
            QVERIFY2(how < 2, qPrintable(at + r.code + u' ' + r.message));
            QVERIFY2(!r.message.contains(u"  "_s), qPrintable(at + r.message));
        }
        newSession(*tag);
        QVERIFY2(reset(&r), qPrintable(at + r.code + u' ' + r.message));
        QVERIFY2(isBlank(*tag) && hasFactoryPasswords(*tag), qPrintable(at));
        QVERIFY2(m_store->pendingPasswordsForUid(Uid).isEmpty(), qPrintable(at));
        QVERIFY2(write(request, &w, u"P2"_s), qPrintable(at + w.code + u' ' + w.message));
        checkProtected(*tag, Pw2);
    }
}

// Passwords left by a stopped write
void TestOpenPrintTag::resetRestoresPasswords()
{
    const auto prepare = [this](const QByteArray &pw) {
        auto tag = fake::slix2();
        tag->blocks[3] = {1, 2, 3, 4};
        for (uint8_t id : {0x01, 0x02, 0x04, 0x08})
            tag->passwords[id] = bytesOf(pw);
        connectReader({tag});
        m_store->clearUid(Uid);
        addP2();
        return tag;
    };
    TagResetFlow::Result r;
    // Nothing known: the tag is not asked
    auto tag = prepare(Pw);
    QVERIFY2(reset(&r), qPrintable(r.message));
    QVERIFY(isBlank(*tag));
    QCOMPARE(tag->others, 0);
    // Linked or pending
    for (const bool pending : {false, true}) {
        tag = prepare(Pw);
        if (pending)
            m_store->addPendingPasswordForUid(Uid, u"P1"_s);
        else
            m_store->setPasswordForUid(Uid, u"P1"_s);
        QVERIFY2(reset(&r), qPrintable(r.message));
        QCOMPARE(r.plan.steps, QStringList{u"Erases all data on the tag."_s});
        QVERIFY(isBlank(*tag) && hasFactoryPasswords(*tag));
        QVERIFY(m_store->passwordForUid(Uid).isEmpty() && m_store->pendingPasswordsForUid(Uid).isEmpty());
    }
    // None fits: the data goes all the same
    tag = prepare(Pw);
    m_store->setPasswordForUid(Uid, u"P2"_s);
    QVERIFY2(reset(&r), qPrintable(r.message));
    QVERIFY(isBlank(*tag));
    QCOMPARE(tag->passwords.at(0x02), bytesOf(Pw));
    QCOMPARE(m_store->pendingPasswordsForUid(Uid), QStringList{u"P2"_s});
}

// Only AFI is left to do
void TestOpenPrintTag::resetAfiOnly()
{
    TagResetFlow::Result r;
    for (const int request : {-1, 0}) {
        auto tag = fake::slix2();
        tag->afi = 0x07;
        connectReader({tag});
        m_store->clearUid(Uid);
        // Lifted while the question is open
        m_asker.before = [&] { tag->removeAt = request < 0 ? -1 : tag->requests; };
        QCOMPARE(reset(&r), request < 0);
        QCOMPARE(int(tag->afi), request < 0 ? 0 : 0x07);
        QCOMPARE(r.code, request < 0 ? QString() : u"no_tag"_s); // nothing written
    }
}

void TestOpenPrintTag::specLoads()
{
    const opt::Spec &spec = opt::Spec::shipped();
    QVERIFY(spec.isValid());
    QCOMPARE(spec.fields(opt::Region::Meta).size(), 4);
    QCOMPARE(spec.fields(opt::Region::Main).size(), 58);
    QCOMPARE(spec.fields(opt::Region::Aux).size(), 8);
    QVERIFY(spec.field(opt::Region::Main, u"material_class"_s));
    QCOMPARE(opt::missingRecommended(spec, {}).size(), 18);
    QCOMPARE(spec.items(u"material_type"_s).size(), 43);
    QCOMPARE(spec.core().item("material_type", 0)->name, std::string("PLA"));
    QCOMPARE(spec.core().field(opt::Region::Main, 30)->name, std::string("filament_diameter"));
    QCOMPARE(*spec.core().field(opt::Region::Main, 30)->min, 0.1);
    QVERIFY(!spec.core().field(opt::Region::Main, 12)); // deprecated
    opt::Spec bad;
    QString error;
    QVERIFY(!bad.load("{}", &error));
    QVERIFY(!bad.load(R"({"regions":{"main":[{"key":1,"name":"x","type":"blob"}]}})", &error));
    QVERIFY(!bad.isValid());
    const QByteArray field = R"({"enums":{"e":[%1]},"regions":{"main":[{"key":1,"name":"x",%2}]}})";
    const auto table = [&field](const char *item, const char *type) {
        return QByteArray(field).replace("%1", item).replace("%2", type);
    };
    const char *item = R"({"key":0,"name":"A"})";
    QVERIFY(bad.load(table(item, R"("type":"enum","enum":"e")"), &error));
    QVERIFY(!bad.load(table(R"({"name":"A"})", R"("type":"enum","enum":"e")"), &error));
    QCOMPARE(error, u"enum e"_s);
    QVERIFY(!bad.load(table(R"({"key":0})", R"("type":"int")"), &error));
    QVERIFY(!bad.load(table(item, R"("type":"enum","enum":"f")"), &error)); // unknown list
    QCOMPARE(error, u"main field x"_s);
    QVERIFY(!bad.load(table(item, R"("type":"int","enum":"e")"), &error));
    QVERIFY(!bad.isValid());
}

void TestOpenPrintTag::vectors_data()
{
    QTest::addColumn<QString>("name");
    for (const char *n : {"01", "02", "03", "04", "05"})
        QTest::newRow(n) << QString::fromLatin1(n);
}

// Encode like nfc_initialize + rec_update, decode like rec_info
void TestOpenPrintTag::vectors()
{
    QFETCH(QString, name);
    QByteArray bin;
    const QJsonObject v = vector(name, &bin);
    QVERIFY(!v.isEmpty());
    QCOMPARE(bin.size(), 312);
    const opt::Spec &spec = opt::Spec::shipped();

    opt::Layout layout;
    layout.capacity = 312;
    if (v.value(u"uri"_s).isString())
        layout.preceding << uriRecord(v.value(u"uri"_s).toString());
    QString error;
    QByteArray image = opt::initialize(layout, &error);
    QVERIFY2(!image.isEmpty(), qPrintable(error));
    opt::Record record = opt::parseTag(image);
    QVERIFY2(record.found, qPrintable(record.error));
    const QJsonObject input = v.value(u"input"_s).toObject();
    for (opt::Region region : {opt::Region::Main, opt::Region::Aux}) {
        const QString key = opt::regionName(region);
        const QJsonObject fields = input.value(u"data"_s).toObject().value(key).toObject();
        const QJsonObject unknown = input.value(u"unknown_fields"_s).toObject().value(key).toObject();
        if (fields.isEmpty() && unknown.isEmpty())
            continue;
        QList<opt::Entry> entries = record.area(region).section.entries;
        QStringList errors;
        QVERIFY2(opt::apply(spec, region, fields, unknown, &entries, &errors),
                 qPrintable(errors.join(u' ')));
        QVERIFY2(opt::writeArea(&image, record, region, opt::encodeSection(entries, true), &error),
                 qPrintable(error));
    }
    QCOMPARE(image.toHex(), bin.toHex());

    const QJsonObject expected = v.value(u"expected"_s).toObject();
    record = opt::parseTag(bin);
    QVERIFY(record.found);
    QJsonObject data, unknownAll;
    for (opt::Region region : {opt::Region::Meta, opt::Region::Main, opt::Region::Aux}) {
        const opt::Area &a = record.area(region);
        QVERIFY(a.present);
        QVERIFY(!a.section.corrupt);
        QJsonObject unknown;
        data.insert(opt::regionName(region), opt::toJson(spec, region, a.section, &unknown));
        if (!unknown.isEmpty())
            unknownAll.insert(opt::regionName(region), unknown);
        const QJsonObject r = expected.value(u"regions"_s).toObject().value(opt::regionName(region)).toObject();
        QCOMPARE(a.offset, r.value(u"payload_offset"_s).toInt());
        QCOMPARE(record.payloadStart + a.offset, r.value(u"absolute_offset"_s).toInt());
        QCOMPARE(a.size, r.value(u"size"_s).toInt());
        QCOMPARE(a.section.used, r.value(u"used_size"_s).toInt());
    }
    QCOMPARE(data, expected.value(u"data"_s).toObject());
    QCOMPARE(unknownAll, expected.value(u"unknown_fields"_s).toObject());
    QCOMPARE(record.uri, expected.value(u"uri"_s).toString());
    QCOMPARE(record.capacity, 312);
    if (expected.value(u"uuids"_s).isObject())
        QCOMPARE(opt::uuids(data.value(u"main"_s).toObject(), v.value(u"tag_uid"_s).toString()),
                 expected.value(u"uuids"_s).toObject());
}

// utils/fields.py CompactFloat
void TestOpenPrintTag::numbers()
{
    const auto density = [](double d) {
        return encoded(opt::Region::Main, {{u"density"_s, d}});
    };
    QCOMPARE(density(1.24), hex("bf181df93cf6ff"));     // half
    QCOMPARE(density(0.2), hex("bf181df93266ff"));      // half
    QCOMPARE(density(5.1), hex("bf181dfa40a33333ff"));  // single
    QCOMPARE(density(1000), hex("bf181d1903e8ff"));     // integer
    QCOMPARE(density(-3), hex("bf181d22ff"));
    QCOMPARE(density(123456.789), hex("bf181dfa47f12065ff"));  // single
    QCOMPARE(density(10000000.123), hex("bf181dfb416312d003ef9db2ff")); // double
    // Numbers as text and integers for integer fields
    QCOMPARE(encoded(opt::Region::Main, {{u"gtin"_s, u" 8594173675001"_s}}), hex("bf041b000007d0fcab45f9ff"));
}

void TestOpenPrintTag::invalidValues_data()
{
    QTest::addColumn<QString>("field");
    QTest::addColumn<QJsonValue>("value");
    QTest::addColumn<bool>("valid");
    const auto row = [](const char *tag, const QString &f, const QJsonValue &v, bool ok) {
        QTest::newRow(tag) << f << v << ok;
    };
    row("brand 31 bytes", u"brand_name"_s, QString(31, u'x'), true);
    row("brand 32 bytes", u"brand_name"_s, QString(32, u'x'), false);
    row("brand UTF-8 bytes", u"brand_name"_s, QString(16, u'ä'), false); // 32 bytes
    row("brand number", u"brand_name"_s, 5, false);
    row("color #rrggbb", u"primary_color"_s, u"#AABBCC"_s, true);
    row("color rrggbbaa", u"primary_color"_s, u"aabbcc80"_s, true);
    row("color short", u"primary_color"_s, u"#abc"_s, false);
    row("color not hex", u"primary_color"_s, u"zzzzzz"_s, false);
    row("color one letter", u"primary_color"_s, u"#ff88o0"_s, false);
    row("color last letter", u"primary_color"_s, u"aabbccdz"_s, false);
    row("color number", u"primary_color"_s, 123456, false);
    row("type name", u"material_type"_s, u"PETG"_s, true);
    row("type any case", u"material_type"_s, u"petg"_s, true);
    row("type unknown number", u"material_type"_s, 9429, true);
    row("type unknown name", u"material_type"_s, u"Wood"_s, false);
    row("type above 65535", u"material_type"_s, 70000, false);
    row("type negative", u"material_type"_s, -1, false);
    row("tags 16", u"tags"_s, QJsonArray::fromVariantList(QVariantList(16, 0)), true);
    row("tags 17", u"tags"_s, QJsonArray::fromVariantList(QVariantList(17, 0)), false);
    row("tags not list", u"tags"_s, u"glitter"_s, false);
    row("tags unknown name", u"tags"_s, QJsonArray{u"sparkly"_s}, false);
    row("diameter 0.1", u"filament_diameter"_s, 0.1, true);
    row("diameter 0.05", u"filament_diameter"_s, 0.05, false);
    row("diameter 1750 (um)", u"filament_diameter"_s, 1750, false);
    row("nozzle 0.01", u"min_nozzle_diameter"_s, 0.01, true);
    row("nozzle 400 (um)", u"min_nozzle_diameter"_s, 400, false);
    row("temperature 1.5", u"min_print_temperature"_s, 1.5, false);
    row("temperature text", u"min_print_temperature"_s, u"hot"_s, false);
    row("density NaN text", u"density"_s, u"nan"_s, false);
    row("lab", u"primary_color_lab"_s, QJsonArray{50, 11.3, -129.3}, true);
    row("lab L 101", u"primary_color_lab"_s, QJsonArray{101, 0, 0}, false);
    row("lab b 151", u"primary_color_lab"_s, QJsonArray{50, 0, 151}, false);
    row("lab two", u"primary_color_lab"_s, QJsonArray{50, 0}, false);
    row("uuid", u"instance_uuid"_s, u"473bb8cd-e129-45b8-9fcf-da1c3add9c47"_s, true);
    row("uuid invalid", u"instance_uuid"_s, u"473bb8cd"_s, false);
    row("timestamp", u"manufactured_date"_s, 1758709719, true);
    row("timestamp fraction", u"manufactured_date"_s, 1758709719.5, false);
    row("unknown field", u"colour"_s, u"red"_s, false);
}

void TestOpenPrintTag::invalidValues()
{
    QFETCH(QString, field);
    QFETCH(QJsonValue, value);
    QFETCH(bool, valid);
    QStringList errors;
    const QByteArray out = encoded(opt::Region::Main, {{field, value}}, &errors);
    QCOMPARE(!out.isEmpty(), valid);
    QCOMPARE(errors.isEmpty(), valid);
    if (!valid)
        QVERIFY(errors.first().contains(field));
}

void TestOpenPrintTag::nullRemovesAndUnknownKept()
{
    const opt::Spec &spec = opt::Spec::shipped();
    const opt::Section before = opt::decodeSection(hex("bf0800181b051904576474657374ff0000"));
    QVERIFY(!before.corrupt);
    QCOMPARE(before.used, 15);
    QList<opt::Entry> entries = before.entries;
    QStringList errors;
    QVERIFY(opt::apply(spec, opt::Region::Main, {{u"transmission_distance"_s, QJsonValue::Null},
                                                {u"brand_name"_s, u"Acme"_s}},
                       {}, &entries, &errors));
    // 0x0457 stays as found, sorted canonically
    QCOMPARE(opt::encodeSection(entries, true), hex("bf08000b6441636d651904576474657374ff"));
    QJsonObject unknown;
    QCOMPARE(opt::toJson(spec, opt::Region::Main, opt::decodeSection(opt::encodeSection(entries, true)),
                         &unknown),
             (QJsonObject{{u"material_class"_s, u"FFF"_s}, {u"brand_name"_s, u"Acme"_s}}));
    QCOMPARE(unknown, (QJsonObject{{u"190457"_s, u"6474657374"_s}}));
    // Unknown entries by hex, null removes them
    QVERIFY(opt::apply(spec, opt::Region::Main, {}, {{u"190457"_s, QJsonValue::Null}}, &entries, &errors));
    QCOMPARE(entries.size(), 2);
    for (const auto &[key, value] : {std::pair{u"19ff"_s, u"00"_s}, std::pair{u"0x"_s, u"00"_s},
                                     std::pair{u"1904570"_s, u"00"_s}, std::pair{u"1a"_s, u"00"_s},
                                     std::pair{u"190457"_s, u"6474"_s}, std::pair{u"190457"_s, u"0000"_s}}) {
        QStringList bad;
        QVERIFY2(!opt::apply(spec, opt::Region::Main, {}, {{key, value}}, &entries, &bad),
                 qPrintable(key + u'=' + value));
        QCOMPARE(bad.size(), 1);
    }
    // Known key, invalid value: stays unknown
    unknown = {};
    QCOMPARE(opt::toJson(spec, opt::Region::Main, opt::decodeSection(hex("a10b05")), &unknown), QJsonObject());
    QCOMPARE(unknown, (QJsonObject{{u"0b"_s, u"05"_s}}));
}

// Unsorted, definite, double, padding: 3.1 of the format
void TestOpenPrintTag::tolerantDecoding()
{
    const opt::Spec &spec = opt::Spec::shipped();
    QJsonObject unknown;
    const opt::Section s = opt::decodeSection(hex("a3181dfb3ff3d70a3d70a3d70b6141080100ffffff"));
    QVERIFY(!s.corrupt);
    QCOMPARE(s.used, 17);
    QCOMPARE(opt::toJson(spec, opt::Region::Main, s, &unknown),
             (QJsonObject{{u"density"_s, 1.24}, {u"brand_name"_s, u"A"_s}, {u"material_class"_s, u"SLA"_s}}));
    for (const char *bad : {"", "00", "a2080001", "bf0800", "a1", "8100", "ff"})
        QVERIFY2(opt::decodeSection(hex(bad)).corrupt, bad);
    QVERIFY(!opt::decodeSection(hex("a0")).corrupt);
    QVERIFY(!opt::decodeSection(hex("bfff")).corrupt);
}

// Tags belong to their item: RFC 8949 3.4
void TestOpenPrintTag::cborTags()
{
    const opt::Spec &spec = opt::Spec::shipped();
    const opt::Section s = opt::decodeSection(hex("d9d9f7a20bd82061780ac1626142"));
    QVERIFY(!s.corrupt);
    QCOMPARE(s.entries.size(), 2);
    QCOMPARE(s.entries.at(0).key, hex("0b"));
    QCOMPARE(s.entries.at(0).value, hex("d8206178"));
    QCOMPARE(s.entries.at(1).value, hex("c1626142"));
    QJsonObject unknown;
    QCOMPARE(opt::toJson(spec, opt::Region::Main, s, &unknown), QJsonObject());
    QCOMPARE(unknown, (QJsonObject{{u"0b"_s, u"d8206178"_s}, {u"0a"_s, u"c1626142"_s}}));
    // Written back unchanged; a field replaces them
    QList<opt::Entry> entries = s.entries;
    QStringList errors;
    QVERIFY(opt::apply(spec, opt::Region::Main, {}, unknown, &entries, &errors));
    QCOMPARE(opt::encodeSection(entries, false), hex("a20ac16261420bd8206178"));
    QVERIFY(opt::apply(spec, opt::Region::Main, {{u"brand_name"_s, u"A"_s}}, {}, &entries, &errors));
    QCOMPARE(opt::encodeSection(entries, false), hex("a20ac16261420b6141"));
    // Longer key encoding: still the same field
    entries = opt::decodeSection(hex("a1180b6141")).entries;
    QVERIFY(opt::apply(spec, opt::Region::Main, {{u"brand_name"_s, QJsonValue::Null}}, {}, &entries, &errors));
    QVERIFY(entries.isEmpty());
    QVERIFY(errors.isEmpty());
    for (const char *bad : {"d9d9f7", "a1d8", "a10bd820"})
        QVERIFY2(opt::decodeSection(hex(bad)).corrupt, bad);
    // Ties to even, as Python round()
    QCOMPARE(opt::toJson(spec, opt::Region::Aux, opt::decodeSection(hex("a100f92c00")), &unknown),
             (QJsonObject{{u"consumed_weight"_s, 0.062}}));
    QCOMPARE(opt::toJson(spec, opt::Region::Aux, opt::decodeSection(hex("a100f94a48")), &unknown),
             (QJsonObject{{u"consumed_weight"_s, 12.562}}));
    // float64 like Python round(x, 3)
    for (const auto &[raw, want] : {std::pair{"a100fb3fbf9db22d0e5604", 0.123},
                                    std::pair{"a100fb408310a4dd2f1aa0", 610.081},
                                    std::pair{"a100fb40bca27a3d70a3d7", 7330.477}})
        QCOMPARE(opt::toJson(spec, opt::Region::Aux, opt::decodeSection(hex(raw)), &unknown)
                     .value(u"consumed_weight"_s).toDouble(), want);
    // unknown_fields by key number, in place
    entries = opt::decodeSection(hex("a1180b6141")).entries;
    QVERIFY(opt::apply(spec, opt::Region::Main, {}, {{u"0b"_s, u"6142"_s}}, &entries, &errors));
    QCOMPARE(opt::encodeSection(entries, false), hex("a10b6142"));
    entries = opt::decodeSection(hex("a20b61410b6142")).entries;
    QVERIFY(opt::apply(spec, opt::Region::Main, {}, {{u"0b"_s, u"6143"_s}}, &entries, &errors));
    QCOMPARE(opt::encodeSection(entries, false), hex("a10b6143"));
    entries = opt::decodeSection(hex("a300f94a480164686f6d650463616263")).entries;
    QVERIFY(opt::apply(spec, opt::Region::Aux, {{u"consumed_weight"_s, 12.5625}}, {}, &entries, &errors));
    QCOMPARE(entries.first().key, hex("00")); // position kept
    // Enum items above 65535 stay raw
    unknown = {};
    QCOMPARE(opt::toJson(spec, opt::Region::Main, opt::decodeSection(hex("a1091b0000000100000000")), &unknown),
             QJsonObject());
    QCOMPARE(unknown, (QJsonObject{{u"09"_s, u"1b0000000100000000"_s}}));
}

// Offsets, sizes and section limits
void TestOpenPrintTag::regionLimits()
{
    QString error;
    const QByteArray good = opt::initialize(opt::Layout{312, 4, 32, true, {}}, &error);
    const opt::Record plain = opt::parseTag(good);
    // Meta at the payload start, then zeros
    const auto withMeta = [&](const QByteArray &meta) {
        QByteArray b = good;
        b.replace(plain.payloadStart, meta.size(), meta);
        return opt::parseTag(b);
    };
    for (const char *meta : {"a1001bffffffffffffffff", "a10020", "a200182001190fff",
                             "a2001b7fffffffffffff0001190200", "a10002", "a3001828020a031840"}) {
        const opt::Record r = withMeta(hex(meta));
        QVERIFY2(r.found && r.main.section.corrupt && r.main.size == 0, meta);
        QByteArray image = good;
        QVERIFY2(!opt::writeArea(&image, r, opt::Region::Main, hex("a0"), &error), meta);
    }
    // Aux over main: neither is written
    const opt::Record shared = withMeta(hex("a3001828020a031840"));
    QVERIFY(shared.aux.present && shared.aux.section.corrupt && shared.aux.size == 0);
    // Aux on the data of main: only main
    const QByteArray overlaid = hex("a3001001188002100000000000000000a10b6141");
    const opt::Record over = withMeta(overlaid);
    QVERIFY(over.found && !over.main.section.corrupt && over.main.section.entries.size() == 1);
    QVERIFY(over.aux.section.corrupt && over.main.size == 0 && over.aux.size == 0);
    QByteArray unchanged = good;
    QVERIFY(!opt::writeArea(&unchanged, over, opt::Region::Main, hex("a0"), &error));
    // Main on the data of aux: both readable
    const opt::Record under = withMeta(hex("a4001818011818021003182000000000"
                                           "a1004c0000000000a10b6141000000"));
    QVERIFY(under.found && !under.main.section.corrupt && !under.aux.section.corrupt);
    QCOMPARE(under.main.section.entries.size(), 1);
    QCOMPARE(under.aux.section.used, 15);
    QVERIFY(under.main.size == 0 && under.aux.size == 0);
    for (const opt::Region region : {opt::Region::Main, opt::Region::Aux})
        QVERIFY(!opt::writeArea(&unchanged, under, region, hex("a0"), &error));
    QCOMPARE(unchanged, good);
    // No size in the output: not writable
    OpenPrintTagRead::Result reading;
    reading.record = under;
    const auto mainOf = [&reading] {
        return OpenPrintTagRead::json(reading).value(u"regions"_s).toObject().value(u"main"_s).toObject();
    };
    QVERIFY(mainOf().value(u"size"_s).isNull());
    QCOMPARE(mainOf().value(u"used"_s).toInt(), 4);
    reading.record = plain;
    QCOMPARE(mainOf().value(u"size"_s).toInt(), plain.main.size);
    // Aux inside meta: main stays usable
    const opt::Record inMeta = withMeta(hex("a202010303a0"));
    QVERIFY(inMeta.main.size > 0 && !inMeta.main.section.corrupt);
    QVERIFY(inMeta.aux.section.corrupt && inMeta.aux.size == 0);
    // At most 512 bytes per section
    const QByteArray big = opt::initialize(opt::Layout{1024, 4, 32, true, {}}, &error);
    const opt::Record wide = opt::parseTag(big);
    QVERIFY(wide.main.size > 600);
    QByteArray image = big;
    QByteArray section = hex("bf0b7901f4") + QByteArray(500, 'x') + hex("ff");
    QVERIFY(section.size() > 500 && section.size() <= 512);
    QVERIFY(opt::writeArea(&image, wide, opt::Region::Main, section, &error));
    section = hex("bf0b7902bc") + QByteArray(700, 'x') + hex("ff");
    QVERIFY(!opt::writeArea(&image, wide, opt::Region::Main, section, &error));
    QVERIFY(error.contains(u"at most 512"_s));
    // NDEF message beyond the CC capacity: no record
    QByteArray shrunk = good;
    shrunk[2] = char(0x11); // 136 bytes
    QVERIFY(!opt::parseTag(shrunk).found);
}

void TestOpenPrintTag::relations()
{
    const opt::Spec &spec = opt::Spec::shipped();
    const QJsonObject ok{{u"preheat_temperature"_s, 170}, {u"min_print_temperature"_s, 205},
                         {u"max_print_temperature"_s, 225}, {u"min_bed_temperature"_s, 60},
                         {u"max_bed_temperature"_s, 60}};
    QVERIFY(opt::relationErrors(ok).isEmpty());
    QJsonObject bad = ok;
    bad.insert(u"preheat_temperature"_s, 300);
    bad.insert(u"container_hole_diameter"_s, 210);
    bad.insert(u"container_outer_diameter"_s, 200);
    QCOMPARE(opt::relationErrors(bad).size(), 3);
    QVERIFY(opt::relationErrors(bad).first().contains(u"preheat_temperature (300)"_s));
    QVERIFY(opt::impliedTagWarnings(spec, {{u"tags"_s, QJsonArray{u"glitter"_s}}}).isEmpty());
    const QStringList implied = opt::impliedTagWarnings(spec, {{u"tags"_s, QJsonArray{u"contains_carbon_fiber"_s}}});
    QCOMPARE(implied.size(), 1);
    QVERIFY(implied.first().contains(u"contains_carbon"_s));
    QVERIFY(!opt::missingRecommended(spec, {{u"gtin"_s, 1}}).contains(u"gtin"_s));
}

void TestOpenPrintTag::layouts_data()
{
    QTest::addColumn<int>("usable");
    QTest::addColumn<int>("capacity");
    QTest::addColumn<int>("aux");
    QTest::newRow("ICODE SLIX2: 79 blocks") << 316 << 312 << 32;
    QTest::newRow("ICODE SLIX: 28 blocks") << 112 << 112 << 16;
    QTest::newRow("ST25DV04KC") << 512 << 512 << 32;
    QTest::newRow("ST25DV16KC: main region at most 512") << 2048 << 592 << 32;
    QTest::newRow("ICODE SLIX-L: too small") << 32 << 0 << 0;
}

void TestOpenPrintTag::layouts()
{
    QFETCH(int, usable);
    QFETCH(int, capacity);
    QFETCH(int, aux);
    const opt::Layout l = opt::layoutFor(usable, 4, true);
    QCOMPARE(l.capacity, capacity);
    QCOMPARE(l.auxSize, aux);
    if (capacity == 0)
        return;
    QString error;
    const QByteArray image = opt::initialize(l, &error);
    QCOMPARE(image.size(), capacity);
    const opt::Record r = opt::parseTag(image);
    QVERIFY(r.found);
    QVERIFY(r.main.size <= opt::MaxRegion);
    QVERIFY(r.aux.size >= aux);
    QCOMPARE((r.payloadStart + r.aux.offset) % 4, 0);
    QCOMPARE(image.left(4), QByteArray::fromHex("E140") + char(capacity / 8) + char(0x01));
}

void TestOpenPrintTag::parseErrors()
{
    QString error;
    opt::Layout l;
    l.capacity = 312;
    const QByteArray good = opt::initialize(l, &error);
    QVERIFY(opt::parseTag(good).found);
    QByteArray b = good;
    b[0] = char(0xE2);
    QVERIFY(opt::parseTag(b).error.contains(u"tags of this size"_s));
    QVERIFY(!opt::parseTag(QByteArray(312, '\0')).found);
    QVERIFY(!opt::parseTag(hex("e1402701fe")).found);
    b = good;
    b[8] = char(quint8(b[8]) | 0x20); // chunked record
    QVERIFY(opt::parseTag(b).error.contains(u"split record"_s));
    b = good;
    b.replace(14, 5, "x-opt"); // other MIME type
    QCOMPARE(opt::parseTag(b).error, u"The tag holds no OpenPrintTag data."_s);
    b = good;
    b.replace(opt::parseTag(good).payloadStart, 4, hex("a1031820")); // aux size alone
    QVERIFY(!opt::parseTag(b).found);
    QVERIFY(!opt::initialize(opt::Layout{12, 4, 0, true, {}}, &error).size());
    QVERIFY(!opt::initialize(opt::Layout{300, 4, 32, true, {}}, &error).size());
    // NULL and other TLVs, records with ID
    const QByteArray mime = "application/vnd.openprinttag";
    const QByteArray payload = hex("a0bf0800ff");
    const QByteArray message = hex("99010602") + "U" + "ab" + QByteArray("\x04x.org", 6) + hex("5a")
                               + char(mime.size()) + char(payload.size()) + char(1) + mime + "x" + payload;
    const QByteArray tag = hex("e1402701" "0000" "fd02aabb") + char(0x03) + char(message.size()) + message
                           + hex("fe");
    const opt::Record withId = opt::parseTag(tag);
    QVERIFY2(withId.found, qPrintable(withId.error));
    QCOMPARE(withId.uri, u"https://x.org"_s);
    QCOMPARE(tag.mid(withId.payloadStart, withId.payloadSize), payload);
    QJsonObject unknown;
    QCOMPARE(opt::toJson(opt::Spec::shipped(), opt::Region::Main, withId.main.section, &unknown),
             (QJsonObject{{u"material_class"_s, u"FFF"_s}}));
}

void TestOpenPrintTag::areaTooSmall()
{
    QString error;
    QByteArray image = opt::initialize(opt::layoutFor(112, 4, true), &error);
    const opt::Record r = opt::parseTag(image);
    QVERIFY(r.found);
    const QByteArray big(r.main.size + 1, char(0x40));
    QVERIFY(!opt::writeArea(&image, r, opt::Region::Main, big, &error));
    QVERIFY(error.contains(QString::number(r.main.size)));
    QVERIFY(opt::writeArea(&image, r, opt::Region::Main, big.left(r.main.size), &error));
    QVERIFY(!opt::writeArea(&image, opt::Record(), opt::Region::Aux, {}, &error));
}

void TestOpenPrintTag::uuidsWithoutData()
{
    const QJsonObject u = opt::uuids({}, u"04A1B2C3D4E5F6"_s);
    for (const QString &k : u.keys())
        QVERIFY(u.value(k).isNull());
    QCOMPARE(u.size(), 4);
    // Explicit UUIDs win: 3.2.0.1
    const QJsonObject given = opt::uuids({{u"brand_name"_s, u"Prusament"_s},
                                          {u"instance_uuid"_s, u"473bb8cd-e129-45b8-9fcf-da1c3add9c47"_s}},
                                         u"E0040108662F6FBC"_s);
    QCOMPARE(given.value(u"brand_uuid"_s).toString(), u"ae5ff34e-298e-50c9-8f77-92a97fb30b09"_s);
    QCOMPARE(given.value(u"instance_uuid"_s).toString(), u"473bb8cd-e129-45b8-9fcf-da1c3add9c47"_s);
}

void TestOpenPrintTag::otherLayouts_data()
{
    QTest::addColumn<int>("usable");
    QTest::addColumn<bool>("full");
    QTest::newRow("slix2-full") << 316 << true;
    QTest::newRow("st25dv04kc-full") << 512 << true;
    QTest::newRow("st25dv16kc-full") << 2048 << true;
    QTest::newRow("slix-small") << 112 << false;
}

// Our images; OPT_DUMP_DIR: files for utils/rec_info.py
void TestOpenPrintTag::otherLayouts()
{
    QFETCH(int, usable);
    QFETCH(bool, full);
    QByteArray bin;
    const QJsonObject v = vector(u"01"_s, &bin);
    QJsonObject main = full ? v.value(u"input"_s).toObject().value(u"data"_s).toObject().value(u"main"_s).toObject()
                            : QJsonObject{{u"material_class"_s, u"FFF"_s}, {u"material_type"_s, u"PLA"_s},
                                          {u"brand_name"_s, u"Prusament"_s}, {u"primary_color"_s, u"#3d3e3d"_s}};
    const QJsonObject aux{{u"consumed_weight"_s, 12.5}, {u"workgroup"_s, u"home"_s}};
    const QJsonObject unknown{{u"19ffff"_s, u"6474657374"_s}};
    QString error;
    QByteArray image = opt::initialize(opt::layoutFor(usable, 4, true), &error);
    QVERIFY2(!image.isEmpty(), qPrintable(error));
    const opt::Record r = opt::parseTag(image);
    QList<opt::Entry> m, a;
    QStringList errors;
    QVERIFY(opt::apply(opt::Spec::shipped(), opt::Region::Main, main, unknown, &m, &errors));
    QVERIFY(opt::apply(opt::Spec::shipped(), opt::Region::Aux, aux, {}, &a, &errors));
    QVERIFY2(opt::writeArea(&image, r, opt::Region::Main, opt::encodeSection(m, true), &error), qPrintable(error));
    QVERIFY(opt::writeArea(&image, r, opt::Region::Aux, opt::encodeSection(a, true), &error));
    const opt::Record back = opt::parseTag(image);
    QJsonObject u;
    QCOMPARE(opt::toJson(opt::Spec::shipped(), opt::Region::Main, back.main.section, &u), main);
    QCOMPARE(u, unknown);
    QCOMPARE(opt::toJson(opt::Spec::shipped(), opt::Region::Aux, back.aux.section, &u), aux);
    const QString dir = qEnvironmentVariable("OPT_DUMP_DIR");
    if (dir.isEmpty())
        return;
    QFile out(dir + u'/' + QString::fromLatin1(QTest::currentDataTag()) + u".bin"_s);
    QVERIFY(out.open(QIODevice::WriteOnly));
    out.write(image);
    QFile json(dir + u'/' + QString::fromLatin1(QTest::currentDataTag()) + u".json"_s);
    QVERIFY(json.open(QIODevice::WriteOnly));
    json.write(QJsonDocument(QJsonObject{{u"main"_s, main}, {u"aux"_s, aux}, {u"unknown"_s, unknown}}).toJson());
}

void TestOpenPrintTag::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.filePath(u"settings"_s));
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"OmniSpoolTest"_s);
}

void TestOpenPrintTag::writeEmptyThenRead()
{
    auto tag = fake::slix2();
    connectReader({tag});
    QCOMPARE(read().code, u"no_data"_s);
    opt::Request request = pla();
    request.unknownMain = {{u"19ffff"_s, u"6474657374"_s}};
    OpenPrintTagWrite::Result r;
    QVERIFY2(write(request, &r), qPrintable(r.message));
    QVERIFY(m_asker.asked.isEmpty());
    QVERIFY(r.initialized);
    QCOMPARE(r.protection, TagProtection::None);
    // The bar counts the whole write
    QCOMPARE(m_barName, u"Write OpenPrintTag tag"_s);
    QVERIFY(m_bar.size() > 10 && m_bar.first() == 0 && m_bar.last() >= 90);
    QCOMPARE(tag->others, 0); // no password, lock or AFI command
    // Reference layout; a new tag gets no instance_uuid
    const opt::Record record = opt::parseTag(memory(*tag, 79));
    QVERIFY(record.found);
    QCOMPARE(record.capacity, 312);
    QCOMPARE(record.aux.size, 35);
    QVERIFY(!opt::find(record.main.section, 0));
    const OpenPrintTagRead::Result back = read();
    QVERIFY2(back.code.isEmpty(), qPrintable(back.message));
    QCOMPARE(back.data.value(u"main"_s).toObject(), request.main);
    QCOMPARE(back.unknown, (QJsonObject{{u"main"_s, request.unknownMain}}));
    QCOMPARE(back.protection, QJsonValue(u"none"_s));
    const QJsonObject json = OpenPrintTagRead::json(back);
    QCOMPARE(json.value(u"uuids"_s).toObject().value(u"instance_uuid"_s).toString(),
             u"bf63e92d-9ca5-53d7-9fab-ffdd0240c585"_s); // 01_info.yaml, same UID
    QCOMPARE(json.value(u"regions"_s).toObject().value(u"aux"_s).toObject().value(u"size"_s).toInt(), 35);
    QVERIFY(r.warnings.first().startsWith(u"Recommended fields missing: gtin"_s));
}

void TestOpenPrintTag::updateOnlyChanged()
{
    auto tag = fake::slix2();
    connectReader({tag});
    OpenPrintTagWrite::Result r;
    QVERIFY(write(pla(), &r));
    const QByteArray before = memory(*tag, 80);
    const int writes = tag->writes;
    opt::Request change;
    change.main = {{u"brand_name"_s, u"Acmf"_s}, {u"material_name"_s, QJsonValue::Null}};
    change.aux = {{u"consumed_weight"_s, 120.5}};
    QVERIFY2(write(change, &r), qPrintable(r.message));
    QVERIFY(!r.initialized);
    QVERIFY(m_asker.asked.isEmpty());
    const QByteArray after = memory(*tag, 80);
    QCOMPARE(after.left(4), before.left(4)); // CC untouched
    QVERIFY(tag->writes - writes < 20);
    QCOMPARE(r.blocksWritten, tag->writes - writes);
    const OpenPrintTagRead::Result back = read();
    QJsonObject main = pla().main;
    main.insert(u"brand_name"_s, u"Acmf"_s);
    main.remove(u"material_name"_s);
    QCOMPARE(back.data.value(u"main"_s).toObject(), main);
    QCOMPARE(back.data.value(u"aux"_s).toObject(), (QJsonObject{{u"consumed_weight"_s, 120.5}}));
    // Same data again: nothing written
    const int now = tag->writes;
    QVERIFY(write(change, &r));
    QCOMPARE(tag->writes, now);
    // More than a SLIX2 main region holds
    opt::Request big;
    big.main = {{u"material_name"_s, QString(63, u'x')}, {u"brand_name"_s, QString(31, u'b')},
                {u"brand_specific_package_id"_s, QString(16, u'y')},
                {u"brand_specific_instance_id"_s, QString(16, u'z')},
                {u"brand_specific_material_id"_s, QString(16, u'w')},
                {u"primary_color_ral"_s, QString(16, u'r')},
                {u"tags"_s, QJsonArray::fromVariantList(QVariantList(16, 1000))}};
    for (int k = 0; k < 5; k++)
        big.main.insert(u"secondary_color_%1"_s.arg(k), u"#11223344"_s);
    const int writesBefore = tag->writes;
    QVERIFY(!write(big, &r));
    QCOMPARE(r.code, u"refused"_s);
    QVERIFY(r.message.contains(u"does not fit on this tag"_s) || r.message.contains(u"Too much data"_s));
    QCOMPARE(tag->writes, writesBefore);
}

void TestOpenPrintTag::foreignContent()
{
    auto tag = fake::slix2();
    connectReader({tag});
    // NDEF with a URI only
    const QByteArray uri = QByteArray::fromHex("E1402701") + ndef::wrapTlv(ndef::encodeMessage({{1, "U", "\x04x.org"}}));
    for (int i = 0; i < uri.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(uri.at(i));
    m_asker.yes = false;
    OpenPrintTagWrite::Result r;
    QVERIFY(!write(pla(), &r));
    QCOMPARE(r.code, u"declined"_s);
    QCOMPARE(m_asker.asked, QStringList{u"openprinttag-overwrite"_s});
    QCOMPARE(tag->writes, 0);
    m_asker.yes = true;
    opt::Request request = pla();
    request.newInstanceUuid = u"473bb8cd-e129-45b8-9fcf-da1c3add9c47"_s;
    QVERIFY2(write(request, &r), qPrintable(r.message));
    QVERIFY(r.initialized);
    // Reused tag: new instance UUID (3.2.0.2)
    QCOMPARE(read().data.value(u"main"_s).toObject().value(u"instance_uuid"_s).toString(),
             request.newInstanceUuid);

    // Small layout: asked, set up anew, fields kept
    auto small = fake::slix2();
    connectReader({small});
    QString error;
    QByteArray image = opt::initialize(opt::Layout{136, 4, 16, true, {}}, &error);
    opt::Record record = opt::parseTag(image);
    QList<opt::Entry> entries;
    QStringList errors;
    QVERIFY(opt::apply(opt::Spec::shipped(), opt::Region::Main, pla().main, {}, &entries, &errors));
    QVERIFY(opt::writeArea(&image, record, opt::Region::Main, opt::encodeSection(entries, true), &error));
    for (int i = 0; i < image.size(); i++)
        small->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    opt::Request longer;
    longer.main = {{u"material_name"_s, QString(63, u'n')}};
    QVERIFY2(write(longer, &r), qPrintable(r.message));
    QCOMPARE(m_asker.asked, QStringList{u"openprinttag-overwrite"_s});
    QCOMPARE(m_asker.text, u"The tag is set up anew. Its OpenPrintTag data stays, all other data on it is lost."_s);
    QVERIFY(r.initialized);
    QJsonObject expected = pla().main;
    expected.insert(u"material_name"_s, QString(63, u'n'));
    QCOMPARE(read().data.value(u"main"_s).toObject(), expected);
    QCOMPARE(opt::parseTag(memory(*small, 79)).capacity, 312);
}

// Reader gone while the question is open
void TestOpenPrintTag::unplugged()
{
    auto tag = fake::slix2();
    tag->blocks[9] = {1, 2, 3, 4};
    connectReader({tag});
    m_asker.before = [this] { m_conn->close(); };
    OpenPrintTagWrite::Result r;
    QVERIFY(!write(pla(), &r));
    QCOMPARE(m_asker.asked, QStringList{u"openprinttag-overwrite"_s});
    QCOMPARE(r.code, u"no_answer"_s);
    QCOMPARE(tag->writes, 0);
}

// Printer notes stay, except for a new spool
void TestOpenPrintTag::damagedMain()
{
    OpenPrintTagWrite::Result r;
    opt::Request first = pla();
    first.aux = {{u"consumed_weight"_s, 12.5}, {u"workgroup"_s, u"home"_s}};
    for (const bool clear : {false, true}) {
        auto tag = fake::slix2();
        connectReader({tag});
        QVERIFY(write(first, &r));
        const opt::Record record = opt::parseTag(memory(*tag, 79));
        const int at = record.payloadStart + record.main.offset;
        tag->blocks[size_t(at / 4)][size_t(at % 4)] = 0xFF;
        QCOMPARE(read().code, u"invalid_data"_s);
        opt::Request again = pla();
        again.clear = clear;
        QVERIFY2(write(again, &r), qPrintable(r.message));
        QVERIFY(r.initialized);
        QCOMPARE(read().data.value(u"aux"_s).toObject(), clear ? QJsonObject() : first.aux);
    }
    // Too long for the new layout: left out
    auto tag = fake::slix2();
    connectReader({tag});
    QString error;
    QByteArray image = opt::initialize(opt::Layout{312, 4, 64, true, {}}, &error);
    const opt::Record record = opt::parseTag(image);
    QVERIFY(opt::writeArea(&image, record, opt::Region::Aux,
                           hex("bf182a7828") + QByteArray(40, 'x') + hex("ff"), &error));
    image[record.payloadStart + record.main.offset] = char(0xFF);
    for (int i = 0; i < image.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    QVERIFY2(write(pla(), &r), qPrintable(r.message));
    QVERIFY(opt::parseTag(memory(*tag, 79)).aux.section.entries.isEmpty());
}

void TestOpenPrintTag::newSpool()
{
    auto tag = fake::slix2();
    connectReader({tag});
    OpenPrintTagWrite::Result r;
    opt::Request first = pla();
    first.main.insert(u"gtin"_s, qint64(8594173675001));
    first.aux = {{u"consumed_weight"_s, 500}, {u"workgroup"_s, u"home"_s}};
    QVERIFY(write(first, &r));
    opt::Request next = pla(u"Other"_s);
    next.clear = true;
    QVERIFY(write(next, &r));
    QCOMPARE(m_asker.asked, QStringList{u"openprinttag-replace"_s});
    QVERIFY(!r.initialized);
    const OpenPrintTagRead::Result back = read();
    const QJsonObject main = back.data.value(u"main"_s).toObject();
    QVERIFY(!main.contains(u"gtin"_s));
    QCOMPARE(main.value(u"brand_name"_s).toString(), u"Other"_s);
    QVERIFY(!QUuid::fromString(main.value(u"instance_uuid"_s).toString()).isNull());
    QCOMPARE(back.data.value(u"aux"_s).toObject(), QJsonObject());
}

void TestOpenPrintTag::refusedWithoutWriting()
{
    // Too small: 8 blocks of 4 bytes
    auto tiny = std::make_shared<fake::TagV>(fake::Bytes{0xE0, 0x04, 0x01, 0x08, 0x66, 0x2F, 0x6F, 0xBD},
                                             fake::TagV::Kind::Slix2, 8);
    connectReader({tiny});
    OpenPrintTagWrite::Result r;
    QVERIFY(!write(pla(), &r));
    QCOMPARE(r.code, u"refused"_s);
    QVERIFY(r.message.contains(u"too small"_s));
    QCOMPARE(tiny->writes + tiny->others, 0);
    // A locked block in the way
    auto tag = fake::slix2();
    tag->locked = {5};
    connectReader({tag});
    QVERIFY(!write(pla(), &r));
    QCOMPARE(r.code, u"refused"_s);
    QVERIFY(r.message.contains(u"Blocks that cannot be written: 5."_s));
    QCOMPARE(tag->writes + tag->others, 0);
    // Protection not told: not taken for unprotected
    auto untold = fake::slix2();
    untold->noNxpInfo = true;
    connectReader({untold});
    QVERIFY(!write(pla(), &r));
    QCOMPARE(r.code, u"refused"_s);
    QVERIFY2(r.message.contains(u"does not tell whether a password protects it"_s), qPrintable(r.message));
    opt::Request only;
    only.unprotectOnly = true;
    QVERIFY(!write(only, &r));
    QCOMPARE(r.code, u"refused"_s); // not "not_protected"
    QVERIFY2(r.message.contains(u"does not tell whether a password protects it"_s), qPrintable(r.message));
    QCOMPARE(untold->writes + untold->others, 0);
    // Invalid data: refused before the reader
    opt::Request bad = pla();
    bad.main.insert(u"filament_diameter"_s, 1750);
    OpenPrintTagWrite flow(m_conn.get(), m_store.get(), &m_asker);
    QVERIFY(!flow.start(bad));
    QCOMPARE(flow.result().code, u"invalid_argument"_s);
    opt::Request noClass;
    noClass.main = {{u"brand_name"_s, u"Acme"_s}};
    QVERIFY(!write(noClass, &r));
    QVERIFY(r.message.contains(u"material_class"_s));
    // Protection on another chip
    auto st = fake::st25dv();
    connectReader({st});
    opt::Request locked = pla();
    locked.protection = TagProtection::Lock;
    QVERIFY(!write(locked, &r));
    QVERIFY(r.message.contains(u"Only ICODE SLIX2 tags can be protected."_s));
    QCOMPARE(st->writes + st->others, 0);
    QVERIFY(write(pla(), &r)); // without protection it works
    QCOMPARE(opt::parseTag(memory(*st, 128)).capacity, 512);
}

void TestOpenPrintTag::passwordProtection()
{
    auto tag = fake::slix2();
    connectReader({tag});
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(!write(request, &r)); // no password chosen
    QCOMPARE(r.code, u"invalid_argument"_s);
    QVERIFY2(write(request, &r, u"P1"_s), qPrintable(r.message));
    QCOMPARE(r.protection, TagProtection::Password);
    QCOMPARE(tag->pointer, 69); // aux at byte 276, as the vectors
    QCOMPARE(tag->conditions, 0x02);
    for (uint8_t id : {0x01, 0x02, 0x04, 0x08})
        QCOMPARE(QByteArray(reinterpret_cast<const char *>(tag->passwords[id].data()), 4), Pw);
    QCOMPARE(tag->passwords[0x10], (fake::Bytes{0, 0, 0, 0})); // EAS/AFI untouched
    QCOMPARE(m_store->passwordForUid(u"E0040108662F6FBC"_s), u"P1"_s);
    OpenPrintTagRead::Result back = read();
    QCOMPARE(back.protection, QJsonValue(u"password"_s));
    QCOMPARE(back.data.value(u"main"_s).toObject().value(u"write_protection"_s).toString(),
             u"protect_page_unlockable"_s);
    // Main needs the linked password, aux none
    opt::Request change;
    change.main = {{u"brand_name"_s, u"Acmf"_s}};
    tag->powerOff(); // a new session
    tag->powerOn();
    QVERIFY2(write(change, &r), qPrintable(r.message));
    QCOMPARE(r.protection, TagProtection::Password);
    m_store->clearUid(u"E0040108662F6FBC"_s);
    tag->powerOff(); // a new session
    tag->powerOn();
    opt::Request aux;
    aux.aux = {{u"consumed_weight"_s, 10}};
    QVERIFY2(write(aux, &r), qPrintable(r.message));
    const int writes = tag->writes;
    change.main = {{u"brand_name"_s, u"Xyz"_s}};
    QVERIFY(!write(change, &r));
    QCOMPARE(r.code, u"password_needed"_s);
    QCOMPARE(tag->writes, writes);
    // Without the password the tag refuses
    tag->powerOff(); // a new session
    tag->powerOn();
    QCOMPARE(tag->handle(fake::withCrc15({0x22, 0x21, 0xBC, 0x6F, 0x2F, 0x66, 0x08, 0x01, 0x04, 0xE0, 3, 1, 2, 3, 4})),
             std::optional<fake::Bytes>(fake::withCrc15({0x01, 0x0F})));
}

void TestOpenPrintTag::wrongPassword()
{
    QFETCH(bool, silent);
    auto tag = fake::slix2();
    tag->wrongSilent = silent;
    connectReader({tag});
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(write(request, &r, u"P1"_s));
    tag->passwords[0x01] = tag->passwords[0x02] = {9, 9, 9, 9}; // changed elsewhere
    tag->powerOff(); // a new session
    tag->powerOn();
    const QByteArray before = memory(*tag, 80);
    opt::Request change;
    change.main = {{u"brand_name"_s, u"Acmf"_s}};
    QVERIFY(!write(change, &r));
    QCOMPARE(r.code, u"password_needed"_s);
    QCOMPARE(memory(*tag, 80), before);
    QVERIFY(!tag->mute); // the field was switched off
}

void TestOpenPrintTag::unprotect()
{
    auto tag = fake::slix2();
    connectReader({tag});
    opt::Request request = pla();
    OpenPrintTagWrite::Result r;
    opt::Request only;
    only.unprotectOnly = true;
    QVERIFY(write(request, &r));
    QVERIFY(!write(only, &r));
    QCOMPARE(r.code, u"not_protected"_s);
    request.protection = TagProtection::Password;
    QVERIFY(write(request, &r, u"P1"_s));
    tag->powerOff(); // a new session
    tag->powerOn();
    QVERIFY2(write(only, &r), qPrintable(r.message));
    QCOMPARE(r.protection, TagProtection::None);
    QCOMPARE(tag->conditions, 0);
    QCOMPARE(tag->passwords[0x02], (fake::Bytes{0, 0, 0, 0}));
    QCOMPARE(tag->passwords[0x08], (fake::Bytes{15, 15, 15, 15}));
    QVERIFY(m_store->passwordForUid(u"E0040108662F6FBC"_s).isEmpty());
    QCOMPARE(read().data.value(u"main"_s).toObject().value(u"write_protection"_s).toString(), u"no"_s);
}

void TestOpenPrintTag::lockForGood()
{
    auto tag = fake::slix2();
    tag->afi = 0x07;
    connectReader({tag});
    opt::Request request = pla();
    request.protection = TagProtection::Lock;
    m_asker.yes = false;
    OpenPrintTagWrite::Result r;
    QVERIFY(!write(request, &r));
    QCOMPARE(r.code, u"declined"_s);
    QCOMPARE(tag->writes + tag->others, 0);
    m_asker.yes = true;
    QVERIFY2(write(request, &r), qPrintable(r.message));
    QCOMPARE(m_asker.asked.last(), u"lock-permanent"_s);
    QCOMPARE(r.protection, TagProtection::Lock);
    QCOMPARE(tag->afi, 0); // 3.3: AFI 0, then locked
    QVERIFY(tag->afiLocked && tag->dsfidLocked && tag->easLocked && !tag->eas);
    QCOMPARE(int(tag->locked.size()), 69);
    QVERIFY(!tag->locked.count(69));
    QVERIFY(r.warnings.last().contains(u"stay as they are"_s));
    QCOMPARE(read().protection, QJsonValue(u"lock"_s));
    opt::Request change;
    change.main = {{u"brand_name"_s, u"X"_s}};
    QVERIFY(!write(change, &r));
    QCOMPARE(r.code, u"refused"_s);
    opt::Request aux;
    aux.aux = {{u"consumed_weight"_s, 1}};
    QVERIFY(write(aux, &r)); // aux stays writable
}

void TestOpenPrintTag::abortAndResume()
{
    auto full = fake::slix2();
    connectReader({full});
    OpenPrintTagWrite::Result r;
    QVERIFY(write(pla(), &r));
    const int needed = r.blocksWritten;
    auto tag = fake::slix2();
    connectReader({tag});
    tag->removeAt = 30; // during the block writes
    QVERIFY(!write(pla(), &r));
    QCOMPARE(r.code, u"write_failed"_s);
    const int first = tag->writes;
    QVERIFY(first > 0 && first < needed);
    QCOMPARE(tag->blocks[0], (fake::Bytes{0, 0, 0, 0})); // CC comes last
    tag->gone = false;
    tag->removeAt = -1;
    QVERIFY2(write(pla(), &r), qPrintable(r.message));
    QCOMPARE(m_asker.asked, QStringList{u"openprinttag-overwrite"_s}); // partly written
    QVERIFY(r.blocksWritten < needed);
    QJsonObject main = read().data.value(u"main"_s).toObject();
    QVERIFY(main.contains(u"instance_uuid"_s)); // no longer a blank tag
    main.remove(u"instance_uuid"_s);
    QCOMPARE(main, pla().main);
}

// After a stopped run: try every known password
void TestOpenPrintTag::knownPasswords()
{
    QFETCH(bool, silent);
    auto tag = fake::slix2();
    tag->wrongSilent = silent;
    connectReader({tag});
    m_store->clearUid(Uid);
    addP2();
    OpenPrintTagWrite::Result r;
    QVERIFY(write(pla(), &r));
    // Stopped before PROTECT PAGE: P1, not protected
    tag->passwords[0x01] = tag->passwords[0x02] = bytesOf(Pw);
    QVERIFY(m_store->addPendingPasswordForUid(Uid, u"P1"_s));
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    QVERIFY2(write(request, &r, u"P2"_s), qPrintable(r.message));
    checkProtected(*tag, Pw2);
    QCOMPARE(m_store->passwordForUid(Uid), u"P2"_s);
    QVERIFY(m_store->pendingPasswordsForUid(Uid).isEmpty());
    QVERIFY(!tag->mute);
    // Read password changed, write password not
    auto mixed = fake::slix2();
    mixed->wrongSilent = silent;
    connectReader({mixed});
    m_store->clearUid(Uid);
    addP2();
    QVERIFY(write(pla(), &r));
    mixed->passwords[0x01] = bytesOf(Pw);
    QVERIFY2(write(request, &r, u"P1"_s), qPrintable(r.message));
    checkProtected(*mixed, Pw);
    // Gone before SET PASSWORD: no wrong password
    newSession(*mixed);
    int sets = 0;
    m_inject = [&sets](const QJsonObject &cmd) -> std::optional<QJsonObject> {
        if (!cmd.value(u"data"_s).toString().startsWith(u"B304"_s) || ++sets > 1)
            return std::nullopt;
        return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"no_tag"_s}};
    };
    opt::Request into;
    into.main = {{u"brand_name"_s, u"Acmz"_s}};
    QVERIFY(!write(into, &r));
    m_inject = nullptr;
    QCOMPARE(r.code, u"no_tag"_s);
    QCOMPARE(sets, 1);
    // A stale link: the chosen password fits
    m_store->setPasswordForUid(Uid, u"P2"_s);
    newSession(*mixed);
    opt::Request change;
    change.main = {{u"brand_name"_s, u"Acmf"_s}};
    QVERIFY2(write(change, &r, u"P1"_s), qPrintable(r.message));
    QCOMPARE(read().data.value(u"main"_s).toObject().value(u"brand_name"_s).toString(), u"Acmf"_s);
    // Writing needs only the write password: Table 30
    mixed->passwords[0x01] = {7, 7, 7, 7};
    m_store->setPasswordForUid(Uid, u"P1"_s);
    newSession(*mixed);
    change.main = {{u"brand_name"_s, u"Acmg"_s}};
    QVERIFY2(write(change, &r), qPrintable(r.message));
    QVERIFY(!mixed->mute);
}

void TestOpenPrintTag::pageProtectionLocked()
{
    auto tag = fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    addP2();
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(write(request, &r, u"P1"_s));
    tag->pageLocked = true;
    newSession(*tag);
    // Same page protection: not sent again
    request.main.insert(u"brand_name"_s, u"Acmf"_s);
    QVERIFY2(write(request, &r, u"P2"_s), qPrintable(r.message));
    checkProtected(*tag, Pw2);
    QCOMPARE(m_store->passwordForUid(Uid), u"P2"_s);
    // Removing it: refused without writing
    newSession(*tag);
    opt::Request none = pla();
    none.protection = TagProtection::None;
    const int writes = tag->writes;
    const int others = tag->others;
    QVERIFY(!write(none, &r));
    QCOMPARE(r.code, u"refused"_s);
    QVERIFY(r.message.contains(u"can never be changed again"_s));
    QCOMPARE(tag->writes, writes);
    QCOMPARE(tag->others, others);
}

void TestOpenPrintTag::removeWhileWriting()
{
    auto tag = fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(write(request, &r, u"P1"_s));
    newSession(*tag);
    request = pla(u"Other"_s);
    request.protection = TagProtection::None;
    QVERIFY2(write(request, &r), qPrintable(r.message)); // the linked password
    QCOMPARE(m_asker.asked, QStringList{u"protection-remove"_s});
    QCOMPARE(r.protection, TagProtection::None);
    QVERIFY2(r.message.endsWith(u"Password protection removed from the tag."_s), qPrintable(r.message));
    QCOMPARE(tag->conditions, 0);
    QCOMPARE(tag->passwords[0x01], (fake::Bytes{0, 0, 0, 0}));
    QCOMPARE(tag->passwords[0x02], (fake::Bytes{0, 0, 0, 0}));
    QCOMPARE(tag->passwords[0x04], (fake::Bytes{15, 15, 15, 15}));
    QVERIFY(m_store->passwordForUid(Uid).isEmpty());
    const QJsonObject main = read().data.value(u"main"_s).toObject();
    QCOMPARE(main.value(u"write_protection"_s).toString(), u"no"_s);
    QCOMPARE(main.value(u"brand_name"_s).toString(), u"Other"_s);
}

void TestOpenPrintTag::keepProtection()
{
    auto tag = fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(write(request, &r, u"P1"_s));
    newSession(*tag);
    // New spool: the field stays
    opt::Request next = pla(u"Other"_s);
    next.clear = true;
    QVERIFY2(write(next, &r), qPrintable(r.message));
    QCOMPARE(r.protection, TagProtection::Password);
    QCOMPARE(read().data.value(u"main"_s).toObject().value(u"write_protection"_s).toString(),
             u"protect_page_unlockable"_s);
    // A new layout moves the page pointer
    auto small = fake::slix2();
    connectReader({small});
    m_store->clearUid(Uid);
    QString error;
    QByteArray image = opt::initialize(opt::Layout{136, 4, 16, true, {}}, &error);
    QList<opt::Entry> entries;
    QStringList errors;
    QVERIFY(opt::apply(opt::Spec::shipped(), opt::Region::Main, pla().main, {}, &entries, &errors));
    QVERIFY(opt::writeArea(&image, opt::parseTag(image), opt::Region::Main,
                           opt::encodeSection(entries, true), &error));
    for (int i = 0; i < image.size(); i++)
        small->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    opt::Request protect;
    protect.protection = TagProtection::Password;
    QVERIFY2(write(protect, &r, u"P1"_s), qPrintable(r.message));
    QVERIFY(small->pointer > 0 && small->pointer < 69);
    newSession(*small);
    opt::Request longer;
    longer.main = {{u"material_name"_s, QString(63, u'n')}};
    QVERIFY2(write(longer, &r), qPrintable(r.message));
    QVERIFY(r.initialized);
    checkProtected(*small, Pw);
    QCOMPARE(m_store->passwordForUid(Uid), u"P1"_s);
    QCOMPARE(read().data.value(u"main"_s).toObject().value(u"write_protection"_s).toString(),
             u"protect_page_unlockable"_s);
}

void TestOpenPrintTag::lockExisting()
{
    auto tag = fake::slix2();
    connectReader({tag});
    OpenPrintTagWrite::Result r;
    QVERIFY(write(pla(), &r));
    tag->dsfid = 0x05;
    tag->afi = 0x07;
    opt::Request lock = pla();
    lock.protection = TagProtection::Lock;
    QVERIFY2(write(lock, &r), qPrintable(r.message));
    QVERIFY(!r.initialized);
    QCOMPARE(tag->dsfid, 0); // 3.3: 0, then locked
    QCOMPARE(tag->afi, 0);
    QVERIFY(tag->afiLocked && tag->dsfidLocked);
    // Stopped half way
    auto half = fake::slix2();
    half->lockRefused = 30;
    connectReader({half});
    QVERIFY(!write(lock, &r));
    QCOMPARE(r.code, u"lock_incomplete"_s);
    QVERIFY(half->locked.count(0) && !half->locked.count(30));
    // New spool with the same data finishes it
    half->lockRefused = -1;
    lock.clear = true;
    QVERIFY2(write(lock, &r), qPrintable(r.message));
    QVERIFY2(r.message.contains(u"is now locked permanently"_s), qPrintable(r.message));
    QVERIFY(half->locked.count(30));
}

void TestOpenPrintTag::writeFailures()
{
    // Acknowledged, not stored
    auto bad = fake::slix2();
    bad->badWrites = true;
    connectReader({bad});
    OpenPrintTagWrite::Result r;
    QVERIFY(!write(pla(), &r));
    QCOMPARE(r.code, u"verify_failed"_s);
    // A block the tag refuses
    auto refusing = fake::slix2();
    refusing->writeProtected = {10};
    connectReader({refusing});
    QVERIFY(!write(pla(), &r));
    QCOMPARE(r.code, u"write_failed"_s);
    // PROTECT PAGE acknowledged, not done
    auto ignoring = fake::slix2();
    ignoring->protectIgnored = true;
    connectReader({ignoring});
    m_store->clearUid(Uid);
    opt::Request protect = pla();
    protect.protection = TagProtection::Password;
    QVERIFY(!write(protect, &r, u"P1"_s));
    QCOMPARE(r.code, u"protect_failed"_s);
    QVERIFY(r.message.contains(u"does not report the page protection"_s));
    // Privacy password of another tool: a warning
    auto other = fake::slix2();
    other->passwords[0x04] = other->passwords[0x08] = {1, 2, 3, 4};
    connectReader({other});
    m_store->clearUid(Uid);
    QVERIFY2(write(protect, &r, u"P1"_s), qPrintable(r.message));
    QVERIFY(r.warnings.contains(u"The privacy and destroy passwords could not be changed."_s));
    QCOMPARE(other->conditions, 0x02);
    QCOMPARE(other->passwords[0x04], (fake::Bytes{1, 2, 3, 4}));
    QVERIFY(!other->mute);
    // 8-byte blocks: read back in parts
    auto wide = std::make_shared<fake::TagV>(fake::Bytes{0xE0, 0x02, 0x50, 0x12, 0x34, 0x56, 0x78, 0x9B},
                                             fake::TagV::Kind::St, 64, 8);
    for (fake::Bytes &b : wide->blocks)
        b.assign(8, 0x55);
    connectReader({wide});
    QVERIFY2(write(pla(), &r), qPrintable(r.message));
    QJsonObject main = read().data.value(u"main"_s).toObject();
    main.remove(u"instance_uuid"_s); // a reused tag
    QCOMPARE(main, pla().main);
}

// 2 of the technical details allows aux first
void TestOpenPrintTag::auxBeforeMain()
{
    auto tag = fake::slix2();
    connectReader({tag});
    QString error;
    QByteArray image = opt::initialize(opt::Layout{312, 4, 32, true, {}}, &error);
    const opt::Record plain = opt::parseTag(image);
    int aux = 10;
    while ((plain.payloadStart + aux) % 4)
        ++aux;
    const int mainAt = aux + 32;
    QByteArray payload(plain.payloadSize, '\0');
    payload.replace(0, 10, QByteArray::fromHex("a3001800021800031820"));
    payload[3] = char(mainAt);
    payload[6] = char(aux);
    payload[aux] = char(0xA0);
    QList<opt::Entry> entries;
    QStringList errors;
    QVERIFY(opt::apply(opt::Spec::shipped(), opt::Region::Main, pla().main, {}, &entries, &errors));
    const QByteArray main = opt::encodeSection(entries, true);
    payload.replace(mainAt, main.size(), main);
    image.replace(plain.payloadStart, plain.payloadSize, payload);
    const opt::Record record = opt::parseTag(image);
    QVERIFY(record.found && !record.main.section.corrupt && !record.aux.section.corrupt);
    QCOMPARE(record.aux.offset, aux);
    for (int i = 0; i < image.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    opt::Request change;
    change.main = {{u"brand_name"_s, u"Acmf"_s}};
    OpenPrintTagWrite::Result r;
    QVERIFY2(write(change, &r), qPrintable(r.message));
    QVERIFY(!r.initialized);
    for (TagProtection mode : {TagProtection::Password, TagProtection::Lock}) {
        opt::Request protect;
        protect.protection = mode;
        const int writes = tag->writes;
        const int others = tag->others;
        QVERIFY(!write(protect, &r, u"P1"_s));
        QCOMPARE(r.code, u"refused"_s);
        QVERIFY2(r.message.contains(u"laid out differently"_s), qPrintable(r.message));
        QCOMPARE(tag->writes, writes);
        QCOMPARE(tag->others, others);
    }
}

// Tag removed at every request, then written again
void TestOpenPrintTag::abortEverywhere()
{
    opt::Request protect = pla();
    protect.protection = TagProtection::Password;
    opt::Request only;
    only.unprotectOnly = true;
    OpenPrintTagWrite::Result r;
    auto probe = fake::slix2();
    connectReader({probe});
    m_store->clearUid(Uid);
    QVERIFY(write(protect, &r, u"P1"_s));
    const int protectRequests = probe->requests;
    newSession(*probe);
    QVERIFY(write(only, &r));
    const int unprotectRequests = probe->requests - protectRequests;
    QVERIFY(protectRequests > 50 && unprotectRequests > 20); // 95 and 41
    for (bool after : {false, true}) {
        for (int k = 0; k < protectRequests; ++k) {
            const QString at = u"protect, request %1, after %2: "_s.arg(k).arg(after);
            auto tag = fake::slix2();
            connectReader({tag});
            m_store->clearUid(Uid);
            tag->removeAt = k;
            tag->removeAfterAction = after;
            write(protect, &r, u"P1"_s);
            QVERIFY2(r.code != u"password_needed"_s, qPrintable(at + r.message));
            newSession(*tag);
            QVERIFY2(write(protect, &r, u"P1"_s), qPrintable(at + r.message));
            checkProtected(*tag, Pw);
            QCOMPARE(m_store->passwordForUid(Uid), u"P1"_s);
            QCOMPARE(read().data.value(u"main"_s).toObject().value(u"brand_name"_s).toString(), u"Acme"_s);
        }
        for (int k = 0; k < unprotectRequests; ++k) {
            const QString at = u"unprotect, request %1, after %2: "_s.arg(k).arg(after);
            auto tag = fake::slix2();
            connectReader({tag});
            m_store->clearUid(Uid);
            QVERIFY(write(protect, &r, u"P1"_s));
            newSession(*tag);
            tag->removeAt = tag->requests + k;
            tag->removeAfterAction = after;
            write(only, &r);
            QVERIFY2(r.code != u"password_needed"_s, qPrintable(at + r.message));
            newSession(*tag);
            QVERIFY2(write(only, &r) || r.code == u"not_protected"_s, qPrintable(at + r.message));
            QCOMPARE(tag->conditions, 0);
            // Can be protected again
            newSession(*tag);
            QVERIFY2(write(protect, &r, u"P1"_s), qPrintable(at + r.message));
            checkProtected(*tag, Pw);
        }
    }
}

// Small protected layout written anew, stopped anywhere
void TestOpenPrintTag::relayoutAbortEverywhere()
{
    OpenPrintTagWrite::Result r;
    opt::Request longer = pla(); // all data: a stopped run loses it
    longer.main.insert(u"material_name"_s, QString(63, u'n'));
    const auto prepare = [&](fake::TagV &tag) {
        QString error;
        QByteArray image = opt::initialize(opt::Layout{136, 4, 16, true, {}}, &error);
        QList<opt::Entry> entries;
        QStringList errors;
        opt::apply(opt::Spec::shipped(), opt::Region::Main, pla().main, {}, &entries, &errors);
        opt::writeArea(&image, opt::parseTag(image), opt::Region::Main, opt::encodeSection(entries, true),
                       &error);
        for (int i = 0; i < image.size(); i++)
            tag.blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
        opt::Request protect;
        protect.protection = TagProtection::Password;
        QVERIFY(write(protect, &r, u"P1"_s));
        newSession(tag);
    };
    auto probe = fake::slix2();
    connectReader({probe});
    m_store->clearUid(Uid);
    prepare(*probe);
    const int start = probe->requests;
    QVERIFY2(write(longer, &r), qPrintable(r.message));
    const int total = probe->requests - start;
    QVERIFY(total > 50);
    for (bool after : {false, true}) {
        for (int k = 0; k < total; ++k) {
            const QString at = u"request %1, after %2: "_s.arg(k).arg(after);
            auto tag = fake::slix2();
            connectReader({tag});
            m_store->clearUid(Uid);
            prepare(*tag);
            tag->removeAt = tag->requests + k;
            tag->removeAfterAction = after;
            write(longer, &r);
            newSession(*tag);
            QVERIFY2(write(longer, &r), qPrintable(at + r.message));
            checkProtected(*tag, Pw);
            QCOMPARE(tag->blocks[0], (fake::Bytes{0xE1, 0x40, 0x27, 0x01}));
            const OpenPrintTagRead::Result back = read();
            QVERIFY2(back.code.isEmpty(), qPrintable(at + back.message));
            const QJsonObject main = back.data.value(u"main"_s).toObject();
            QCOMPARE(main.value(u"material_name"_s).toString(), QString(63, u'n'));
            QCOMPARE(main.value(u"write_protection"_s).toString(), u"protect_page_unlockable"_s);
            // Main is write-protected again
            newSession(*tag);
            QVERIFY2(tag->pageProtected(68, true), qPrintable(at));
        }
    }
}

// Other content, same CC size, stopped anywhere
void TestOpenPrintTag::foreignAbortEverywhere()
{
    const QByteArray uri = QByteArray::fromHex("E1402701")
                           + ndef::wrapTlv(ndef::encodeMessage({{1, "U", "\x04x.org"}}));
    const auto prepare = [&uri](fake::TagV &tag) {
        for (int i = 0; i < uri.size(); i++)
            tag.blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(uri.at(i));
    };
    OpenPrintTagWrite::Result r;
    auto probe = fake::slix2();
    prepare(*probe);
    connectReader({probe});
    QVERIFY(write(pla(), &r));
    const int total = probe->requests;
    for (bool after : {false, true}) {
        for (int k = 0; k < total; ++k) {
            const QString at = u"request %1, after %2: "_s.arg(k).arg(after);
            auto tag = fake::slix2();
            prepare(*tag);
            connectReader({tag});
            tag->removeAt = k;
            tag->removeAfterAction = after;
            write(pla(), &r);
            newSession(*tag);
            QVERIFY2(write(pla(), &r), qPrintable(at + r.message));
            const opt::Record record = opt::parseTag(memory(*tag, 79));
            QVERIFY2(record.found && !record.main.section.corrupt && !record.aux.section.corrupt,
                     qPrintable(at));
            QJsonObject main = read().data.value(u"main"_s).toObject();
            main.remove(u"instance_uuid"_s);
            QCOMPARE(main, pla().main);
        }
    }
}

// Change P1 to P2, stopped anywhere, written again
void TestOpenPrintTag::passwordChangeAbortEverywhere()
{
    OpenPrintTagWrite::Result r;
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    auto probe = fake::slix2();
    connectReader({probe});
    addP2();
    m_store->clearUid(Uid);
    QVERIFY(write(request, &r, u"P1"_s));
    newSession(*probe);
    const int start = probe->requests;
    QVERIFY(write(request, &r, u"P2"_s));
    checkProtected(*probe, Pw2);
    const int total = probe->requests - start;
    for (const QString &again : {u"P1"_s, u"P2"_s}) {
        for (bool after : {false, true}) {
            for (int k = 0; k < total; ++k) {
                const QString at = u"again %1, request %2, after %3: "_s.arg(again).arg(k).arg(after);
                auto tag = fake::slix2();
                connectReader({tag});
                addP2();
                m_store->clearUid(Uid);
                QVERIFY(write(request, &r, u"P1"_s));
                newSession(*tag);
                tag->removeAt = tag->requests + k;
                tag->removeAfterAction = after;
                write(request, &r, u"P2"_s);
                QVERIFY2(r.code != u"password_needed"_s, qPrintable(at + r.message));
                newSession(*tag);
                QVERIFY2(write(request, &r, again), qPrintable(at + r.message));
                QVERIFY2(r.warnings.filter(u"could not be changed"_s).isEmpty(), qPrintable(at));
                checkProtected(*tag, again == u"P1"_s ? Pw : Pw2);
                QCOMPARE(m_store->passwordForUid(Uid), again);
                // Link fits: writing without a password works
                newSession(*tag);
                opt::Request change;
                change.main = {{u"brand_name"_s, u"Acmf"_s}};
                QVERIFY2(write(change, &r), qPrintable(at + r.message));
            }
        }
    }
}

// Lock stopped anywhere: lock_incomplete once one locked
void TestOpenPrintTag::lockAbortEverywhere()
{
    OpenPrintTagWrite::Result r;
    opt::Request lock = pla();
    lock.protection = TagProtection::Lock;
    auto probe = fake::slix2();
    connectReader({probe});
    QVERIFY(write(lock, &r));
    const int total = probe->requests;
    for (bool after : {false, true}) {
        for (int k = 0; k < total; ++k) {
            auto tag = fake::slix2();
            connectReader({tag});
            tag->removeAt = k;
            tag->removeAfterAction = after;
            if (write(lock, &r) || tag->locked.empty())
                continue;
            QVERIFY2(r.code == u"lock_incomplete"_s,
                     qPrintable(u"request %1, after %2: %3"_s.arg(k).arg(after).arg(r.code)));
        }
    }
}

// Noise in one frame must not stop writes
void TestOpenPrintTag::oneDisturbedFrame_data()
{
    QTest::addColumn<bool>("dropped");
    QTest::newRow("answer garbled") << false;
    QTest::newRow("request not heard") << true;
}

void TestOpenPrintTag::oneDisturbedFrame()
{
    QFETCH(bool, dropped);
    enum Run { Protect, Unprotect, Lock };
    for (const Run run : {Protect, Unprotect, Lock}) {
        opt::Request request = pla();
        request.protection = run == Lock ? TagProtection::Lock : TagProtection::Password;
        const auto prepare = [&](OpenPrintTagWrite::Result *r) {
            auto tag = fake::slix2();
            connectReader({tag});
            m_store->clearUid(Uid);
            if (run == Unprotect && !write(request, r, u"P1"_s))
                tag.reset();
            return tag;
        };
        const auto go = [&](OpenPrintTagWrite::Result *r) {
            opt::Request only;
            only.unprotectOnly = true;
            return run == Unprotect ? write(only, r) : write(request, r, u"P1"_s);
        };
        OpenPrintTagWrite::Result r;
        auto probe = prepare(&r);
        QVERIFY(probe);
        const int first = probe->requests;
        QVERIFY2(go(&r), qPrintable(r.message));
        for (int k = first; k < probe->requests; ++k) {
            auto tag = prepare(&r);
            QVERIFY(tag);
            (dropped ? tag->dropAt : tag->garbleAt) = k;
            const QString where = u"run %1, request %2 of %3: "_s.arg(run).arg(k - first).arg(probe->requests - first);
            QVERIFY2(go(&r), qPrintable(where + r.code + u' ' + r.message));
            QCOMPARE(tag->conditions, probe->conditions);
            QCOMPARE(tag->locked, probe->locked);
            QVERIFY2(tag->passwords == probe->passwords, qPrintable(where));
            QVERIFY2(!tag->easLocked || !tag->eas, qPrintable(where)); // never on for good
        }
    }
}

// A value that cannot be set stays unlocked
void TestOpenPrintTag::unsetNotLocked_data()
{
    QTest::addColumn<int>("deafTo");
    QTest::newRow("AFI") << 0x27;
    QTest::newRow("DSFID") << 0x29;
    QTest::newRow("EAS") << 0xA3;
    QTest::newRow("none") << -1;
}

void TestOpenPrintTag::unsetNotLocked()
{
    QFETCH(int, deafTo);
    auto tag = fake::slix2();
    tag->afi = tag->dsfid = 0x07;
    connectReader({tag});
    m_store->clearUid(Uid);
    tag->deafTo = deafTo;
    opt::Request request = pla();
    request.protection = TagProtection::Lock;
    OpenPrintTagWrite::Result r;
    QVERIFY2(write(request, &r, u"P1"_s), qPrintable(r.message));
    QCOMPARE(tag->afiLocked, deafTo != 0x27);
    QCOMPARE(tag->dsfidLocked, deafTo != 0x29);
    QCOMPARE(tag->easLocked, deafTo != 0xA3);
    QCOMPARE(int(tag->locked.size()), 69);
    QCOMPARE(r.warnings.filter(u"left out"_s).size(), deafTo < 0 ? 0 : 1);
}

// Old password stays: not "does not fit"
void TestOpenPrintTag::writePasswordNotHeard()
{
    auto tag = fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    opt::Request protect = pla();
    protect.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    tag->deafTo = 0xB4;
    QVERIFY(!write(protect, &r, u"P1"_s));
    QCOMPARE(r.code, u"protect_failed"_s);
    QVERIFY2(r.message.contains(u"the protection is not"_s), qPrintable(r.message));
    QVERIFY(!tag->mute); // field off at the end
    tag->deafTo = -1;
    QVERIFY2(write(protect, &r, u"P1"_s), qPrintable(r.message));
    checkProtected(*tag, Pw);
    opt::Request only;
    only.unprotectOnly = true;
    tag->deafTo = 0xB4;
    QVERIFY(!write(only, &r));
    QCOMPARE(r.code, u"write_failed"_s);
    QVERIFY2(r.message.contains(u"half way"_s), qPrintable(r.message));
    QVERIFY(!tag->mute);
    tag->deafTo = -1;
    QVERIFY2(write(protect, &r, u"P1"_s), qPrintable(r.message));
    checkProtected(*tag, Pw);
}

// Lifted or unpowered at SET PASSWORD, put back
void TestOpenPrintTag::liftedAtSetPassword_data()
{
    QTest::addColumn<QString>("request");
    QTest::addColumn<QString>("code");
    QTest::newRow("gone at SET PASSWORD") << u"B304"_s << u"tag_lost"_s;
    QTest::newRow("back at once") << u"B304"_s << u"write_failed"_s;
    QTest::newRow("after the random number") << u"B204"_s << QString();
}

void TestOpenPrintTag::liftedAtSetPassword()
{
    QFETCH(QString, request);
    QFETCH(QString, code);
    const QString start = request;
    auto tag = fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    opt::Request protect = pla();
    protect.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(write(protect, &r, u"P1"_s));
    for (const int at : {1, 2}) {
        newSession(*tag);
        int sets = 0;
        m_inject = [&](const QJsonObject &cmd) -> std::optional<QJsonObject> {
            if (!cmd.value(u"data"_s).toString().startsWith(start) || ++sets != at)
                return std::nullopt;
            newSession(*tag);
            if (code.isEmpty())
                return std::nullopt; // the number is no longer valid
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, code}, {u"message"_s, code}};
        };
        opt::Request only;
        only.unprotectOnly = true;
        QVERIFY2(write(only, &r), qPrintable(r.code + r.message));
        m_inject = nullptr;
        QCOMPARE(tag->conditions, 0);
        newSession(*tag);
        QVERIFY(write(protect, &r, u"P1"_s));
    }
}

// Answer lost, tag there: no wrong password
void TestOpenPrintTag::answerLostAtSetPassword()
{
    auto tag = fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(write(request, &r, u"P1"_s));
    newSession(*tag);
    int lost = 0;
    m_inject = [&lost](const QJsonObject &cmd) -> std::optional<QJsonObject> {
        if (lost == 2 || !cmd.value(u"data"_s).toString().startsWith(u"B304"_s))
            return std::nullopt;
        ++lost;
        return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"write_failed"_s},
                           {u"message"_s, u"write_failed"_s}};
    };
    opt::Request change;
    change.main = {{u"brand_name"_s, u"Acmf"_s}};
    QVERIFY(!write(change, &r));
    m_inject = nullptr;
    QVERIFY2(r.code == u"write_failed"_s, qPrintable(r.code));
    QVERIFY(!tag->mute);
    newSession(*tag);
    QVERIFY2(write(change, &r), qPrintable(r.message));
}

// Gone, and again at the repeated login
void TestOpenPrintTag::lostAgainAtLogin()
{
    auto tag = fake::slix2();
    connectReader({tag});
    m_store->clearUid(Uid);
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(write(request, &r, u"P1"_s));
    for (const QString &code : {u"tag_lost"_s, u"no_tag"_s}) {
        newSession(*tag);
        tag->afi = 0x07;
        std::fill(tag->blocks[0].begin(), tag->blocks[0].end(), uint8_t(0)); // to be set up again
        QStringList sent;
        m_inject = [&](const QJsonObject &cmd) -> std::optional<QJsonObject> {
            const QString data = cmd.value(u"cmd"_s).toString() == u"field"_s ? u"field"_s : cmd.value(u"data"_s).toString();
            sent << data.left(4);
            const int afi = int(sent.indexOf(u"2700"_s));
            const bool atAfi = data == u"2700"_s && sent.count(u"2700"_s) == 1;
            const bool atLogin = data.startsWith(u"B304"_s) && afi >= 0 && sent.mid(afi).count(u"B304"_s) == 1;
            if (!atAfi && !atLogin)
                return std::nullopt;
            newSession(*tag);
            const QString error = atAfi ? u"tag_lost"_s : code;
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, error}, {u"message"_s, error}};
        };
        QVERIFY(!write(request, &r, u"P1"_s));
        m_inject = nullptr;
        QVERIFY2(!sent.isEmpty() && !r.warnings.isEmpty(), qPrintable(r.message + sent.join(u' ')));
        QCOMPARE(r.warnings.filter(u"Set AFI"_s).size(), 1);
        // One number, one password
        for (qsizetype i = 0; i < sent.size(); ++i)
            QVERIFY2(!sent[i].startsWith(u"B304"_s) || sent[i - 1].startsWith(u"B204"_s), qPrintable(sent.join(u' ')));
        QCOMPARE(sent.count(u"2700"_s), 1);
        QVERIFY2(sent.count(u"B304"_s) >= 3, qPrintable(sent.join(u' ')));
        QVERIFY(!tag->mute);
    }
}

// Invalid raw values stay on the read tag
void TestOpenPrintTag::invalidKeptOnReadTagOnly()
{
    auto tag = fake::slix2();
    connectReader({tag});
    QString error;
    QByteArray image = opt::initialize(opt::Layout{312, 4, 32, true, {}}, &error);
    QVERIFY(opt::writeArea(&image, opt::parseTag(image), opt::Region::Main, hex("bf08000b05ff"), &error));
    for (int i = 0; i < image.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    opt::Request request;
    request.main = {{u"material_class"_s, u"FFF"_s}, {u"brand_name"_s, QJsonValue::Null},
                    {u"min_print_temperature"_s, 200}};
    request.keepInvalid = {u"main.brand_name"_s};
    request.readUid = u"E004010800000000"_s; // another tag
    OpenPrintTagWrite::Result r;
    QVERIFY(write(request, &r));
    QVERIFY(!opt::find(opt::parseTag(memory(*tag, 79)).main.section, 11));
    QVERIFY(opt::writeArea(&image, opt::parseTag(image), opt::Region::Main, hex("bf08000b05ff"), &error));
    for (int i = 0; i < image.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    request.readUid = Uid;
    QCOMPARE(read().invalid, QStringList{u"main.brand_name"_s});
    QVERIFY(write(request, &r));
    QCOMPARE(opt::find(opt::parseTag(memory(*tag, 79)).main.section, 11)->value, hex("05"));
}

void TestOpenPrintTag::readerWithoutNfcV()
{
    for (const bool hasChip : {true, false}) {
        ReaderConnection conn;
        auto *device = new LoopbackDevice(&conn);
        conn.attachDevice(device);
        device->feed(R"({"status":"ready","fw":39,"proto":22,"readers":[)"
                     + QByteArray(hasChip ? R"({"chip":"MFRC522","ver":"92","rf":["14a"]})" : "") + "]}\n");
        device->takeWritten();
        TestAsker asker;
        PasswordStore store(std::make_unique<MemorySecretBackend>());
        QStringList log;
        const auto note = [&log](const QString &text) { log << text; };
        OpenPrintTagRead reading(&conn);
        connect(&reading, &OpenPrintTagRead::logMessage, this, note);
        QCOMPARE(reading.start(), !hasChip);
        if (hasChip) {
            QCOMPARE(reading.result().code, u"not_supported"_s);
            QCOMPARE(log, QStringList{reading.result().message});
        }
        if (!hasChip)
            continue; // the reader itself answers
        OpenPrintTagWrite writing(&conn, &store, &asker);
        connect(&writing, &OpenPrintTagWrite::logMessage, this, note);
        log.clear();
        QVERIFY(!writing.start(pla()));
        QCOMPARE(writing.result().code, u"not_supported"_s);
        QVERIFY(writing.result().message.contains(u"MFRC522"_s));
        QCOMPARE(log, QStringList{writing.result().message});
        QVERIFY(device->takeWritten().isEmpty());
        QVERIFY(!conn.isBusy() && !conn.processes()->isActive());
    }
}

// Values outside the limits go back raw
void TestOpenPrintTag::unchangedOutOfRange()
{
    auto tag = fake::slix2();
    connectReader({tag});
    QString error;
    QByteArray image = opt::initialize(opt::Layout{312, 4, 32, true, {}}, &error);
    QVERIFY(opt::writeArea(&image, opt::parseTag(image), opt::Region::Main, hex("bf0800181e1906d6ff"),
                           &error)); // filament_diameter 1750
    for (int i = 0; i < image.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    // Not accepted for writing: kept raw
    const OpenPrintTagRead::Result back = read();
    QVERIFY(!back.data.value(u"main"_s).toObject().contains(u"filament_diameter"_s));
    QCOMPARE(back.unknown.value(u"main"_s).toObject(), (QJsonObject{{u"181e"_s, u"1906d6"_s}}));
    opt::Request same;
    same.main = back.data.value(u"main"_s).toObject();
    same.main.insert(u"brand_name"_s, u"Acme"_s);
    same.unknownMain = back.unknown.value(u"main"_s).toObject();
    OpenPrintTagWrite::Result r;
    QVERIFY2(write(same, &r), qPrintable(r.message));
    QCOMPARE(opt::find(opt::parseTag(memory(*tag, 79)).main.section, 30)->value, hex("1906d6"));
    opt::Request other;
    other.main = {{u"filament_diameter"_s, 2000}};
    QVERIFY(!write(other, &r));
    QVERIFY(r.message.contains(u"outside"_s));
    other.main = {{u"filament_diameter"_s, 1.75}};
    QVERIFY(write(other, &r));
}

void TestOpenPrintTag::analysis()
{
    auto tag = fake::slix2();
    connectReader({tag});
    opt::Request request = pla();
    request.protection = TagProtection::Password;
    OpenPrintTagWrite::Result r;
    QVERIFY(write(request, &r, u"P1"_s));
    const int others = tag->others;
    TagAnalyzer analyzer(m_conn.get(), nullptr);
    QString error;
    QVERIFY(analyzer.start(&error));
    answer();
    QCOMPARE(tag->others, others); // GET NXP SYSTEM INFORMATION only
    const taganalysis::Report &report = analyzer.report();
    QCOMPARE(report.content, taganalysis::Content::OpenPrintTag);
    QCOMPARE(report.contentDetail, u"PLA, Acme, PLA Red, #ff0000"_s);
    QVERIFY(report.type5.nxp.valid);
    QVERIFY(report.type5.multiple);
    const QJsonObject pages = tagreport::type5Json(report).toObject().value(u"page_protection"_s).toObject();
    QCOMPARE(pages, (QJsonObject{{u"pointer"_s, 69}, {u"conditions"_s, u"02"_s}, {u"locked"_s, false}}));
    QVERIFY(taganalysis::describe(report).join(u'\n').contains(u"blocks 0–68: writing needs a password"_s));
    const QList<tagid::ModeFit> modes = tagid::modes(report.identity);
    const auto fit = std::find_if(modes.begin(), modes.end(),
                                  [](const tagid::ModeFit &m) { return m.mode == tagid::Mode::OpenPrintTag; });
    QVERIFY(fit != modes.end() && fit->possible);
}

QTEST_GUILESS_MAIN(TestOpenPrintTag)
#include "tst_openprinttag.moc"

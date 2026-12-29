#include "fakearchive.h"

#include <OscBambuTree.h>
#include <OscMakers.h>
#include <OscTigerSource.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;
namespace db = osc::tigerdb;
namespace makers = osc::makers;
using osc::bambu::DumpTree;

namespace {

QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Files of a project in memory
class MemoryFiles : public osc::Files
{
public:
    QMap<QByteArray, QByteArray> files; // by path
    QByteArray unreadable;              // this file or folder
    std::string when = "2026-01-02T03:04:05Z";
    std::size_t piece = 100;
    mutable int reads = 0;

    MemoryFiles() = default;
    explicit MemoryFiles(const QString &dir) : files(FakeArchive(dir).files) {}

    const std::string &date() const override { return when; }
    // Python's order, as originals::Reader
    const std::vector<std::string> &folders() const override
    {
        QByteArrayList all;
        for (auto it = files.keyBegin(); it != files.keyEnd(); ++it)
            all += it->first(std::max<qsizetype>(0, it->lastIndexOf('/'))).replace('/', '\0');
        std::sort(all.begin(), all.end());
        all.erase(std::unique(all.begin(), all.end()), all.end());
        m_folders.clear();
        for (QByteArray &folder : all)
            m_folders.push_back(folder.replace('\0', '/').toStdString());
        return m_folders;
    }
    bool each(std::string_view folder, const Take &take) const override
    {
        ++reads;
        const QByteArray start = QByteArray(folder.data(), qsizetype(folder.size())) + '/';
        if (start == unreadable + '/')
            return false;
        for (auto it = files.begin(); it != files.end(); ++it) {
            std::string content = it->toStdString();
            if (it.key().startsWith(start) && !it.key().mid(start.size()).contains('/')
                && !take(it.key().mid(start.size()).toStdString(), &content))
                break;
        }
        return true;
    }
    bool read(std::string_view path, const Piece &take) const override
    {
        ++reads;
        const auto file = files.find(QByteArray(path.data(), qsizetype(path.size())));
        if (file == files.end() || file.key() == unreadable)
            return false;
        for (std::size_t at = 0; at < std::size_t(file->size()); at += piece) {
            // Own memory: reading past it shows
            const QByteArray part = file->mid(qsizetype(at), qsizetype(piece));
            if (!take(part.constData(), std::size_t(part.size())))
                break;
        }
        return true;
    }

private:
    mutable std::vector<std::string> m_folders;
};

// ---- Makers

// As in tests/projects/expected
QJsonObject shown(const makers::Maker &maker)
{
    QJsonArray materials, colors;
    for (const std::string &m : maker.materials)
        materials.append(QString::fromStdString(m));
    for (const makers::Product &p : maker.products) {
        QJsonObject c{{u"name"_s, QString::fromStdString(p.name)}, {u"material"_s, QString::fromStdString(p.material)},
                      {u"hex"_s, QString::fromStdString(p.hex)}};
        if (p.maxTemp)
            c[u"temp"_s] = QJsonArray{p.minTemp, p.maxTemp};
        if (p.maxBed)
            c[u"bed_temp"_s] = QJsonArray{p.minBed, p.maxBed};
        if (p.density != 0)
            c[u"density"_s] = p.density;
        QJsonArray weights, diameters;
        for (const int w : p.weights)
            weights.append(w);
        for (const double d : p.diameters)
            diameters.append(d);
        QJsonObject spools;
        for (const auto &s : p.spools)
            spools[QString::number(s.first)] = s.second;
        if (!weights.isEmpty())
            c[u"weights"_s] = weights;
        if (!diameters.isEmpty())
            c[u"diameters"_s] = diameters;
        if (!spools.isEmpty())
            c[u"spool_weights"_s] = spools;
        colors.append(c);
    }
    return {{u"name"_s, QString::fromStdString(maker.name)}, {u"materials"_s, materials}, {u"colors"_s, colors}};
}

makers::List::Step finish(makers::List *list)
{
    makers::List::Step step;
    do {
        step = list->step();
    } while (step == makers::List::Step::More);
    return step;
}

QStringList names(const makers::List &list)
{
    QStringList out;
    for (const std::string &name : list.names())
        out += QString::fromStdString(name);
    return out;
}

// Of one maker; empty: failed
QJsonObject opened(makers::List *list, qsizetype index)
{
    list->open(std::size_t(index));
    return finish(list) == makers::List::Step::Done ? shown(list->maker()) : QJsonObject();
}

QByteArray spoolman(const char *maker, const char *color, const char *more = "")
{
    return QByteArray(R"({"manufacturer": ")") + maker + R"(", "filaments": [{"name": "{color_name}", "material": "PLA", "weights": [{"weight": 1000}],)"
           + more + R"( "diameters": [1.75], "colors": [{"name": ")" + color + R"(", "hex": "010203"}]}]})";
}

// All products, or "failed"
QStringList products(makers::Source source, const MemoryFiles &files)
{
    makers::List list(source, files);
    QStringList out;
    if (finish(&list) != makers::List::Step::Done)
        return {u"failed"_s};
    for (std::size_t i = 0; i < list.names().size(); ++i) {
        list.open(i);
        if (finish(&list) != makers::List::Step::Done)
            return {u"failed"_s};
        for (const makers::Product &p : list.maker().products)
            out += QString::fromStdString(list.maker().name + ' ' + p.name);
    }
    return out;
}

// The first one of one maker
QJsonObject firstOf(makers::Source source, const QMap<QByteArray, QByteArray> &project)
{
    MemoryFiles files;
    files.files = project;
    makers::List list(source, files);
    return finish(&list) == makers::List::Step::Done && !list.names().empty() ? opened(&list, 0)[u"colors"][0].toObject() : QJsonObject();
}

// SpoolmanDB: "Black" in each of these blocks
QJsonObject fromBlocks(const QByteArrayList &blocks)
{
    QByteArrayList filaments;
    for (const QByteArray &block : blocks)
        filaments << R"({"name": "{color_name}", "material": "PLA", "colors": [{"name": "Black", "hex": "000000"}], )" + block + '}';
    return firstOf(makers::Source::SpoolmanDb,
                   {{"filaments/a.json", R"({"manufacturer": "One", "filaments": [)" + filaments.join(',') + "]}"}});
}

// OpenPrintTag: a material and its packages
QJsonObject fromYaml(const QByteArray &material, const QByteArrayList &packages = {})
{
    QMap<QByteArray, QByteArray> files{
        {"data/brands/one.yaml", "slug: one\nname: One\n"},
        {"data/material-containers/spool.yaml", "slug: spool\nempty_weight: 45.5\n"},
        {"data/material-containers/other.yaml", "slug: other\nempty_weight: 50\n"},
        {"data/material-containers/unknown.yaml", "slug: unknown\n"},
        {"data/materials/one/a.yaml", "slug: a\nbrand:\n  slug: one\nclass: FFF\ntype: PLA\nname: Red\n" + material}};
    for (const QByteArray &package : packages)
        files["data/material-packages/one/" + QByteArray::number(files.size()) + ".yaml"] = "class: FFF\nmaterial:\n  slug: a\n" + package;
    return firstOf(makers::Source::OpenPrintTag, files);
}

// ---- TigerTag

const QString TigerFolder = QStringLiteral(TIGERTAG_VECTORS);

// Valid; one value may be changed or missing
QByteArray product(const QByteArray &name = {}, const QByteArray &value = {})
{
    QList<std::pair<QByteArray, QByteArray>> outer{{"id", "7"}, {"series", "\"S\""}, {"name", "\"N\""}, {"sku", "\"K\""}, {"measure", "\"1 kg\""}},
        data{{"id_type", "142"}, {"id_material", "100"}, {"id_aspect1", "104"}, {"id_aspect2", "null"}, {"data1", "56"}, {"data2", "200"},
             {"data3", "230"}, {"data4", "50"}, {"data5", "6"}, {"data6", "50"}, {"data7", "60"}, {"color_r", "1"}, {"color_g", "2"},
             {"color_b", "3"}, {"color_a", "255"}};
    const auto text = [&](const QList<std::pair<QByteArray, QByteArray>> &list) {
        QByteArray out;
        for (const auto &member : list) {
            const QByteArray used = member.first == name ? value : member.second;
            if (!used.isEmpty())
                out += (out.isEmpty() ? "\"" : ", \"") + member.first + "\": " + used;
        }
        return out;
    };
    return "{" + text(outer) + ", \"RFID_Data\": {" + text(data) + "}}";
}

// As in tests/tigertag/expected, by tabs
QByteArray lineOf(const db::Product &p)
{
    const osc::tiger::Data &d = p.data;
    const auto color = [](const osc::tiger::Rgb &c) { return QByteArray(reinterpret_cast<const char *>(c.data()), 3).toHex().toUpper(); };
    const auto extra = [&color](const osc::tiger::Rgb &c) { return c == osc::tiger::Rgb{} ? QByteArray() : color(c); };
    QByteArrayList fields{QByteArray::number(p.id), QByteArray::fromStdString(p.series), QByteArray::fromStdString(p.name),
                          QByteArray::fromStdString(p.sku)};
    for (const std::uint32_t n : {std::uint32_t(d.material), std::uint32_t(d.aspect1), std::uint32_t(d.aspect2), std::uint32_t(d.diameter),
                                  d.measure, std::uint32_t(d.nozzleMin), std::uint32_t(d.nozzleMax), std::uint32_t(d.dryTemp),
                                  std::uint32_t(d.dryTime), std::uint32_t(d.bedMin), std::uint32_t(d.bedMax)})
        fields << QByteArray::number(n);
    fields << color(d.color) << QByteArray::number(d.alpha) << extra(d.color2) << extra(d.color3);
    return fields.join('\t') + '\n';
}

struct Read
{
    QByteArray lines;
    bool isComplete = false;
};

Read readProducts(const QByteArray &json, qsizetype piece)
{
    Read out;
    db::ProductReader reader(1, [&out](const db::Product &p) {
        out.lines += lineOf(p);
        return true;
    });
    for (qsizetype at = 0; at < json.size(); at += piece) {
        const QByteArray part = json.mid(at, piece);
        if (!reader.feed(part.constData(), std::size_t(part.size())))
            break;
    }
    out.isComplete = reader.isComplete();
    return out;
}

// ---- Bambu Lab

QByteArray dump(const QByteArray &uid, qsizetype size = 1024)
{
    return QByteArray::fromHex(uid).leftJustified(size, 'x', true);
}

DumpTree::Step finish(DumpTree *tree)
{
    DumpTree::Step step;
    do {
        step = tree->step();
    } while (step == DumpTree::Step::More);
    return step;
}

QStringList shown(const DumpTree &tree)
{
    QStringList out;
    for (const DumpTree::Node &m : tree.materials()) {
        for (std::uint32_t t = m.first; t < m.first + m.count; ++t) {
            const DumpTree::Node &type = tree.types()[t];
            for (std::uint32_t c = type.first; c < type.first + type.count; ++c) {
                const DumpTree::Node &color = tree.colors()[c];
                QStringList uids;
                for (std::uint32_t u = color.first; u < color.first + color.count; ++u)
                    uids += QString::fromStdString(tree.uid(u));
                out += QString::fromUtf8(tree.name(m)) + u" > "_s + QString::fromUtf8(tree.name(type)) + u" > "_s
                       + QString::fromUtf8(tree.name(color)) + u": "_s + uids.join(u' ');
            }
        }
    }
    return out;
}

} // namespace

class TestOriginalsUse : public QObject
{
    Q_OBJECT

private slots:
    void makersAsExpected_data();
    void makersAsExpected();
    void makersOfOpenSpool();
    void makersOfOpenPrintTag();
    void makersInSteps();
    void makersDamaged();
    void makersDamagedFile_data();
    void makersDamagedFile();
    void makersTooLarge();
    void openSpoolValues();
    void openPrintTagColors_data();
    void openPrintTagColors();
    void openPrintTagSameName();
    void openPrintTagTemperatures_data();
    void openPrintTagTemperatures();
    void openPrintTagPackages();
    void tigerTables();
    void tigerTablesSkipRows();
    void tigerTablesRefused_data();
    void tigerTablesRefused();
    void tigerProducts();
    void tigerPieces();
    void tigerFields_data();
    void tigerFields();
    void tigerDamaged_data();
    void tigerDamaged();
    void tigerStops();
    void bambuTree();
    void bambuDoubles();
    void bambuDamaged();
    void bambuManyFolders();
};

void TestOriginalsUse::makersAsExpected_data()
{
    QTest::addColumn<makers::Source>("source");
    QTest::addColumn<QString>("folder");
    QTest::addColumn<QString>("expected");
    QTest::newRow("SpoolmanDB") << makers::Source::SpoolmanDb << u"/spoolmandb"_s << u"/expected/spoolmandb.json"_s;
    QTest::newRow("OpenPrintTag") << makers::Source::OpenPrintTag << u"/openprinttagdb"_s << u"/expected/openprinttagdb.json"_s;
    QTest::newRow("SpoolmanDB, one maker") << makers::Source::SpoolmanDb << u"/../spoolmandb/source"_s << u"/../spoolmandb/expected.json"_s;
}

void TestOriginalsUse::makersAsExpected()
{
    QFETCH(makers::Source, source);
    QFETCH(QString, folder);
    QFETCH(QString, expected);
    const QJsonArray want = QJsonDocument::fromJson(contents(QStringLiteral(PROJECT_VECTORS) + expected)).array();
    QVERIFY(!want.isEmpty());
    MemoryFiles files(QStringLiteral(PROJECT_VECTORS) + folder);
    makers::List list(source, files);
    QCOMPARE(finish(&list), makers::List::Step::Done);
    QCOMPARE(list.names().size(), std::size_t(want.size()));
    for (qsizetype i = want.size() - 1; i >= 0; --i) { // any order
        QCOMPARE(QString::fromStdString(list.names()[std::size_t(i)]), want[i][u"name"].toString());
        QCOMPARE(opened(&list, i), want[i].toObject());
    }
}

void TestOriginalsUse::makersOfOpenSpool()
{
    MemoryFiles files;
    files.files = {{"filaments/a.json", spoolman("Made Up", "Red")},
                   {"filaments/b.json", spoolman("made up 2", "Blue")},
                   {"filaments/c.json", spoolman("Made Up", "Green")},
                   {"filaments/d.json", R"({"filaments": [], "manufacturer": "Last key"})"},
                   {"filaments/e.json", R"({"manufacturer": "Q \"x\" \u00e9", "filaments": []})"},
                   {"filaments/f.json", R"({"filaments": []})"},
                   {"filaments/g.txt", spoolman("Not JSON", "Red")},
                   {"materials.json", spoolman("Elsewhere", "Red")}};
    makers::List list(makers::Source::SpoolmanDb, files);
    QCOMPARE(finish(&list), makers::List::Step::Done);
    QCOMPARE(names(list), (QStringList{u"Last key"_s, u"Made Up"_s, u"made up 2"_s, u"Q \"x\" é"_s, u"Unknown"_s}));
    // Both files of one maker, no other file
    files.reads = 0;
    const QJsonObject maker = opened(&list, 1);
    QCOMPARE(files.reads, 2);
    QCOMPARE(maker[u"colors"].toArray().size(), 2);
    QCOMPARE(maker[u"colors"][0][u"name"].toString(), u"Green"_s);
    QCOMPARE(maker[u"colors"][1][u"name"].toString(), u"Red"_s);
    // Nothing to choose from
    QCOMPARE(opened(&list, 0)[u"colors"].toArray(), QJsonArray());
}

void TestOriginalsUse::makersOfOpenPrintTag()
{
    const auto material = [](const char *brand, const char *slug, const char *name, const char *more = "") {
        return QByteArray("slug: ") + slug + "\nbrand:\n  slug: " + brand + "\nclass: FFF\ntype: PLA\nname: " + name + '\n' + more;
    };
    const auto package = [](const char *slug, const char *material, int grams) {
        return QByteArray("slug: ") + slug + "\nclass: FFF\nmaterial:\n  slug: " + material + "\nnominal_netto_full_weight: "
               + QByteArray::number(grams) + '\n';
    };
    MemoryFiles files;
    files.files = {{"data/brands/one.yaml", "slug: one\nname: One\n"},
                   {"data/brands/two.yaml", "slug: two\nname: Two\n"},
                   {"data/brands/resin.yaml", "slug: resin\nname: Resin only\n"},
                   {"data/brands/none.yaml", "slug: none\nname: Without materials\n"},
                   {"data/materials/one/a.yaml", material("one", "one-a", "Red")},
                   {"data/materials/two/a.yaml", "slug: two-0\nbrand:\n  slug: two\nclass: SLA\nname: Resin\ntype: PLA\n"},
                   {"data/materials/two/b.yaml", material("two", "two-a", "Blue")},
                   {"data/materials/resin/a.yaml", "slug: r\nbrand:\n  slug: resin\nclass: SLA\nname: Resin\ntype: PLA\n"},
                   {"data/material-packages/one/p.yaml", package("p", "one-a", 1000)},
                   {"data/material-packages/two/p.yaml", package("q", "two-a", 750)},
                   // Against the project's rules: not looked for
                   {"data/material-packages/two/x.yaml", package("x", "one-a", 500)},
                   // Named after no brand with materials
                   {"data/material-packages/0123/p.yaml", package("r", "one-a", 250)}};
    makers::List list(makers::Source::OpenPrintTag, files);
    QCOMPARE(finish(&list), makers::List::Step::Done);
    QCOMPARE(names(list), (QStringList{u"One"_s, u"Two"_s}));
    QCOMPARE(opened(&list, 0)[u"colors"][0][u"weights"].toArray(), (QJsonArray{250, 1000}));
    QCOMPARE(opened(&list, 1)[u"colors"][0][u"weights"].toArray(), (QJsonArray{750}));
    // Folders of another brand are not needed
    for (const char *folder : {"data/material-packages/one", "data/materials/one"}) {
        files.unreadable = folder;
        QCOMPARE(opened(&list, 1)[u"colors"].toArray().size(), 1);
    }
    list.open(0);
    QCOMPARE(finish(&list), makers::List::Step::Failed);
    QCOMPARE(list.step(), makers::List::Step::Failed);
    QVERIFY(list.maker().products.empty());
    // Any other afterwards
    QCOMPARE(opened(&list, 1)[u"colors"].toArray().size(), 1);
}

// Never more than one folder in a step
void TestOriginalsUse::makersInSteps()
{
    MemoryFiles files;
    files.files = {{"data/brands/one.yaml", "slug: one\nname: One\n"}};
    for (int i = 0; i < 300; ++i) {
        const QByteArray number = QByteArray::number(i).rightJustified(3, '0');
        files.files["data/materials/one/m" + number + ".yaml"] = "slug: m" + number + "\nbrand:\n  slug: one\nclass: FFF\ntype: PLA\nname: Colour "
                                                                 + number + "\nurl: " + QByteArray(300, 'x') + '\n';
    }
    makers::List list(makers::Source::OpenPrintTag, files);
    QCOMPARE(finish(&list), makers::List::Step::Done);
    list.open(0);
    int steps = 0;
    makers::List::Step step;
    do {
        files.reads = 0;
        step = list.step();
        QVERIFY(files.reads <= 1);
        ++steps;
    } while (step == makers::List::Step::More);
    QCOMPARE(step, makers::List::Step::Done);
    QVERIFY(steps > 20);
    QCOMPARE(list.maker().products.size(), std::size_t(300));
    QCOMPARE(list.maker().products.front().name, std::string("Colour 000"));
    QCOMPARE(list.maker().products.back().name, std::string("Colour 299"));
    // Another one before the end
    list.open(0);
    for (int i = 0; i < 5; ++i)
        QCOMPARE(list.step(), makers::List::Step::More);
    QCOMPARE(opened(&list, 0)[u"colors"].toArray().size(), 300);
}

void TestOriginalsUse::makersDamaged()
{
    MemoryFiles none;
    for (const makers::Source source : {makers::Source::SpoolmanDb, makers::Source::OpenPrintTag}) {
        makers::List list(source, none);
        QCOMPARE(finish(&list), makers::List::Step::Done);
        QVERIFY(list.names().empty());
    }
    // Only the damaged file is missing
    MemoryFiles files;
    files.files = {{"filaments/a.json", spoolman("One", "Red")},
                   {"filaments/b.json", spoolman("One", "Blue").chopped(20)},
                   {"filaments/c.json", "\xFF"},
                   {"filaments/d.json", R"({"manufacturer": 5, "filaments": []})"},
                   {"filaments/e.json", R"({"manufacturer": "cut)"},
                   {"filaments/f.json", ""},
                   {"filaments/g.json", spoolman("Two", "Red").replace("}]}]", R"(}, {"name": "Blue", "hex": 5}]}])")}};
    makers::List list(makers::Source::SpoolmanDb, files);
    QCOMPARE(finish(&list), makers::List::Step::Done);
    QCOMPARE(names(list), (QStringList{u"One"_s, u"Two"_s}));
    QCOMPARE(opened(&list, 0)[u"colors"].toArray().size(), 1);
    // Those before the damage stay
    QCOMPARE(opened(&list, 1)[u"colors"].toArray(),
             (QJsonArray{QJsonObject{{u"name"_s, u"Red"_s}, {u"material"_s, u"PLA"_s}, {u"hex"_s, u"010203"_s},
                                     {u"weights"_s, QJsonArray{1000}}, {u"diameters"_s, QJsonArray{1.75}}}}));
    files.unreadable = "filaments/a.json";
    list.open(0);
    QCOMPARE(finish(&list), makers::List::Step::Failed);
    files.unreadable = "filaments";
    makers::List again(makers::Source::SpoolmanDb, files);
    QCOMPARE(finish(&again), makers::List::Step::Failed);
    QVERIFY(again.names().empty());
}

void TestOriginalsUse::makersDamagedFile_data()
{
    using Source = makers::Source;
    QTest::addColumn<Source>("source");
    QTest::addColumn<QByteArray>("path");
    QTest::addColumn<QByteArray>("content"); // empty: the folder is missing
    QTest::addColumn<QStringList>("left");
    const QStringList red{u"One Red"_s};
    const auto json = [&](const char *name, const QByteArray &content) {
        QTest::newRow(name) << Source::SpoolmanDb << QByteArray("filaments/b.json") << content << red;
    };
    const QByteArray blue = spoolman("One", "Blue");
    const auto with = [&blue](const char *from, const QByteArray &to) { return QByteArray(blue).replace(from, to); };
    json("a list", '[' + blue + ']');
    json("without filaments", with("\"filaments\"", "\"other\""));
    json("filaments no list", with("\"filaments\": [", "\"filaments\": {}, \"other\": ["));
    json("maker a number", with("\"One\"", "5"));
    json("material a number", with("\"PLA\"", "5"));
    json("colors no list", with("\"colors\": [", "\"colors\": 5, \"other\": ["));
    json("colors null", with("\"colors\": [", "\"colors\": null, \"other\": ["));
    json("weights no list", with("\"weights\": [", "\"weights\": 5, \"other\": ["));
    json("no UTF-8", with("Blue", "\xFF"));
    json("too many values", with("\"filaments\"", "\"a\": [" + QByteArray("0,").repeated(60000) + "0], \"filaments\""));
    const QByteArray one = "slug: b\nbrand:\n  slug: one\nclass: FFF\ntype: PLA\nname: Blue\n";
    const auto yaml = [&](const char *name, const char *path, const QByteArray &content, const QStringList &left) {
        QTest::newRow(name) << Source::OpenPrintTag << QByteArray(path) << content << left;
    };
    const char *const material = "data/materials/one/b.yaml", *const brand = "data/brands/b.yaml";
    yaml("a material more", material, one, {u"One Blue"_s, u"One Red"_s});
    yaml("material no YAML", material, one + "[: broken\n", red);
    yaml("material a list", material, "- a\n", red);
    yaml("material with too many lines", material, one + "a:\n" + QByteArray("- a\n").repeated(60000), red);
    yaml("no type", material, QByteArray(one).replace("type: PLA", "type:\nabbreviation: ''"), red);
    yaml("blank name", material, QByteArray(one).replace("Blue", "' '"), red);
    yaml("name a number", material, QByteArray(one).replace("Blue", "5"), red);
    yaml("brand unknown", material, QByteArray(one).replace("slug: one", "slug: none"), red);
    yaml("brand a text", material, QByteArray(one).replace("brand:\n  slug: one", "brand: one"), red);
    yaml("brand no YAML", brand, "slug: one\nname: b: c\n", red);
    yaml("no brands", "data/brands/", {}, {});
    yaml("no materials", "data/materials/", {}, {});
}

// Only its own products are missing
void TestOriginalsUse::makersDamagedFile()
{
    QFETCH(makers::Source, source);
    QFETCH(QByteArray, path);
    QFETCH(QByteArray, content);
    QFETCH(QStringList, left);
    MemoryFiles files;
    files.files = {{"filaments/a.json", spoolman("One", "Red")},
                   {"data/brands/one.yaml", "slug: one\nname: One\n"},
                   {"data/materials/one/a.yaml", "slug: a\nbrand:\n  slug: one\nclass: FFF\ntype: PLA\nname: Red\n"}};
    if (content.isEmpty())
        files.files.removeIf([&path](auto it) { return it.key().startsWith(path); });
    else
        files.files[path] = content;
    QCOMPARE(products(source, files), left);
}

// More than a display can hold
void TestOriginalsUse::makersTooLarge()
{
    MemoryFiles files;
    files.piece = 100000;
    files.files = {{"filaments/a.json", spoolman("One", "Red")}, {"filaments/b.json", spoolman("Two", "Blue")}};
    QCOMPARE(products(makers::Source::SpoolmanDb, files), (QStringList{u"One Red"_s, u"Two Blue"_s}));
    files.files["filaments/b.json"] += QByteArray(5 * 1024 * 1024, ' ');
    QCOMPARE(products(makers::Source::SpoolmanDb, files), QStringList{u"failed"_s});
    makers::List list(makers::Source::SpoolmanDb, files);
    QCOMPARE(finish(&list), makers::List::Step::Done);
    QCOMPARE(opened(&list, 0)[u"colors"].toArray().size(), 1);
}

void TestOriginalsUse::openSpoolValues()
{
    const auto value = [](const char *key, const QByteArrayList &blocks) -> QJsonValue { return fromBlocks(blocks).value(QLatin1StringView(key)); };
    const QByteArray one = R"("density": 1.24, "bed_temp": 60, "weights": [{"weight": 1000, "spool_weight": 230}, {"weight": 250}])";
    QCOMPARE(value("density", {one}).toDouble(), 1.24);
    QCOMPARE(value("bed_temp", {one}).toArray(), (QJsonArray{60, 60}));
    QCOMPARE(value("spool_weights", {one}).toObject(), (QJsonObject{{u"1000"_s, 230}}));
    // A range counts more; 0 is none
    QCOMPARE(value("bed_temp", {one + R"(, "bed_temp_range": [65, 55])"}).toArray(), (QJsonArray{55, 65}));
    QCOMPARE(value("bed_temp", {one + R"(, "bed_temp_range": [0, 65])"}).toArray(), (QJsonArray{60, 60}));
    QVERIFY(value("bed_temp", {R"("bed_temp_range": [0, 65], "bed_temp": 0)"}).isUndefined());
    QVERIFY(value("temp", {R"("extruder_temp_range": [0, 220])"}).isUndefined());
    // One weight, two spools: which is right?
    QCOMPARE(value("spool_weights", {R"("weights": [{"weight": 1000, "spool_weight": 127}, {"weight": 1000, "spool_weight": 100},
                                                    {"weight": 250, "spool_weight": 168.7}])"}).toObject(),
             (QJsonObject{{u"250"_s, 168.7}}));
    // Several blocks: together, or left out
    const QByteArray other = R"("density": 1.27, "bed_temp": 70, "weights": [{"weight": 1000, "spool_weight": 180}, {"weight": 500}])";
    QCOMPARE(value("weights", {one, other}).toArray(), (QJsonArray{250, 500, 1000}));
    for (const char *key : {"density", "bed_temp", "spool_weights"})
        QVERIFY2(value(key, {one, other}).isUndefined(), key);
    // Unusable ones
    const QJsonObject plain{{u"name"_s, u"Black"_s}, {u"material"_s, u"PLA"_s}, {u"hex"_s, u"000000"_s}};
    for (const char *bad : {R"("density": 0)", R"("density": "1.2")", R"("density": -1)", R"("bed_temp": true)", R"("bed_temp": "60")",
                            R"("extruder_temp": -5)", R"("weights": [{"weight": 0}])", R"("weights": [{"weight": "1000"}])", R"("weights": [{}])",
                            R"("diameters": ["1.75", 0, null])"})
        QCOMPARE(fromBlocks({bad}), plain);
    QCOMPARE(value("weights", {R"("weights": [{"weight": 1000, "spool_weight": "x"}])"}).toArray(), QJsonArray{1000});
    QVERIFY(value("spool_weights", {R"("weights": [{"weight": 1000, "spool_weight": "x"}])"}).isUndefined());
    // Materials: most variants first, then by name
    const auto block = [](const char *material, const char *name, const char *weights) {
        return QByteArray(R"({"name": ")") + name + R"(", "material": ")" + material + R"(", "weights": [)" + weights
               + R"(], "diameters": [1.75], "colors": [{"name": "Red"}]})";
    };
    MemoryFiles files;
    const char *const two = R"({"weight": 500}, {"weight": 1000})";
    files.files["filaments/a.json"] = R"({"manufacturer": "One", "filaments": [)"
                                      + QByteArrayList{block("ABS", "x", R"({"weight": 1000})"), block("PETG", "x", two), block("asa", "x", two),
                                                       block("PLA", "x", two), block("PLA", "y", R"({"weight": 250})"),
                                                       block("ABS", "", two), block("ABS", " ", two)}.join(',') // no products
                                      + "]}";
    makers::List list(makers::Source::SpoolmanDb, files);
    QCOMPARE(finish(&list), makers::List::Step::Done);
    QCOMPARE(opened(&list, 0)[u"materials"].toArray(), (QJsonArray{u"PLA"_s, u"asa"_s, u"PETG"_s, u"ABS"_s}));
}

void TestOriginalsUse::openPrintTagColors_data()
{
    QTest::addColumn<QByteArray>("code"); // as in the file
    QTest::addColumn<QString>("hex");
    const auto row = [](const char *code, const char *hex) { QTest::newRow(code) << QByteArray(code) << QString::fromLatin1(hex); };
    row("'#292824ff'", "292824");
    row("'#292824'", "292824");
    row("'#ABCDEF80'", "ABCDEF80");
    row("'#abcdef80'", "ABCDEF80");
    row("'#00000000'", "00000000"); // transparent, not black
    row("292824ff", "");
    row("'#29282'", "");
    row("'#2928241'", "");
    row("'#gg2824ff'", "");
    row("5", "");
    row("''", "");
    row("", "");
}

void TestOriginalsUse::openPrintTagColors()
{
    QFETCH(QByteArray, code);
    QFETCH(QString, hex);
    QCOMPARE(fromYaml("primary_color:\n  color_rgba: " + code + '\n')[u"hex"].toString(u"none"_s), hex);
    QCOMPARE(fromYaml("primary_color: " + code + '\n')[u"hex"].toString(u"none"_s), QString()); // not there
}

// One product twice: only a color both have
void TestOriginalsUse::openPrintTagSameName()
{
    const auto material = [](const char *slug, const char *color) {
        return QByteArray("slug: ") + slug + "\nbrand:\n  slug: one\nclass: FFF\ntype: PLA\nname: Red\n" + color;
    };
    const char *const red = "primary_color:\n  color_rgba: '#FF0000FF'\n", *const blue = "primary_color:\n  color_rgba: '#0000FFFF'\n";
    const auto hexOf = [&](const char *first, const char *second) {
        MemoryFiles files;
        files.files = {{"data/brands/one.yaml", "slug: one\nname: One\n"},
                       {"data/materials/one/a.yaml", material("a", first)},
                       {"data/materials/one/b.yaml", material("b", second)}};
        makers::List list(makers::Source::OpenPrintTag, files);
        const QJsonArray colors = finish(&list) == makers::List::Step::Done ? opened(&list, 0)[u"colors"].toArray() : QJsonArray();
        return colors.size() == 1 ? colors[0][u"hex"].toString() : u"%1 products"_s.arg(colors.size());
    };
    QCOMPARE(hexOf(red, red), u"FF0000"_s);
    QCOMPARE(hexOf(red, blue), QString());
    QCOMPARE(hexOf(red, ""), QString());
    QCOMPARE(hexOf("", red), QString());
}

void TestOriginalsUse::openPrintTagTemperatures_data()
{
    QTest::addColumn<QByteArray>("low"); // empty: missing
    QTest::addColumn<QByteArray>("high");
    QTest::addColumn<QJsonArray>("nozzle"); // empty: none
    QTest::addColumn<QJsonArray>("bed");
    const auto row = [](const char *low, const char *high, const QJsonArray &nozzle, const QJsonArray &bed) {
        QTest::addRow("%s to %s", low, high) << QByteArray(low) << QByteArray(high) << nozzle << bed;
    };
    row("200", "220", {200, 220}, {200, 220});
    row("60", "60", {60, 60}, {60, 60});
    row("", "110", {}, {0, 110});
    row("0", "60", {}, {0, 60});
    row("60", "", {}, {});
    row("0", "0", {}, {});
    row("360", "290", {}, {});
    row("'200'", "'220'", {}, {});
    row("true", "220", {}, {0, 220});
    row("-5", "60", {}, {});
}

void TestOriginalsUse::openPrintTagTemperatures()
{
    QFETCH(QByteArray, low);
    QFETCH(QByteArray, high);
    QFETCH(QJsonArray, nozzle);
    QFETCH(QJsonArray, bed);
    QByteArray properties = "properties:\n  density: 1.24\n";
    for (const char *kind : {"print", "bed"}) {
        for (const auto &[end, value] : {std::pair("min", low), std::pair("max", high)})
            properties += value.isEmpty() ? QByteArray() : QByteArray("  ") + end + '_' + kind + "_temperature: " + value + '\n';
    }
    const QJsonObject got = fromYaml(properties);
    QCOMPARE(got[u"density"].toDouble(), 1.24);
    QCOMPARE(got[u"temp"].toArray(), nozzle);
    QCOMPARE(got[u"bed_temp"].toArray(), bed);
}

void TestOriginalsUse::openPrintTagPackages()
{
    const auto package = [](const char *weight, const char *diameter, const char *spool = "spool") {
        return QByteArray("container:\n  slug: ") + spool + "\nnominal_netto_full_weight: " + weight + "\nfilament_diameter: " + diameter
               + '\n';
    };
    const auto value = [](const char *key, const QByteArrayList &packages) -> QJsonValue {
        return fromYaml({}, packages).value(QLatin1StringView(key));
    };
    QCOMPARE(value("weights", {package("1000", "1.75")}).toArray(), QJsonArray{1000});
    QCOMPARE(value("diameters", {package("1000", "1.75")}).toArray(), QJsonArray{1.75});
    for (const char *weight : {"0", "'1000'", "-1", ""})
        QVERIFY2(value("weights", {package(weight, "1.75")}).isUndefined(), weight);
    for (const char *diameter : {"1750", "0", "'1.75'", "-1.75", ""}) {
        QVERIFY2(value("diameters", {package("1000", diameter)}).isUndefined(), diameter);
        QCOMPARE(value("weights", {package("1000", diameter)}).toArray(), QJsonArray{1000});
    }
    // Unknown spool: says nothing against the other
    const QByteArrayList spools{package("1000", "1.75"), package("1000", "1.75", "unknown"), package("1000", "1.75", "none")};
    QCOMPARE(value("spool_weights", spools).toObject(), (QJsonObject{{u"1000"_s, 45.5}}));
    QVERIFY(value("spool_weights", spools + QByteArrayList{package("1000", "1.75", "other")}).isUndefined());
    // Neither density nor properties are needed
    for (const char *material : {"", "properties: none\n", "properties:\n  density: 0\n", "properties:\n  density: '1.2'\n"})
        QCOMPARE(fromYaml(material), (QJsonObject{{u"name"_s, u"Red"_s}, {u"material"_s, u"PLA"_s}, {u"hex"_s, QString()}}));
}

void TestOriginalsUse::tigerTables()
{
    MemoryFiles files(TigerFolder + u"/source"_s);
    db::Tables tables, want;
    QVERIFY(db::readTables(files, &tables));
    QVERIFY(db::parseTables(contents(TigerFolder + u"/expected/tables.tsv"_s).toStdString(), &want));
    QCOMPARE(db::tablesText(tables), db::tablesText(want));
    QStringList brands;
    for (const db::BrandFile &f : tables.files)
        brands += u"%1: %2 in %3"_s.arg(f.brand).arg(f.products).arg(QString::fromStdString(f.source));
    // The source counts all products of a brand
    QCOMPARE(brands, (QStringList{u"1: 18 in id_acme.json"_s, u"2: 1 in id_beta-2.json"_s}));
    // One after another
    db::Tables single;
    for (const db::Source source : db::Sources)
        QVERIFY(db::readTable(files, source, &single));
    QCOMPARE(db::tablesText(single), db::tablesText(want));
    QCOMPARE(single.files.size(), tables.files.size());
    // All that a brand needs
    files.files["database/brands/index.json"] = R"({"brands": [{"id_brand": 1, "entries": 1, "file": "a.json"}]})";
    QVERIFY(db::readTables(files, &tables));
}

// One unusable row is no reason to stop
void TestOriginalsUse::tigerTablesSkipRows()
{
    MemoryFiles files(TigerFolder + u"/source"_s);
    files.files["database/id_brand.json"].replace("Acme  3D", " ");
    files.files["database/id_aspect.json"].replace("\"color_count\": 3", "\"color_count\": 6");
    files.files["database/id_material.json"].replace("\"product_type_id\": 173", "\"product_type_id\": 256");
    db::Tables tables;
    QVERIFY(db::readTables(files, &tables));
    QVERIFY(!tables.brand(1) && tables.brand(2));
    QVERIFY(!tables.aspect(24) && tables.aspect(104));
    QVERIFY(!tables.material(8394) && tables.material(100));
    QCOMPARE(tables.files.size(), std::size_t(2));
}

void TestOriginalsUse::tigerTablesRefused_data()
{
    QTest::addColumn<QByteArray>("file");
    QTest::addColumn<QByteArray>("content"); // null: missing
    const QByteArray index = "database/brands/index.json";
    const auto brands = [](const char *row) { return QByteArray(R"({"brands": [)") + row + "]}"; };
    for (const char *name : {"database/id_material.json", "database/id_aspect.json", "database/id_brand.json", "database/brands/index.json"}) {
        QTest::addRow("missing %s", name) << QByteArray(name) << QByteArray();
        QTest::addRow("cut off %s", name) << QByteArray(name) << QByteArray(R"([{"id": 1, "label")");
        QTest::addRow("empty list %s", name) << QByteArray(name) << QByteArray("[]");
        QTest::addRow("too large %s", name) << QByteArray(name) << QByteArray(600 * 1024, ' ');
    }
    QTest::newRow("path as file") << index << brands(R"({"id_brand": 1, "entries": 1, "file": "../a.json"})");
    QTest::newRow("no JSON file") << index << brands(R"({"id_brand": 1, "entries": 1, "file": "a.txt"})");
    QTest::newRow("no brand") << index << brands(R"({"entries": 1, "file": "a.json"})");
    QTest::newRow("brand too large") << index << brands(R"({"id_brand": 65536, "entries": 1, "file": "a.json"})");
}

void TestOriginalsUse::tigerTablesRefused()
{
    QFETCH(QByteArray, file);
    QFETCH(QByteArray, content);
    MemoryFiles files(TigerFolder + u"/source"_s);
    files.piece = 8192;
    if (content.isNull())
        files.files.remove(file);
    else
        files.files[file] = content;
    db::Tables tables;
    QVERIFY(!db::readTables(files, &tables));
}

void TestOriginalsUse::tigerProducts()
{
    MemoryFiles files(TigerFolder + u"/source"_s);
    db::Tables tables;
    QVERIFY(db::readTables(files, &tables));
    QCOMPARE(tables.files.size(), std::size_t(2));
    for (const db::BrandFile &file : tables.files) {
        QByteArray lines;
        QVERIFY(db::eachProduct(files, file, [&lines](const db::Product &p) {
            lines += lineOf(p);
            return true;
        }));
        QCOMPARE(lines, contents(TigerFolder + u"/expected/%1.tsv"_s.arg(file.brand)));
    }
    db::BrandFile missing;
    missing.source = "id_missing.json";
    QVERIFY(!db::eachProduct(files, missing, [](const db::Product &) { return true; }));
}

// Wherever the pieces end
void TestOriginalsUse::tigerPieces()
{
    const QByteArray json = contents(TigerFolder + u"/source/database/brands/id_acme.json"_s),
                     want = contents(TigerFolder + u"/expected/1.tsv"_s);
    QList<qsizetype> pieces{1023, 1024, 1025, 5000, json.size() - 1, json.size()};
    for (qsizetype piece = 1; piece < 200; ++piece)
        pieces += piece;
    for (const qsizetype piece : std::as_const(pieces)) {
        const Read read = readProducts(json, piece);
        QVERIFY2(read.isComplete, QByteArray::number(piece));
        QCOMPARE(read.lines, want);
    }
}

void TestOriginalsUse::tigerFields_data()
{
    QTest::addColumn<QByteArray>("name");
    QTest::addColumn<QByteArray>("value"); // empty: left out
    QTest::addColumn<QByteArray>("line");  // empty: no product
    const auto good = [](const char *name, const char *value, const char *line) {
        QTest::addRow("%s %s", name, value) << QByteArray(name) << QByteArray(value) << QByteArray(line) + "\t\t\n";
    };
    const auto bad = [](const char *name, const char *value) {
        QTest::addRow("%s %s", name, value) << QByteArray(name) << QByteArray(value) << QByteArray();
    };
    good("none", "", "7\tS\tN\tK\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255");
    good("id", "4294967294", "4294967294\tS\tN\tK\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255");
    for (const char *value : {"0", "4294967295", "4294967296", "-1", "1.5", "1e3", "\"7\"", "null", "true", "[7]", "{\"id\": 7}", ""})
        bad("id", value);
    good("id_material", "65535", "7\tS\tN\tK\t65535\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255");
    bad("id_material", "65536");
    bad("id_material", "");
    good("data4", "null", "7\tS\tN\tK\t100\t104\t0\t56\t1000\t200\t230\t0\t6\t50\t60\t010203\t255");
    bad("data4", "256");
    bad("color_r", "256");
    bad("color_a", "");
    // Another kind of product; or not to tell
    bad("id_type", "173");
    bad("id_type", "");
    bad("id_type", "\"142\"");
    // Texts: never needed, one line each
    good("sku", "", "7\tS\tN\t\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255");
    good("sku", "5", "7\tS\tN\t\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255");
    good("name", R"("  a \t\n b\"\\\u00e9\ud83d\ude00 ")", "7\tS\ta b\"\\\xC3\xA9\xF0\x9F\x98\x80\tK\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255");
    good("name", R"("}]{[,:")", "7\tS\t}]{[,:\tK\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255");
    bad("name", R"("\ud83d")");
    bad("name", "\"\xFF\"");
    good("measure", "\"0.5 kg\"", "7\tS\tN\tK\t100\t104\t0\t56\t500\t200\t230\t50\t6\t50\t60\t010203\t255");
    good("measure", "\"62.6 g\"", "7\tS\tN\tK\t100\t104\t0\t56\t63\t200\t230\t50\t6\t50\t60\t010203\t255");
    for (const char *value : {"\"1 lb\"", "\"kg\"", "\"99999999999999 kg\"", "1000", "null", ""})
        good("measure", value, "7\tS\tN\tK\t100\t104\t0\t56\t0\t200\t230\t50\t6\t50\t60\t010203\t255");
}

void TestOriginalsUse::tigerFields()
{
    QFETCH(QByteArray, name);
    QFETCH(QByteArray, value);
    QFETCH(QByteArray, line);
    const QByteArray row = product(name, value), other = product("id", "8");
    for (const qsizetype piece : {1, 50, 100000}) {
        const Read read = readProducts('[' + row + ",\n" + other + ']', piece);
        QVERIFY(read.isComplete);
        // Never the one after it
        QCOMPARE(read.lines, line + "8\tS\tN\tK\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255\t\t\n");
    }
}

void TestOriginalsUse::tigerDamaged_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<bool>("complete");
    const QByteArray one = product();
    QTest::newRow("empty list") << QByteArray("[]") << true;
    QTest::newRow("blanks around") << QByteArray(" [ ] \n") << true;
    QTest::newRow("other elements") << QByteArray(R"([1, "a", null, [[]], {}, {"RFID_Data": 5}])") << true;
    QTest::newRow("no text") << QByteArray() << false;
    QTest::newRow("no list") << QByteArray("{\"id\": 1}") << false;
    QTest::newRow("cut off") << '[' + one << false;
    QTest::newRow("cut off in a text") << '[' + one + ", {\"name\": \"x" << false;
    QTest::newRow("cut off after a backslash") << '[' + one + ", {\"name\": \"x\\" << false;
    QTest::newRow("no comma") << '[' + one + one + ']' << false;
    QTest::newRow("comma at the end") << '[' + one + ",]" << false;
    QTest::newRow("no colon") << QByteArray(R"([{"id" 7}])") << false;
    QTest::newRow("no value") << QByteArray(R"([{"id": }])") << false;
    QTest::newRow("no name") << QByteArray(R"([{7: 7}])") << false;
    QTest::newRow("more behind it") << '[' + one + "] x" << false;
    QTest::newRow("long element") << "[{\"name\": \"" + QByteArray(40000, 'x') + "\"}]" << false;
}

void TestOriginalsUse::tigerDamaged()
{
    QFETCH(QByteArray, json);
    QFETCH(bool, complete);
    for (const qsizetype piece : {1, 7, 1000})
        QCOMPARE(readProducts(json, piece).isComplete, complete);
}

void TestOriginalsUse::tigerStops()
{
    MemoryFiles files;
    db::BrandFile file;
    file.source = "id_a.json";
    files.files["database/brands/id_a.json"] = '[' + product() + ',' + product() + ',' + product() + "damaged";
    int count = 0;
    // Enough before the damage
    QVERIFY(db::eachProduct(files, file, [&count](const db::Product &) { return ++count < 2; }));
    QCOMPARE(count, 2);
    QVERIFY(!db::eachProduct(files, file, [&count](const db::Product &) { return ++count; }));
}

void TestOriginalsUse::bambuTree()
{
    MemoryFiles files;
    files.files = {{"PLA/Basic/Black Walnut/0A000003/x-dump.bin", dump("0A000003")},
                   {"PLA/Basic/Black/00000002/x-dump.bin", dump("00000002")},
                   {"PLA/Basic/Black/bb000001/x-dump.bin", dump("BB000001")},
                   {"PLA/Basic Gradient/Black/0B000004/x-dump.bin", dump("0B000004")},
                   {"ABS/ABS/Red/0D000007/x-dump.bin", dump("0D000007")},
                   {"ABS/ABS/Red/notes/x.json", "{}"},
                   {"PLA/Größe \"X\"/Rot \xF0\x9F\x98\x80/0F000009/x-dump.bin", dump("0F000009")},
                   {"ABS/0E000008/x-dump.bin", dump("0E000008")}}; // not deep enough
    DumpTree tree(files);
    QCOMPARE(finish(&tree), DumpTree::Step::Done);
    QCOMPARE(shown(tree), (QStringList{u"ABS > ABS > Red: 0D000007"_s, u"PLA > Basic > Black: 00000002 BB000001"_s,
                                       u"PLA > Basic > Black Walnut: 0A000003"_s, u"PLA > Basic Gradient > Black: 0B000004"_s,
                                       u"PLA > Größe \"X\" > Rot 😀: 0F000009"_s}));
    QCOMPARE(tree.count(), std::size_t(6));
    QCOMPARE(files.reads, 1); // only "notes"
    QCOMPARE(tree.step(), DumpTree::Step::Done);
}

// The first path counts; odd folder names
void TestOriginalsUse::bambuDoubles()
{
    MemoryFiles files;
    files.files = {{"PLA/Basic/Green/1E3F3072/x-dump.bin", dump("1E3F3072")},
                   {"PLA/Basic/Green/1E3F3072 - 250g/x-dump.bin", dump("1E3F3072")},
                   {"PLA/Basic/Green/64C693D4 - 250g/x-dump.bin", dump("64C693D4")},
                   {"PLA/Matte/Green/1E3F3072/x-dump.bin", dump("1E3F3072")},
                   {"PLA/Matte/Blue/a-dump.bin", dump("AEAC8A73")}, // no folder of its own
                   {"PLA/Matte/Blue/b-dump.bin", dump("AEAC8A74")},
                   {"PLA/Matte/Blue/short-dump.bin", dump("AEAC8A75", 1023)},
                   {"PLA/Matte/Blue/c.bin", dump("AEAC8A76")},
                   {"PLA/Matte/Blue/deep/er/x-dump.bin", dump("AEAC8A77")}};
    DumpTree tree(files);
    QCOMPARE(finish(&tree), DumpTree::Step::Done);
    QCOMPARE(shown(tree), (QStringList{u"PLA > Basic > Green: 1E3F3072 64C693D4"_s, u"PLA > Matte > Blue: AEAC8A73 AEAC8A74 AEAC8A77"_s}));
}

void TestOriginalsUse::bambuDamaged()
{
    MemoryFiles files;
    DumpTree none(files);
    QCOMPARE(finish(&none), DumpTree::Step::Failed);
    QCOMPARE(none.count(), std::size_t(0));
    files.files = {{"PLA/Basic/Blue/0A000001/x-dump.bin", dump("0A000001")}, {"PLA/Basic/Blue/other/x-dump.bin", dump("0A000002")}};
    files.unreadable = "PLA/Basic/Blue/other";
    DumpTree tree(files);
    QCOMPARE(finish(&tree), DumpTree::Step::Failed);
    QCOMPARE(tree.step(), DumpTree::Step::Failed);
}

void TestOriginalsUse::bambuManyFolders()
{
    MemoryFiles files;
    QByteArrayList uids;
    for (int i = 1; i <= 3000; ++i) {
        uids += QByteArray::number(i * 4096, 16).toUpper().rightJustified(8, '0');
        files.files["PLA/Basic/Color " + QByteArray::number(i % 7) + '/' + uids.last() + "/x-dump.bin"] = "x";
    }
    DumpTree tree(files);
    int steps = 1;
    for (; tree.step() == DumpTree::Step::More; ++steps) {
    }
    QCOMPARE(steps, 12);
    QCOMPARE(tree.step(), DumpTree::Step::Done);
    QCOMPARE(files.reads, 0);
    QCOMPARE(tree.count(), std::size_t(uids.size()));
    QCOMPARE(tree.colors().size(), std::size_t(7));
    QByteArrayList found;
    for (std::size_t i = 0; i < tree.count(); ++i)
        found += QByteArray::fromStdString(tree.uid(i));
    std::sort(found.begin(), found.end());
    QCOMPARE(found, uids);
}

QTEST_GUILESS_MAIN(TestOriginalsUse)
#include "tst_originalsuse.moc"

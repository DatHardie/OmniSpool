#ifndef FAKEPROJECTS_H
#define FAKEPROJECTS_H

#include "fakefiles.h"
#include "fakegit.h"

#include <OscDatabase.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QtEndian>

// A maker as SpoolmanDB and OpenPrintTag write it
struct FakeMaker
{
    using Files = QMap<QByteArray, QByteArray>; // by path

    struct Product
    {
        QByteArray name, material = "PLA", hex = "FF0000"; // no hex: empty
        QList<int> temp = {}, bed = {};                    // both ends
        double density = 0;
        QMap<int, double> weights = {}; // net: empty spool, 0 unknown
        QList<double> diameters = {};
    };
    QByteArray name;
    QList<Product> products;

    Files files(osc::database::Kind kind) const
    {
        return kind == osc::database::Kind::OpenSpool ? spoolmanDb() : openPrintTag();
    }

private:
    QByteArray slug() const
    {
        QByteArray out = name.toLower();
        for (char &c : out)
            c = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ? c : '-';
        return out;
    }

    Files spoolmanDb() const
    {
        const auto text = [](const QByteArray &t) { return QString::fromUtf8(t); };
        const auto list = [](const auto &values) {
            QJsonArray out;
            for (const auto value : values)
                out.append(value);
            return out;
        };
        QJsonArray filaments;
        for (const Product &p : products) {
            QJsonArray weights;
            for (auto it = p.weights.begin(); it != p.weights.end(); ++it) {
                QJsonObject weight{{QStringLiteral("weight"), it.key()}};
                if (it.value() != 0)
                    weight.insert(QStringLiteral("spool_weight"), it.value());
                weights.append(weight);
            }
            QJsonObject color{{QStringLiteral("name"), QString()}};
            if (!p.hex.isEmpty())
                color.insert(QStringLiteral("hex"), text(p.hex));
            filaments.append(QJsonObject{{QStringLiteral("name"), text(p.name)}, {QStringLiteral("material"), text(p.material)},
                                         {QStringLiteral("extruder_temp_range"), list(p.temp)}, {QStringLiteral("bed_temp_range"), list(p.bed)},
                                         {QStringLiteral("density"), p.density}, {QStringLiteral("weights"), weights},
                                         {QStringLiteral("diameters"), list(p.diameters)}, {QStringLiteral("colors"), QJsonArray{color}}});
        }
        const QJsonObject maker{{QStringLiteral("manufacturer"), text(name)}, {QStringLiteral("filaments"), filaments}};
        return {{"filaments/" + slug() + ".json", QJsonDocument(maker).toJson(QJsonDocument::Compact)}};
    }

    // One package per weight and diameter
    Files openPrintTag() const
    {
        const auto quoted = [](QByteArray t) { return '\'' + t.replace("'", "''") + '\''; };
        const QByteArray brand = slug();
        Files out{{"data/brands/" + brand + ".yaml", "slug: " + brand + "\nname: " + quoted(name) + '\n'}};
        const auto range = [](const char *what, const QList<int> &ends) {
            return ends.isEmpty() ? QByteArray()
                                  : "  min_" + QByteArray(what) + "_temperature: " + QByteArray::number(ends.first()) + "\n  max_" + what
                                        + "_temperature: " + QByteArray::number(ends.last()) + '\n';
        };
        for (qsizetype i = 0; i < products.size(); ++i) {
            const Product &p = products[i];
            const QByteArray material = brand + '-' + QByteArray::number(i);
            out["data/materials/" + brand + '/' + material + ".yaml"] =
                "slug: " + material + "\nbrand:\n  slug: " + brand + "\nclass: FFF\nname: " + quoted(p.name) + "\ntype: "
                + quoted(p.material) + '\n' + (p.hex.isEmpty() ? "" : "primary_color:\n  color_rgba: '#" + p.hex + "'\n")
                + "properties:\n  density: " + QByteArray::number(p.density) + '\n' + range("print", p.temp) + range("bed", p.bed);
            const QList<int> weights = p.weights.isEmpty() ? QList<int>{0} : p.weights.keys();
            const QList<double> diameters = p.diameters.isEmpty() ? QList<double>{0} : p.diameters;
            for (const int weight : weights) {
                const double empty = p.weights.value(weight);
                const QByteArray spool = "spool-" + QByteArray::number(empty), net = QByteArray::number(weight);
                if (empty != 0)
                    out["data/material-containers/" + spool + ".yaml"] =
                        "slug: " + spool + "\nclass: FFF\nempty_weight: " + QByteArray::number(empty) + '\n';
                for (const double diameter : diameters) {
                    const QByteArray mm = QByteArray::number(diameter);
                    out["data/material-packages/" + brand + '/' + material + '-' + net + '-' + mm + ".yaml"] =
                        "material:\n  slug: " + material + "\ncontainer:\n  slug: " + spool
                        + "\nclass: FFF\nnominal_netto_full_weight: " + net + "\nfilament_diameter: " + mm + '\n';
                }
            }
        }
        return out;
    }
};

// The original projects on one server, made up
class FakeProjects : public FakeFiles
{
public:
    using Kind = osc::database::Kind;

    QMap<Kind, FakeGit> git;

    FakeProjects()
    {
        for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag})
            git[kind].files = FakeMaker{"Acme", {{"Red"}}}.files(kind);
        git[Kind::OpenSpool].files.insert("README.md", "no");
        git[Kind::TigerTag].files = tigerTag();
        for (const char *uid : {"0A000001", "0A000002"})
            addDump(uid);
        made = [this](const QString &name, const QByteArray &body) { return answer(name, body); };
    }

    static QByteArray repository(Kind kind)
    {
        return kind == Kind::OpenSpool      ? "Donkie/SpoolmanDB"
               : kind == Kind::OpenPrintTag ? "OpenPrintTag/openprinttag-database"
               : kind == Kind::TigerTag     ? "TigerTag-Project/TigerTag-RFID-Guide"
                                            : "queengooborg/Bambu-Lab-RFID-Library";
    }

    // A product of each of 20 brands
    // That is more than at the same time
    static QMap<QByteArray, QByteArray> tigerTag()
    {
        QByteArrayList brands, files;
        QMap<QByteArray, QByteArray> out;
        for (int i = 1; i <= 20; ++i) {
            const QByteArray n = QByteArray::number(i), file = "id_" + n + ".json";
            brands << R"({"id":)" + n + R"(,"name":"Brand )" + n + R"(","type_ids":[142]})";
            files << R"({"id_brand":)" + n + R"(,"entries":1,"file":")" + file + "\"}";
            out["database/brands/" + file] =
                R"([{"id":)" + n + R"(,"name":"Color )" + n + R"(","series":"PLA","sku":")" + n.repeated(300)
                + R"(","measure":"1 kg","RFID_Data":{"id_type":142,"id_material":100,"id_aspect1":104,"id_aspect2":null,)"
                  R"("data1":56,"data2":200,"data3":230,"data4":50,"data5":6,"data6":50,"data7":60,)"
                  R"("color_r":1,"color_g":2,"color_b":3,"color_a":255}}])";
        }
        out["database/id_brand.json"] = '[' + brands.join(',') + ']';
        out["database/id_material.json"] = R"([{"id":100,"label":"PLA","material_type":"PLA","product_type_id":142,"recommended":{}}])";
        out["database/id_aspect.json"] = R"([{"id":104,"label":"Basic","color_count":1}])";
        out["database/brands/index.json"] = R"({"brands":[)" + files.join(',') + "]}";
        return out;
    }

    // Hashes, which do not pack
    void addDump(const QByteArray &uid)
    {
        QByteArray dump = QByteArray::fromHex(uid);
        while (dump.size() < 1024)
            dump += QCryptographicHash::hash(dump, QCryptographicHash::Sha256);
        git[Kind::Bambu].files.insert("PLA/PLA Basic/Black/" + uid + "/hf-mf-" + uid + "-dump.bin", dump.first(1024));
    }

    // Requests of a kind since the last look
    QStringList asked(Kind kind)
    {
        const QString start = QString::fromLatin1(repository(kind)) + u'/';
        QStringList names;
        for (const QString &name : std::as_const(requests)) {
            if (name.startsWith(start))
                names << name.sliced(start.size());
        }
        requests.removeIf([&start](const QString &name) { return name.startsWith(start); });
        return names;
    }

private:
    QByteArray answer(const QString &name, const QByteArray &body)
    {
        for (auto it = git.begin(); it != git.end(); ++it) {
            const QString start = QString::fromLatin1(repository(it.key())) + u'/';
            if (!name.startsWith(start))
                continue;
            const QByteArray path = name.sliced(start.size()).toUtf8();
            if (path == "git-upload-pack")
                return it->answer(body);
            if (path == "tar.gz/refs/heads/main")
                return FakeArchive::gzip(it->archive());
            it->commit(); // or an older one
            const qsizetype slash = path.indexOf('/');
            const auto files = it->versions.value(path.first(qMax(slash, 0)));
            if (!files.contains(path.sliced(slash + 1)))
                return {};
            const QByteArray file = files.value(path.sliced(slash + 1));
            headers[name] = "Content-Encoding: gzip\r\n";
            QByteArray packed = FakeArchive::gzip(file);
            qToLittleEndian(quint32(file.size()), packed.data() + packed.size() - 4);
            return packed;
        }
        return {};
    }
};

#endif // FAKEPROJECTS_H

#ifndef FAKEHTTP_H
#define FAKEHTTP_H

#include "core/spoolmanclient.h"

#include <OmniSpoolCore.h>

#include <OscJsonList.h>
#include <OsdSpoolman.h>

#include <QUrlQuery>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace fakehttp {

using osc::spoolman::Response;

// Small Spoolman server behind the port's functions
class FakeServer
{
public:
    osd::Http http()
    {
        osd::Http h;
        h.object = corebridge::parseJsonObject;
        h.send = [this](std::unique_ptr<osd::Http::Call> call) {
            lines.push_back(call->request.verb + ' ' + call->request.path
                            + (call->request.query.empty() ? "" : '?' + call->request.query));
            server = call->server.text();
            user = call->user;
            password = call->password;
            ca = call->ca;
            m_call = std::move(call);
        };
        h.next = [this](osd::Http::Reply *reply) {
            if (!m_call || silent)
                return false;
            *reply = answer(m_call->request);
            m_call.reset();
            return true;
        };
        h.abandon = [this] {
            abandoned += m_call ? 1 : 0;
            m_call.reset();
        };
        h.scan = SpoolmanClient::parser().scan;
        return h;
    }

    bool isAsked() const { return m_call != nullptr; }
    // Requests since the last look
    std::string calls()
    {
        std::string text;
        for (const std::string &line : lines)
            text += (text.empty() ? "" : ", ") + line;
        lines.clear();
        return text;
    }

    struct Entry
    {
        int id;
        std::string filament;  // JSON
        bool archived = false;
        std::vector<std::string> tags;
        std::string rest; // more JSON members
        std::string location = {};
        int filamentId = 0; // of a spool, 0: 100 + id
    };
    std::vector<Entry> spools, filaments;
    std::string version = "0.27.1";
    std::string needsPassword; // else 401
    bool silent = false;       // no answer yet
    Response::Kind kind = Response::Kind::Answer; // else no connection
    int failAt = 0;            // 1: the next request fails
    int failStatus = 500;
    bool isLost = false;       // done, only its answer fails
    std::string badList;       // instead of a list
    std::vector<std::string> locations; // Spoolman's own
    std::string scanned;       // body of the last scan
    std::vector<std::string> lines;
    std::vector<std::string> bodies; // of PATCH and PUT
    std::vector<std::string> posted; // new vendors, filaments and spools
    std::vector<std::string> vendors; // names, numbered from 1
    std::vector<std::string> catalog; // JSON objects of SpoolmanDB
    std::string materials = "[]";
    double measured = 215;           // left, answer to a PUT
    std::string server, user, password, ca; // of the last call
    int abandoned = 0;

private:
    static std::string tagsOf(const Entry &e)
    {
        std::string text;
        for (const std::string &tag : e.tags)
            text += (text.empty() ? "" : ",") + ("{\"uid\":\"" + tag + "\"}");
        return "\"tags\":[" + text + "]";
    }

    static std::string object(const Entry &e, bool isSpool)
    {
        std::string text = "{\"id\":" + std::to_string(e.id);
        if (isSpool)
            text += ",\"filament\":{\"id\":" + std::to_string(e.filamentId ? e.filamentId : 100 + e.id) + ','
                + e.filament + "},\"archived\":"
                + (e.archived ? "true" : "false");
        else
            text += ',' + e.filament;
        if (!e.location.empty())
            text += ",\"location\":\"" + e.location + '"';
        return text + (e.rest.empty() ? "" : ',' + e.rest) + ',' + tagsOf(e) + '}';
    }

    // Owner of the tag with its data
    std::string owner(const std::string &uid) const
    {
        std::string text = "{\"uid\":\"" + uid + '"';
        for (const auto *entries : {&spools, &filaments}) {
            const bool isSpool = entries == &spools;
            const std::string name = isSpool ? "spool" : "filament";
            const auto e = std::find_if(entries->begin(), entries->end(), [&uid](const Entry &one) {
                return std::find(one.tags.begin(), one.tags.end(), uid) != one.tags.end();
            });
            const bool found = e != entries->end();
            text += ",\"matched_" + name + "_id\":" + (found ? std::to_string(e->id) : "null") + ",\"" + name + "\":"
                + (found ? object(*e, isSpool) : "null");
        }
        return text + '}';
    }

    std::string list(const osc::spoolman::Request &r, bool wantSpools) const
    {
        const std::size_t at = r.query.find("tag=");
        const std::string tag = at == std::string::npos ? std::string() : r.query.substr(at + 4, r.query.find('&', at) - at - 4);
        const bool archived = r.query.find("allow_archived=true") != std::string::npos;
        std::string text;
        for (const Entry &e : wantSpools ? spools : filaments) {
            const bool tagged = tag.empty() || std::find(e.tags.begin(), e.tags.end(), tag) != e.tags.end();
            if (!tagged || (e.archived && !archived))
                continue;
            text += (text.empty() ? "" : ", ") + object(e, wantSpools);
        }
        return '[' + text + ']';
    }

    std::string vendor(std::size_t number) const // from 1
    {
        return "{\"id\":" + std::to_string(number) + ",\"name\":\"" + vendors.at(number - 1) + "\"}";
    }

    std::string vendorList() const
    {
        std::string text;
        for (std::size_t i = 1; i <= vendors.size(); ++i)
            text += (i > 1 ? "," : "") + vendor(i);
        return '[' + text + ']';
    }

    // As search_filaments() of Spoolman
    std::string searched(const std::string &query) const
    {
        const QUrlQuery q(QString::fromStdString(query));
        const QString wanted = q.queryItemValue(QStringLiteral("query"), QUrl::FullyDecoded);
        const QStringList words = wanted.split(u' ', Qt::SkipEmptyParts);
        const int limit = q.queryItemValue(QStringLiteral("limit")).toInt();
        const int offset = q.queryItemValue(QStringLiteral("offset")).toInt();
        std::string page;
        int found = 0, given = 0;
        for (const std::string &one : catalog) {
            const QString text = QString::fromStdString(one);
            const bool fits = std::all_of(words.begin(), words.end(), [&text](const QString &word) {
                return text.contains(word, Qt::CaseInsensitive);
            });
            if (fits && ++found > offset && given < limit)
                page += (given++ ? "," : "") + one;
        }
        return '[' + page + ']';
    }

    // POST of a vendor, filament or spool
    Response made(const osc::spoolman::Request &r)
    {
        posted.push_back(r.body);
        osc::JsonObject body;
        corebridge::parseJsonObject(r.body, &body);
        const auto nextOf = [](const std::vector<Entry> &entries) {
            int last = 0;
            for (const Entry &e : entries)
                last = std::max(last, e.id);
            return last + 1;
        };
        std::string values = r.body.substr(1, r.body.size() - 2);
        int id = 0;
        if (r.path == "/api/v1/vendor") {
            vendors.push_back(osc::stringAt(body, "name"));
            id = int(vendors.size());
        } else if (r.path == "/api/v1/filament") {
            if (const int of = osc::intAt(body, "vendor_id"); of > 0)
                values += ",\"vendor\":" + vendor(std::size_t(of));
            id = nextOf(filaments);
            filaments.push_back({id, values, false, {}, {}});
        } else {
            const int of = osc::intAt(body, "filament_id");
            const auto f = std::find_if(filaments.begin(), filaments.end(),
                                        [of](const Entry &e) { return e.id == of; });
            if (f == filaments.end())
                return {Response::Kind::Answer, 404, R"({"message":"no filament"})", {}, {}};
            const std::string full = osc::jsonValue(body, "initial_weight").text;
            if (!full.empty() && values.find("remaining_weight") == std::string::npos)
                values += ",\"remaining_weight\":" + full;
            id = nextOf(spools);
            spools.push_back({id, f->filament, false, {}, values, {}, of});
        }
        return {Response::Kind::Answer, 200, "{\"id\":" + std::to_string(id) + '}', {}, {}};
    }

    osd::Http::Reply answer(const osc::spoolman::Request &r)
    {
        osd::Http::Reply reply;
        const bool lost = isLost && failAt > 0 && --failAt == 0;
        reply.response = respond(r);
        if (lost)
            reply.response = {Response::Kind::Timeout, 0, {}, {}, osc::Text("", "10")};
        const osd::ListKind kindOfList = osd::listOf(r);
        if (kindOfList == osd::ListKind::None || reply.response.status != 200)
            return reply;
        // As port/OsdHttp.cpp: element by element
        const osc::spoolman::Parser parser = SpoolmanClient::parser();
        osc::JsonList cut(65536, [&](const std::string &json) {
            if (kindOfList == osd::ListKind::Spools) {
                std::vector<osc::spoolman::Spool> one;
                const bool good = parser.spools('[' + json + ']', &one) && one.size() == 1;
                if (good)
                    reply.spools.push_back(std::move(one.front()));
                return good;
            }
            std::vector<osc::spoolman::Filament> one;
            const auto &parse = kindOfList == osd::ListKind::Catalog ? parser.catalog : parser.filaments;
            const bool good = parse('[' + json + ']', &one) && one.size() == 1;
            if (good)
                reply.filaments.push_back(std::move(one.front()));
            return good;
        });
        const std::string &body = reply.response.body;
        reply.goodList = cut.feed(body.data(), body.size()) && cut.isComplete();
        reply.response.body.clear();
        return reply;
    }

    // .../spool/5 with new values, or .../spool/5/measure
    Response change(Entry *e, const osc::spoolman::Request &r)
    {
        bodies.push_back(r.body);
        osc::JsonObject body;
        corebridge::parseJsonObject(r.body, &body);
        std::string answer = "{\"id\":" + std::to_string(e->id);
        if (r.verb == "PUT")
            answer += ",\"remaining_weight\":" + std::to_string(measured);
        else if (r.body.find("\"archived\":true") != std::string::npos)
            e->archived = true;
        else if (r.body.find("\"location\":") != std::string::npos)
            e->location = osc::stringAt(body, "location");
        return {Response::Kind::Answer, 200, answer + '}', {}, {}};
    }

    Response respond(const osc::spoolman::Request &r)
    {
        if (kind != Response::Kind::Answer)
            return {kind, 0, {}, {}, osc::Text("", kind == Response::Kind::Timeout ? "10" : "Connection refused")};
        if (!isLost && failAt > 0 && --failAt == 0)
            return {Response::Kind::Answer, failStatus, R"({"message":"made up"})", {}, {}};
        if (!needsPassword.empty() && password != needsPassword)
            return {Response::Kind::Answer, 401, {}, {}, osc::Text("", "Unauthorized")};
        const auto ok = [](int status, const std::string &body) {
            return Response{Response::Kind::Answer, status, body, {}, {}};
        };
        if (r.path == "/api/v1/info")
            return ok(200, "{\"version\":\"" + version + "\"}");
        if (r.path == "/api/v1/tag/scan") {
            scanned = r.body;
            osc::JsonObject body;
            corebridge::parseJsonObject(r.body, &body);
            return osc::spoolman::supportsTags(version) ? ok(200, owner(osc::stringAt(body, "uid")))
                                                        : ok(404, R"({"detail":"Not Found"})");
        }
        if (r.path == "/api/v1/setting/locations") { // a list as text
            std::string names;
            for (const std::string &name : locations)
                names += (names.empty() ? "" : ",") + ("\\\"" + name + "\\\"");
            return ok(200, "{\"value\":\"[" + names + "]\",\"is_set\":true,\"type\":\"array\"}");
        }
        if (r.verb == "GET" && badList.empty()) {
            if (r.path == "/api/v1/vendor")
                return ok(200, vendorList());
            if (r.path == "/api/v1/external/material")
                return ok(200, materials);
            if (r.path == "/api/v1/external/filament/search")
                return ok(200, searched(r.query));
        }
        if (r.verb == "GET")
            return ok(200, !badList.empty() ? badList : list(r, r.path == "/api/v1/spool"));
        if (r.path == "/api/v1/vendor" || r.path == "/api/v1/filament" || r.path == "/api/v1/spool")
            return made(r);
        // /api/v1/spool/5/tag or .../tag/04A1
        const bool ofSpool = r.path.rfind("/api/v1/spool/", 0) == 0;
        const std::size_t from = ofSpool ? 14 : 17, slash = r.path.find('/', from);
        const int id = std::atoi(r.path.substr(from, slash - from).c_str());
        const std::size_t last = r.path.find("/tag/");
        for (Entry &e : ofSpool ? spools : filaments) {
            if (e.id != id)
                continue;
            if (r.verb == "DELETE") {
                const auto tag = std::find(e.tags.begin(), e.tags.end(), r.path.substr(last + 5));
                if (tag == e.tags.end())
                    return ok(404, R"({"message":"no tag"})");
                e.tags.erase(tag);
                return ok(204, {});
            }
            if (r.verb == "PATCH" || r.verb == "PUT")
                return change(&e, r);
            const std::string uid = r.body.substr(8, r.body.find('"', 8) - 8); // {"uid":"...
            if (std::find(e.tags.begin(), e.tags.end(), uid) != e.tags.end())
                return ok(200, "{}"); // linked already
            for (const auto *entries : {&spools, &filaments}) {
                for (const Entry &other : *entries) {
                    if (std::find(other.tags.begin(), other.tags.end(), uid) != other.tags.end())
                        return ok(409, "{\"message\":\"taken\",\""
                                      + std::string(entries == &spools ? "spool_id" : "filament_id")
                                      + "\":" + std::to_string(other.id) + '}');
                }
            }
            e.tags.push_back(uid);
            return ok(201, "{}");
        }
        return ok(404, R"({"message":"no spool"})");
    }

    std::unique_ptr<osd::Http::Call> m_call;
};

} // namespace fakehttp

#endif // FAKEHTTP_H

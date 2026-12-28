#ifndef FAKEDATA_H
#define FAKEDATA_H

#include <OsdDatabases.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>

// Imitated download of the tag type data
namespace fakedata {

struct FakePort
{
    std::optional<osd::DataReply> reply;
    osd::DataJob job; // of the last start
    osd::DataProgress progress;
    osd::DataFromPc pc;
    int starts = 0, abandoned = 0;
    bool ends = false;

    osd::DataPort port()
    {
        osd::DataPort p;
        p.start = [this](osd::DataJob started) {
            ++starts;
            reply.reset();
            progress = {started.kinds.front(), 0, 0};
            job = std::move(started);
        };
        p.next = [this](osd::DataReply *r) {
            if (!reply)
                return false;
            *r = *std::exchange(reply, {});
            return true;
        };
        p.progress = [this] { return progress; };
        p.abandon = [this] {
            ++abandoned;
            reply.reset();
        };
        p.busy = [this] { return ends; };
        p.fromPc = [this] { return pc; };
        return p;
    }
};

using Take = std::function<bool(const char *, std::size_t)>;

// Instead of zlib: "Z" and the content
inline std::string pack(const std::string &content)
{
    return "Z" + content;
}

inline Take unpack(Take take)
{
    return [take = std::move(take), started = std::make_shared<bool>(false)](const char *data, std::size_t size) {
        if (!*started && (size == 0 || data[0] != 'Z'))
            return false;
        const std::size_t head = std::exchange(*started, true) ? 0 : 1;
        return size == head || take(data + head, size - head);
    };
}

// Filament list with these makers, as in data/
inline std::string listFile(const std::string &makers, const std::string &date = "2099-01-02T03:04:05Z")
{
    return R"({"source":"test","updated":")" + date + R"(","manufacturers":[)" + makers + "]}";
}

} // namespace fakedata

#endif // FAKEDATA_H

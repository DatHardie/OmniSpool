#ifndef FAKEDATA_H
#define FAKEDATA_H

#include <OsdDatabases.h>

#include <QByteArray>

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
            progress = {started.front(), 0, 0};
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

// zlib, as the app sends it
inline std::string pack(const std::string &content)
{
    return qCompress(QByteArray::fromStdString(content)).sliced(4).toStdString();
}

} // namespace fakedata

#endif // FAKEDATA_H

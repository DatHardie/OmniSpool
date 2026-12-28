#ifndef FAKECARD_H
#define FAKECARD_H

#include <OsdDumps.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace fakedevice {

inline const std::string PackPath = "/OmniSpool/bambu_dumps.bin";

// Collection as tools/parsers/bambu.py writes it
inline osc::Bytes packFile(const std::string &index, std::vector<osc::bambu::Dump> dumps = {},
                           const std::string &date = "2026-01-02T03:04:05Z")
{
    std::sort(dumps.begin(), dumps.end(), [](const auto &a, const auto &b) { return a.data < b.data; });
    osc::Bytes file = "OSBAMBU1" + date;
    for (std::size_t n : {index.size(), dumps.size()}) {
        for (int i = 0; i < 4; ++i, n >>= 8)
            file += static_cast<char>(n & 0xFF);
    }
    file += index;
    for (const osc::bambu::Dump &dump : dumps)
        file += dump.data;
    return file;
}

// Behaves as port/OsdSd.cpp, tst_deviceport compares both
class CardFiles
{
public:
    osd::Storage storage()
    {
        using Read = osd::Storage::Read;
        using Written = osd::Storage::Written;
        osd::Storage storage;
        storage.state = [this] { return state; };
        storage.read = [this](const std::string &path, osc::Bytes *content) {
            if (onRead)
                onRead();
            if (!isReady() || readFaults-- > 0)
                return Read::Failed;
            const auto it = files.find(path);
            if (it == files.end())
                return Read::Missing;
            if (it->second.size() > 8192) // MaxBytes of OsdSd.cpp
                return Read::Failed;
            *content = it->second;
            return Read::Ok;
        };
        storage.write = [this](const std::string &path, const osc::Bytes &content, bool replace) {
            ++writes;
            if (!isReady() || (!replace && files.count(path)))
                return Written::Failed;
            makeFolders(path);
            if (fault == Written::Ok)
                put(path, content, false);
            else
                files.erase(path); // no partial file stays
            return fault;
        };
        storage.pieces = [this](const std::string &path, const std::function<bool(const char *, std::size_t)> &take) {
            const auto it = files.find(path);
            if (!isReady() || readFaults-- > 0)
                return Read::Failed;
            if (it == files.end())
                return Read::Missing;
            for (std::size_t at = 0; at < it->second.size(); at += Piece, ++pieces) {
                if (!isReady() || pieces == failingPiece)
                    return Read::Failed;
                if (!take(it->second.data() + at, std::min(Piece, it->second.size() - at)))
                    break;
            }
            return Read::Ok;
        };
        storage.part = [this](const std::string &path, std::size_t at, std::size_t size, osc::Bytes *content) {
            content->clear();
            if (!isReady() || parts++ == failingPart || readFaults-- > 0)
                return Read::Failed;
            const auto it = files.find(path);
            if (it == files.end())
                return Read::Missing;
            if (at < it->second.size()) // else: behind the end
                *content = it->second.substr(at, size);
            return Read::Ok;
        };
        storage.list = [this](const std::string &dir, std::size_t max, std::vector<std::string> *names) {
            if (!isReady() || readFaults-- > 0)
                return Read::Failed;
            bool exists = m_folders.count(dir) != 0;
            for (const std::string &path : inOrder()) {
                if (path.rfind(dir + '/', 0) != 0)
                    continue;
                exists = true;
                const std::string name = path.substr(dir.size() + 1);
                if (name.find('/') == std::string::npos) // folders are left out
                    names->push_back(name);
            }
            if (names->size() > max)
                names->erase(names->begin(), names->end() - std::ptrdiff_t(max));
            return exists ? Read::Ok : Read::Missing;
        };
        storage.remove = [this](const std::string &path) {
            if (!isReady() || fault == Written::Failed || !files.count(path))
                return false;
            makeFolders(path); // they stay
            files.erase(path);
            return true;
        };
        storage.begin = [this](const std::string &path) {
            m_open = false;
            if (!isReady())
                return Written::Failed;
            makeFolders(path);
            recover(path);
            m_newPath = path;
            m_newFile.clear();
            m_waiting = 0;
            m_open = fault == Written::Ok;
            return fault;
        };
        storage.add = [this](const char *data, std::size_t size) {
            if (!m_open)
                return Written::Failed;
            m_newFile.append(data, size);
            m_waiting += size;
            return m_waiting < Piece ? Written::Ok : writeWaiting();
        };
        storage.commit = [this] {
            ++writes;
            if (!m_open)
                return Written::Failed;
            const Written written = writeWaiting();
            if (written == Written::Ok)
                put(m_newPath, m_newFile, true);
            m_open = false;
            return written;
        };
        storage.drop = [this] {
            ++drops;
            m_open = false;
        };
        storage.recover = [this](const std::string &path) { return isReady() && recover(path); };
        return storage;
    }

    int drops = 0;
    std::size_t room = SIZE_MAX; // of one file in pieces
    std::map<std::string, osc::Bytes> files;
    osd::Storage::State state = osd::Storage::State::Ready;
    osd::Storage::Written fault = osd::Storage::Written::Ok;
    std::function<void()> onRead;
    int readFaults = 0; // the next reads that fail
    int pieces = 0;     // read so far
    int failingPiece = -1;
    int parts = 0; // read by position
    int failingPart = -1;
    int writes = 0;

private:
    static constexpr std::size_t Piece = 4096;

    bool isReady() const { return state == osd::Storage::State::Ready; }

    void makeFolders(const std::string &path)
    {
        for (std::size_t at = path.find('/', 1); at != std::string::npos; at = path.find('/', at + 1))
            m_folders.insert(path.substr(0, at));
    }

    // A new entry comes last
    void put(const std::string &path, const osc::Bytes &content, bool renamed)
    {
        if (renamed || !files.count(path)) {
            m_order.erase(std::remove(m_order.begin(), m_order.end(), path), m_order.end());
            m_order.push_back(path);
        }
        files[path] = content;
    }

    bool recover(const std::string &path)
    {
        const auto old = files.find(path + ".old");
        if (old == files.end() || files.count(path))
            return false;
        put(path, old->second, true);
        files.erase(old);
        return true;
    }

    // Full or broken: ends the file begun
    osd::Storage::Written writeWaiting()
    {
        const osd::Storage::Written written = !isReady() ? osd::Storage::Written::Failed
            : m_newFile.size() > room                    ? osd::Storage::Written::Full
                                                         : fault;
        m_waiting = 0;
        m_open = written == osd::Storage::Written::Ok;
        return written;
    }

    // As written, not by name
    const std::vector<std::string> &inOrder()
    {
        const auto gone = [this](const std::string &path) { return !files.count(path); };
        m_order.erase(std::remove_if(m_order.begin(), m_order.end(), gone), m_order.end());
        for (const auto &[path, content] : files) {
            if (std::find(m_order.begin(), m_order.end(), path) == m_order.end())
                m_order.push_back(path);
        }
        return m_order;
    }

    std::set<std::string> m_folders;
    std::vector<std::string> m_order;
    std::string m_newPath;
    osc::Bytes m_newFile;
    std::size_t m_waiting = 0; // bytes not yet on the card
    bool m_open = false;
};

} // namespace fakedevice

#endif // FAKECARD_H

#ifndef FAKECARD_H
#define FAKECARD_H

#include <OscInflate.h>
#include <OsdDumps.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace fakedevice {

inline std::unique_ptr<osc::Unpacker> newUnpacker()
{
    return std::make_unique<osc::Inflate>();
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
        storage.begin = [this](const std::string &path) { return start(path, std::string::npos); };
        storage.extend = [this](const std::string &path, std::size_t at) { return start(path, at); };
        storage.add = [this](const char *data, std::size_t size) {
            if (!m_open)
                return Written::Failed;
            m_waiting.append(data, size);
            return m_waiting.size() < Block ? Written::Ok : writeWaiting(false);
        };
        storage.commit = [this] {
            ++writes;
            if (!m_open)
                return Written::Failed;
            const Written written = writeWaiting(true);
            if (written == Written::Ok && m_isNew)
                put(m_path, m_newFile, true);
            m_open = false;
            return written;
        };
        storage.drop = [this] {
            ++drops;
            m_open = false;
        };
        storage.recover = [this](const std::string &path) { return isReady() && recover(path); };
        storage.format = [this] {
            ++formats;
            if (state == osd::Storage::State::NoCard || fault == Written::Failed)
                return false;
            files.clear();
            m_folders.clear();
            m_order.clear();
            m_open = false;
            state = osd::Storage::State::Ready;
            return true;
        };
        return storage;
    }
    osd::Originals originals() { return {storage(), newUnpacker, [held = inUse] { return held; }}; }

    std::shared_ptr<int> inUse = std::make_shared<int>(); // by each copy of originals()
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
    int formats = 0; // tried

private:
    static constexpr std::size_t Piece = 4096, Block = 16384, Sector = 512;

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

    // at: npos for a new file
    osd::Storage::Written start(const std::string &path, std::size_t at)
    {
        using Written = osd::Storage::Written;
        m_open = false;
        if (!isReady())
            return Written::Failed;
        makeFolders(path);
        recover(path);
        m_path = path;
        m_isNew = at == std::string::npos;
        m_at = m_isNew ? 0 : at;
        m_newFile.clear();
        m_waiting.clear();
        const auto file = files.find(path);
        if (!m_isNew && (file == files.end() || file->second.size() < at))
            return Written::Failed;
        m_open = fault == Written::Ok;
        return fault;
    }

    // Whole blocks, or all; ends if broken
    osd::Storage::Written writeWaiting(bool all)
    {
        using Written = osd::Storage::Written;
        Written written = isReady() ? fault : Written::Failed;
        while (written == Written::Ok && !m_waiting.empty()) {
            const std::size_t chunk = m_at % Sector ? Sector - m_at % Sector : Block, size = std::min(chunk, m_waiting.size());
            if (!all && size < chunk)
                break;
            if (m_at + size > room) {
                written = Written::Full;
                break;
            }
            (m_isNew ? m_newFile : files[m_path]).replace(m_at, size, m_waiting, 0, size);
            m_waiting.erase(0, size);
            m_at += size;
        }
        m_open = written == Written::Ok;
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
    std::string m_path; // begun or extended
    bool m_isNew = false, m_open = false;
    std::size_t m_at = 0; // of the next byte
    osc::Bytes m_newFile, m_waiting; // waiting: not yet on the card
};

} // namespace fakedevice

#endif // FAKECARD_H

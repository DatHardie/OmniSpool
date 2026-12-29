#include "OsdDataInbox.h"

#include <OmniSpoolProtocol.h>

#include <utility>

namespace osd {

namespace {

DataKind kindOf(const std::string &name)
{
    DataKind kind = DataKind::OpenSpool;
    for (const DataKind k : osc::database::Kinds) {
        if (name == osc::originals::dataName(k) || name == osc::originals::indexName(k))
            kind = k;
    }
    return kind;
}

} // namespace

DataInbox::Answer DataInbox::end(const char *code, const char *message)
{
    drop();
    return {code, message};
}

DataInbox::Answer DataInbox::notWritten(Storage::Written written)
{
    return end(SP_ERR_WRITE_FAILED, written == Storage::Written::Full ? "The microSD card is full"
                                                                      : "Writing to the microSD card failed");
}

DataInbox::Answer DataInbox::begin(const std::string &name, std::size_t size, std::size_t packed,
                                   const std::string &sha256)
{
    drop();
    osc::Bytes expected;
    if (!osc::database::isDataFile(name))
        return {SP_ERR_INVALID_ARGUMENT, "Unknown name"};
    if (size == 0 || size > osc::database::MaxFile || packed == 0 || packed > osc::database::MaxFile
        || !osc::fromHex(sha256, &expected) || expected.size() != 32)
        return {SP_ERR_INVALID_ARGUMENT, "Invalid size, packed or sha256"};
    if (!m_claim->take())
        return {SP_ERR_BUSY, "The display is loading data from the internet"};
    const osc::Text noCard = cardError(m_storage.state());
    const Storage::Written begun = noCard.isEmpty() ? m_storage.begin(dataPath(name)) : Storage::Written::Failed;
    if (begun != Storage::Written::Ok) {
        m_claim->free();
        return noCard.isEmpty() ? notWritten(begun) : Answer{SP_ERR_NO_STORAGE, noCard.render()};
    }
    m_unpack = m_newUnpacker();
    m_unpack->start(osc::Unpacker::Format::Zlib, [this](const char *data, std::size_t bytes) { return take(data, bytes); });
    m_hash = {};
    m_expected = std::move(expected);
    m_name = name;
    m_left = size;
    m_packed = packed;
    m_offset = 0;
    m_written = Storage::Written::Ok;
    const std::lock_guard<std::mutex> lock(m_lock);
    ++m_progress.begun;
    m_progress.runs = true;
    m_progress.progress = {kindOf(name), 0, packed};
    return {};
}

// false: too long or not saved
bool DataInbox::take(const char *data, std::size_t size)
{
    if (size > m_left)
        return false;
    m_left -= size;
    m_hash.add({data, size});
    m_written = m_storage.add(data, size);
    return m_written == Storage::Written::Ok;
}

DataInbox::Answer DataInbox::add(std::size_t offset, const char *data, std::size_t size)
{
    constexpr char Damaged[] = "The file arrived damaged";
    if (!runs())
        return {SP_ERR_INVALID_ARGUMENT, "No file is being sent"};
    if (offset != m_offset)
        return {}; // twice or missing: the reply says where
    if (size == 0 || size > m_packed - m_offset)
        return {SP_ERR_INVALID_ARGUMENT, "Invalid data"};
    if (!m_unpack->feed(data, size))
        return m_written == Storage::Written::Ok ? end(SP_ERR_VERIFY_FAILED, Damaged) : notWritten(m_written);
    m_offset += size;
    {
        const std::lock_guard<std::mutex> lock(m_lock);
        m_progress.progress.done = m_offset;
    }
    if (m_offset < m_packed)
        return {};
    if (m_left != 0 || m_hash.result() != m_expected)
        return end(SP_ERR_VERIFY_FAILED, Damaged);
    // First: the old index would find wrong contents
    if (const DataKind kind = kindOf(m_name); m_name == osc::originals::dataName(kind))
        m_storage.remove(dataPath(osc::originals::indexName(kind)));
    const Storage::Written written = m_storage.commit();
    if (written != Storage::Written::Ok)
        return notWritten(written);
    {
        const std::lock_guard<std::mutex> lock(m_lock);
        ++m_progress.saved;
    }
    drop(); // nothing is left to give up
    return {};
}

void DataInbox::drop()
{
    if (!runs())
        return;
    m_storage.drop();
    m_unpack.reset();
    m_claim->free();
    const std::lock_guard<std::mutex> lock(m_lock);
    m_progress.runs = false;
}

DataFromPc DataInbox::progress() const
{
    const std::lock_guard<std::mutex> lock(m_lock);
    return m_progress;
}

} // namespace osd

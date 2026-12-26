#include "OscReaderInfo.h"

#include "OscProtocol.h"

#include <algorithm>
#include <climits>

namespace osc {

namespace {

bool contains(const std::vector<std::string> &list, const std::string &value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

} // namespace

int ReaderInfo::protocolOf(int sent)
{
    return sent < 1 ? 1 : sent;
}

int ReaderInfo::limitOf(long long sent)
{
    return sent > 0 ? static_cast<int>(std::min<long long>(sent, INT_MAX)) : DefaultLimit;
}

bool ReaderInfo::supports(const std::string &command) const
{
    return contains(commands, command);
}

#if OSC_FEATURE_PC_EXTRAS
bool ReaderInfo::hasEvent(const std::string &event) const
{
    return contains(events, event);
}
#endif // OSC_FEATURE_PC_EXTRAS

bool ReaderInfo::hasChip(int reader) const
{
    return reader >= 0 && size_t(reader) < readers.size() && !readers[size_t(reader)].chip.empty();
}

bool ReaderInfo::hasRf(const std::string &rf, int reader) const
{
    return reader >= 0 && size_t(reader) < readers.size() && contains(readers[size_t(reader)].rf, rf);
}

#if OSC_FEATURE_PC_EXTRAS
Text ReaderInfo::noNfcV() const
{
    // Without a chip the reader itself answers
    if (!hasChip() || hasRf(SP_RF_15693))
        return {};
    return OSC_TR("Cli", "The reader chip %1 has no NFC-V support (ISO 15693) in this firmware.").arg(readers.front().chip);
}
#endif // OSC_FEATURE_PC_EXTRAS

bool ReaderInfo::hasRaw(const std::string &ability, int reader) const
{
    return reader >= 0 && size_t(reader) < readers.size() && contains(readers[size_t(reader)].raw, ability);
}

bool ReaderInfo::hasFullRaw(int reader) const
{
    return hasRaw(SP_RAW_BITS, reader) && hasRaw(SP_RAW_NOCRC, reader);
}

} // namespace osc

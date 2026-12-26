#ifndef OSD_ARBITER_H
#define OSD_ARBITER_H

#include <OmniSpoolCore.h>

namespace osd {

// The screens did not get the reader
inline osc::Text pcUsesReader()
{
    return OSC_TR("OsdSession", "The PC is using the reader. Try again when it is done.");
}

// Reader use: first come, first served
// Not locked: the caller does that
class Arbiter
{
public:
    // After a PC command, before the screens continue
    static constexpr long long HoldMs = 3000;

    // Before a PC tag command; false: busy
    bool admitPc()
    {
        if (m_claimed)
            return false;
        m_pcRuns = true;
        return true;
    }
    // After it
    void pcDone(long long nowMs)
    {
        if (m_pcRuns)
            m_pcEndMs = nowMs + HoldMs;
        m_pcRuns = false;
    }
    bool isPcActive(long long nowMs) const { return m_pcRuns || nowMs < m_pcEndMs; }
    // For a whole process on the screens
    bool claim(long long nowMs)
    {
        if (m_claimed || isPcActive(nowMs))
            return false;
        m_claimed = true;
        return true;
    }
    void release() { m_claimed = false; }
    // Before a tag command of the screens
    bool admitScreens(long long nowMs) const { return m_claimed || !isPcActive(nowMs); }

private:
    bool m_claimed = false;
    bool m_pcRuns = false;
    long long m_pcEndMs = 0;
};

} // namespace osd

#endif // OSD_ARBITER_H

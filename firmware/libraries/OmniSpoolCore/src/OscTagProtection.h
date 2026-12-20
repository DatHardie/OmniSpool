#ifndef OSC_TAGPROTECTION_H
#define OSC_TAGPROTECTION_H

namespace osc {

// Write protection after an OpenSpool write
enum class TagProtection {
    Keep, // as the tag has it, blank: none
    None,
    Password,
    Lock, // permanent
};

} // namespace osc

#endif // OSC_TAGPROTECTION_H

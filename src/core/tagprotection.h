#ifndef TAGPROTECTION_H
#define TAGPROTECTION_H

// Write protection after an OpenSpool write
enum class TagProtection {
    Keep, // as the tag has it, blank: none
    None,
    Password,
    Lock, // permanent
};

#endif // TAGPROTECTION_H

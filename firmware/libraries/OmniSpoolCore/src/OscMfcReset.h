#ifndef OSC_MFCRESET_H
#define OSC_MFCRESET_H

#include "OscBytes.h"

#include <string>
#include <vector>

// MIFARE Classic sectors back to transport state
namespace osc::mfcreset {

// How a sector trailer reaches transport state
enum class TrailerWrite {
    KeyA,         // one write with key A
    KeyB,         // one write with key B
    KeyBThenKeyA, // key B sets bits, key A keys
    Keep          // already transport, not written
};

struct Request
{
    std::string uid;
    int tagBlocks = 0;
    std::vector<std::vector<Bytes>> keysA; // per sector, tried in order
    std::vector<std::vector<Bytes>> keysB; // per sector, may be empty
    std::vector<TrailerWrite> trailers;    // per sector; empty: all KeyA
};

} // namespace osc::mfcreset

#endif // OSC_MFCRESET_H

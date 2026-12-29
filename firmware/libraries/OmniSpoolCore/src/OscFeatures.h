#ifndef OSC_FEATURES_H
#define OSC_FEATURES_H

// Parts a build can leave out
#ifndef OSC_FEATURE_DEFAULT
#ifdef ARDUINO
#define OSC_FEATURE_DEFAULT 0 // boards: only what their screens use
#else
#define OSC_FEATURE_DEFAULT 1
#endif
#endif

// Boards, readers, pins and wiring notes
#ifndef OSC_FEATURE_BOARD_TABLES
#define OSC_FEATURE_BOARD_TABLES OSC_FEATURE_DEFAULT
#endif
// What a tag holds, as text
#ifndef OSC_FEATURE_TAG_REPORT
#define OSC_FEATURE_TAG_REPORT OSC_FEATURE_DEFAULT
#endif
// Copy any tag onto another
#ifndef OSC_FEATURE_TAG_CLONE
#define OSC_FEATURE_TAG_CLONE OSC_FEATURE_DEFAULT
#endif
// Key search on MIFARE Classic
#ifndef OSC_FEATURE_SECTOR_SCAN
#define OSC_FEATURE_SECTOR_SCAN OSC_FEATURE_DEFAULT
#endif
// Write single NFC-V blocks
#ifndef OSC_FEATURE_BLOCK_WRITE
#define OSC_FEATURE_BLOCK_WRITE OSC_FEATURE_DEFAULT
#endif
// Reading for app and command line
#ifndef OSC_FEATURE_READ_FLOWS
#define OSC_FEATURE_READ_FLOWS OSC_FEATURE_DEFAULT
#endif
// Single functions of app and command line
#ifndef OSC_FEATURE_PC_EXTRAS
#define OSC_FEATURE_PC_EXTRAS OSC_FEATURE_DEFAULT
#endif
// AMS check of a tag without cloning
#ifndef OSC_FEATURE_AMS_CHECK
#define OSC_FEATURE_AMS_CHECK OSC_FEATURE_DEFAULT
#endif
// Names of steps: OSC_STEP, stepText()
#ifndef OSC_FEATURE_STEP_TEXTS
#define OSC_FEATURE_STEP_TEXTS OSC_FEATURE_DEFAULT
#endif
// Unpacking of downloads; displays have it in ROM
#ifndef OSC_FEATURE_INFLATE
#define OSC_FEATURE_INFLATE OSC_FEATURE_DEFAULT
#endif
// Databases from both origins, see below
#ifndef OSC_FEATURE_ALL_DATA_ORIGINS
#define OSC_FEATURE_ALL_DATA_ORIGINS OSC_FEATURE_DEFAULT
#endif

// Where the databases come from
// 0: branch "data"; 1: the original projects
#ifndef OSC_DATA_FROM_ORIGIN
#define OSC_DATA_FROM_ORIGIN 0
#endif
#define OSC_DATA_BRANCH (OSC_FEATURE_ALL_DATA_ORIGINS || !OSC_DATA_FROM_ORIGIN)
#define OSC_DATA_PROJECTS (OSC_FEATURE_ALL_DATA_ORIGINS || OSC_DATA_FROM_ORIGIN)

// The tag clone uses parts of both
#if OSC_FEATURE_TAG_CLONE && !(OSC_FEATURE_TAG_REPORT && OSC_FEATURE_BLOCK_WRITE)
#error "OSC_FEATURE_TAG_CLONE needs OSC_FEATURE_TAG_REPORT and OSC_FEATURE_BLOCK_WRITE"
#endif

#endif // OSC_FEATURES_H
